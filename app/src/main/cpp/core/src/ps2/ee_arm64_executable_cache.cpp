#include "droidsx2/core/ps2/ee_arm64_executable_cache.hpp"
#include "droidsx2/core/common/scope_guard.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <utility>

#if defined(__ANDROID__) && defined(__aarch64__)
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace droidsx2::core::ps2 {
namespace {
constexpr std::uint32_t kBtiCallLandingPad = 0xD503245FU;

bool isCompilableStatus(EeArm64CompileStatus status) noexcept {
    return status == EeArm64CompileStatus::Compiled ||
           status == EeArm64CompileStatus::Partial;
}
} // namespace

EeArm64ExecutableBuffer::~EeArm64ExecutableBuffer() {
    reset();
}

EeArm64ExecutableBuffer::EeArm64ExecutableBuffer(
    EeArm64ExecutableBuffer&& other) noexcept
    : mapping_(other.mapping_),
      mappedBytes_(other.mappedBytes_),
      codeBytes_(other.codeBytes_) {
    other.mapping_ = nullptr;
    other.mappedBytes_ = 0U;
    other.codeBytes_ = 0U;
}

EeArm64ExecutableBuffer& EeArm64ExecutableBuffer::operator=(
    EeArm64ExecutableBuffer&& other) noexcept {
    if (this == &other) return *this;
    reset();
    mapping_ = other.mapping_;
    mappedBytes_ = other.mappedBytes_;
    codeBytes_ = other.codeBytes_;
    other.mapping_ = nullptr;
    other.mappedBytes_ = 0U;
    other.codeBytes_ = 0U;
    return *this;
}

bool EeArm64ExecutableBuffer::isSupportedPlatform() noexcept {
#if defined(__ANDROID__) && defined(__aarch64__)
    return true;
#else
    return false;
#endif
}

bool EeArm64ExecutableBuffer::create(
    const EeArm64CodeImage& image,
    EeArm64ExecutableStatus& status,
    int* nativeError,
    bool* usedBtiFallback) noexcept {
    reset();
    if (nativeError != nullptr) *nativeError = 0;
    if (usedBtiFallback != nullptr) *usedBtiFallback = false;

    if (!isCompilableStatus(image.status) ||
        image.codeWordCount == 0U ||
        image.codeWordCount > EeArm64CodeImage::kMaximumWords ||
        image.pageStampCount == 0U ||
        image.pageStampCount > EeDecodedBlockCache::kMaximumCodePages) {
        status = EeArm64ExecutableStatus::InvalidCodeImage;
        return false;
    }

#if !defined(__ANDROID__) || !defined(__aarch64__)
    status = EeArm64ExecutableStatus::UnsupportedPlatform;
    return false;
#else
    const long queriedPageSize = ::sysconf(_SC_PAGESIZE);
    if (queriedPageSize <= 0) {
        if (nativeError != nullptr) *nativeError = errno;
        status = EeArm64ExecutableStatus::AllocationFailed;
        return false;
    }

    constexpr std::size_t kWordBytes = sizeof(std::uint32_t);
    const std::size_t payloadWords =
        static_cast<std::size_t>(image.codeWordCount) + 1U;
    if (payloadWords > std::numeric_limits<std::size_t>::max() / kWordBytes) {
        status = EeArm64ExecutableStatus::InvalidCodeImage;
        return false;
    }

    const std::size_t payloadBytes = payloadWords * kWordBytes;
    const std::size_t pageSize = static_cast<std::size_t>(queriedPageSize);
    if (payloadBytes > std::numeric_limits<std::size_t>::max() - (pageSize - 1U)) {
        status = EeArm64ExecutableStatus::InvalidCodeImage;
        return false;
    }
    const std::size_t allocationBytes =
        ((payloadBytes + pageSize - 1U) / pageSize) * pageSize;

    // First phase: writable, explicitly non-executable anonymous memory.
    void* writable = ::mmap(nullptr, allocationBytes, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (writable == MAP_FAILED) {
        if (nativeError != nullptr) *nativeError = errno;
        status = EeArm64ExecutableStatus::AllocationFailed;
        return false;
    }

    // Keep the partially initialized mapping owned until publication succeeds.
    auto unmapOnFailure = common::ScopeGuard(
        [writable, allocationBytes]() noexcept {
            (void)::munmap(writable, allocationBytes);
        });

    auto* words = static_cast<std::uint32_t*>(writable);
    words[0] = kBtiCallLandingPad;
    std::memcpy(words + 1U, image.words.data(),
                static_cast<std::size_t>(image.codeWordCount) * kWordBytes);

    // Publish all writes to the instruction side before granting execute access.
    __builtin___clear_cache(reinterpret_cast<char*>(writable),
                            reinterpret_cast<char*>(writable) + payloadBytes);

    // Second phase: read + execute, never write + execute.
    int executeProtection = PROT_READ | PROT_EXEC;
    bool btiFallback = false;
#if defined(PROT_BTI)
    if (::mprotect(writable, allocationBytes,
                   executeProtection | PROT_BTI) != 0) {
        const int btiError = errno;
        if (btiError != EINVAL
#ifdef EOPNOTSUPP
            && btiError != EOPNOTSUPP
#endif
        ) {
            if (nativeError != nullptr) *nativeError = btiError;
            status = EeArm64ExecutableStatus::ProtectionFailed;
            return false;
        }

        // Older kernels may not know PROT_BTI. RX remains mandatory; only the
        // optional landing-pad enforcement flag is omitted on that kernel.
        if (::mprotect(writable, allocationBytes, executeProtection) != 0) {
            if (nativeError != nullptr) *nativeError = errno;
            status = EeArm64ExecutableStatus::ProtectionFailed;
            return false;
        }
        btiFallback = true;
    }
#else
    if (::mprotect(writable, allocationBytes, executeProtection) != 0) {
        if (nativeError != nullptr) *nativeError = errno;
        status = EeArm64ExecutableStatus::ProtectionFailed;
        return false;
    }
#endif

    mapping_ = writable;
    mappedBytes_ = allocationBytes;
    codeBytes_ = payloadBytes;
    unmapOnFailure.dismiss();
    if (usedBtiFallback != nullptr) *usedBtiFallback = btiFallback;
    status = EeArm64ExecutableStatus::Ready;
    return true;
#endif
}

void EeArm64ExecutableBuffer::reset() noexcept {
#if defined(__ANDROID__) && defined(__aarch64__)
    if (mapping_ != nullptr) {
        ::munmap(mapping_, mappedBytes_);
    }
#endif
    mapping_ = nullptr;
    mappedBytes_ = 0U;
    codeBytes_ = 0U;
}

const void* EeArm64ExecutableBuffer::entryPoint() const noexcept {
    if (mapping_ == nullptr || codeBytes_ < sizeof(std::uint32_t)) return nullptr;
    // Indirect calls must land on the BTI C instruction at the start of the page.
    return mapping_;
}

void EeArm64ExecutableCache::saturatingIncrement(
    std::uint32_t& value, std::uint32_t amount) noexcept {
    const std::uint32_t maximum = std::numeric_limits<std::uint32_t>::max();
    value = amount > maximum - value ? maximum : value + amount;
}

bool EeArm64ExecutableCache::sameStamp(
    const EeCodePageStamp& left, const EeCodePageStamp& right) noexcept {
    return left.virtualPageBase == right.virtualPageBase &&
           left.physicalPageBase == right.physicalPageBase &&
           left.generation == right.generation &&
           left.cacheMode == right.cacheMode;
}

bool EeArm64ExecutableCache::sameImage(
    const EeArm64CodeImage& left, const EeArm64CodeImage& right) noexcept {
    if (left.startPc != right.startPc ||
        left.status != right.status ||
        left.sourceInstructionCount != right.sourceInstructionCount ||
        left.compiledInstructionCount != right.compiledInstructionCount ||
        left.codeWordCount != right.codeWordCount ||
        left.pageStampCount != right.pageStampCount) {
        return false;
    }

    for (std::size_t index = 0U; index < left.pageStampCount; ++index) {
        if (!sameStamp(left.pageStamps[index], right.pageStamps[index])) return false;
    }
    for (std::size_t index = 0U; index < left.codeWordCount; ++index) {
        if (left.words[index] != right.words[index]) return false;
    }
    return true;
}

bool EeArm64ExecutableCache::isCurrent(
    const EeArm64CodeImage& image, const EeMemoryBus& bus) noexcept {
    if (image.pageStampCount == 0U ||
        image.pageStampCount > EeDecodedBlockCache::kMaximumCodePages) {
        return false;
    }
    for (std::size_t index = 0U; index < image.pageStampCount; ++index) {
        if (!bus.isCodePageStampCurrent(image.pageStamps[index])) return false;
    }
    return true;
}

EeArm64ExecutableCache::Result EeArm64ExecutableCache::acquire(
    const EeArm64CodeImage& image, const EeMemoryBus& bus) noexcept {
    if (!isCompilableStatus(image.status) ||
        image.codeWordCount == 0U ||
        image.codeWordCount > EeArm64CodeImage::kMaximumWords ||
        image.pageStampCount == 0U ||
        image.pageStampCount > EeDecodedBlockCache::kMaximumCodePages) {
        saturatingIncrement(stats_.malformedImages);
        return {EeArm64ExecutableStatus::InvalidCodeImage, nullptr};
    }

    // A generated image is never published if its guest code or translation
    // stamp changed after decoding/compilation.
    if (!isCurrent(image, bus)) {
        saturatingIncrement(stats_.staleSources);
        return {EeArm64ExecutableStatus::StaleSourceCode, nullptr};
    }

    std::size_t replacementIndex = nextReplacement_;
    for (std::size_t index = 0U; index < slots_.size(); ++index) {
        Slot& slot = slots_[index];
        if (!slot.occupied || slot.source.startPc != image.startPc) continue;

        if (sameImage(slot.source, image) && slot.buffer.valid()) {
            saturatingIncrement(stats_.cacheHits);
            return {EeArm64ExecutableStatus::Ready, &slot.buffer};
        }

        slot.buffer.reset();
        slot.occupied = false;
        slot.source = EeArm64CodeImage{};
        saturatingIncrement(stats_.invalidatedBuffers);
        replacementIndex = index;
        break;
    }

    if (!EeArm64ExecutableBuffer::isSupportedPlatform()) {
        saturatingIncrement(stats_.unsupportedPlatforms);
        return {EeArm64ExecutableStatus::UnsupportedPlatform, nullptr};
    }

    Slot& destination = slots_[replacementIndex];
    if (destination.occupied) {
        destination.buffer.reset();
        destination.occupied = false;
        destination.source = EeArm64CodeImage{};
        saturatingIncrement(stats_.evictedBuffers);
    }

    EeArm64ExecutableStatus status = EeArm64ExecutableStatus::InvalidCodeImage;
    int nativeError = 0;
    bool usedBtiFallback = false;
    if (!destination.buffer.create(image, status, &nativeError, &usedBtiFallback)) {
        stats_.lastNativeError = nativeError;
        if (status == EeArm64ExecutableStatus::AllocationFailed) {
            saturatingIncrement(stats_.allocationFailures);
        } else if (status == EeArm64ExecutableStatus::ProtectionFailed) {
            saturatingIncrement(stats_.protectionFailures);
        } else if (status == EeArm64ExecutableStatus::UnsupportedPlatform) {
            saturatingIncrement(stats_.unsupportedPlatforms);
        } else {
            saturatingIncrement(stats_.malformedImages);
        }
        return {status, nullptr};
    }

    destination.source = image;
    destination.occupied = true;
    nextReplacement_ = (replacementIndex + 1U) % slots_.size();
    saturatingIncrement(stats_.publishedBuffers);
    saturatingIncrement(stats_.publishedCodeBytes,
                        static_cast<std::uint32_t>(destination.buffer.codeBytes()));
    if (usedBtiFallback) saturatingIncrement(stats_.btiFallbacks);
    return {EeArm64ExecutableStatus::Ready, &destination.buffer};
}

void EeArm64ExecutableCache::reset() noexcept {
    for (Slot& slot : slots_) {
        slot.buffer.reset();
        slot.source = EeArm64CodeImage{};
        slot.occupied = false;
    }
    stats_ = Stats{};
    nextReplacement_ = 0U;
}

EeArm64ExecutableCache::Stats EeArm64ExecutableCache::stats() const noexcept {
    Stats snapshot = stats_;
    snapshot.residentBuffers = 0U;
    snapshot.residentBytes = 0U;
    for (const Slot& slot : slots_) {
        if (!slot.occupied || !slot.buffer.valid()) continue;
        saturatingIncrement(snapshot.residentBuffers);
        const std::size_t bytes = slot.buffer.mappedBytes();
        const std::uint32_t safeBytes = bytes > std::numeric_limits<std::uint32_t>::max()
            ? std::numeric_limits<std::uint32_t>::max()
            : static_cast<std::uint32_t>(bytes);
        saturatingIncrement(snapshot.residentBytes, safeBytes);
    }
    return snapshot;
}

} // namespace droidsx2::core::ps2
