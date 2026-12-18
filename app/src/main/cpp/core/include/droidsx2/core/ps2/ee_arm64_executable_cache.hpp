#pragma once

#include "droidsx2/core/ps2/ee_arm64_block_compiler.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

enum class EeArm64ExecutableStatus : std::uint8_t {
    Ready,
    UnsupportedPlatform,
    InvalidCodeImage,
    StaleSourceCode,
    AllocationFailed,
    ProtectionFailed
};

/**
 * Owns one immutable AArch64 code mapping.
 *
 * Android ARM64 publication is W^X: mmap creates RW memory without execute
 * permission, the code is copied and the instruction cache is synchronized,
 * then mprotect changes the mapping to RX. The mapping is deliberately never
 * invoked by this milestone; callers continue to use the reference interpreter.
 */
class EeArm64ExecutableBuffer final {
public:
    EeArm64ExecutableBuffer() noexcept = default;
    ~EeArm64ExecutableBuffer();

    EeArm64ExecutableBuffer(const EeArm64ExecutableBuffer&) = delete;
    EeArm64ExecutableBuffer& operator=(const EeArm64ExecutableBuffer&) = delete;
    EeArm64ExecutableBuffer(EeArm64ExecutableBuffer&& other) noexcept;
    EeArm64ExecutableBuffer& operator=(EeArm64ExecutableBuffer&& other) noexcept;

    bool create(const EeArm64CodeImage& image,
                EeArm64ExecutableStatus& status,
                int* nativeError = nullptr,
                bool* usedBtiFallback = nullptr) noexcept;
    void reset() noexcept;

    bool valid() const noexcept { return mapping_ != nullptr; }
    const void* entryPoint() const noexcept;
    std::size_t mappedBytes() const noexcept { return mappedBytes_; }
    std::size_t codeBytes() const noexcept { return codeBytes_; }

    static bool isSupportedPlatform() noexcept;

private:
    void* mapping_ = nullptr;
    std::size_t mappedBytes_ = 0U;
    std::size_t codeBytes_ = 0U;
};

class EeArm64ExecutableCache final {
public:
    static constexpr std::size_t kCapacity = 4U;

    struct Stats final {
        std::uint32_t residentBuffers = 0U;
        std::uint32_t cacheHits = 0U;
        std::uint32_t publishedBuffers = 0U;
        std::uint32_t invalidatedBuffers = 0U;
        std::uint32_t evictedBuffers = 0U;
        std::uint32_t allocationFailures = 0U;
        std::uint32_t protectionFailures = 0U;
        std::uint32_t staleSources = 0U;
        std::uint32_t unsupportedPlatforms = 0U;
        std::uint32_t malformedImages = 0U;
        std::uint32_t btiFallbacks = 0U;
        std::uint32_t residentBytes = 0U;
        std::uint32_t publishedCodeBytes = 0U;
        std::int32_t lastNativeError = 0;
    };

    struct Result final {
        EeArm64ExecutableStatus status = EeArm64ExecutableStatus::InvalidCodeImage;
        const EeArm64ExecutableBuffer* buffer = nullptr;
    };

    Result acquire(const EeArm64CodeImage& image,
                   const EeMemoryBus& bus) noexcept;
    void reset() noexcept;
    Stats stats() const noexcept;

private:
    struct Slot final {
        bool occupied = false;
        EeArm64CodeImage source{};
        EeArm64ExecutableBuffer buffer{};
    };

    static void saturatingIncrement(std::uint32_t& value,
                                    std::uint32_t amount = 1U) noexcept;
    static bool isCurrent(const EeArm64CodeImage& image,
                          const EeMemoryBus& bus) noexcept;
    static bool sameStamp(const EeCodePageStamp& left,
                          const EeCodePageStamp& right) noexcept;
    static bool sameImage(const EeArm64CodeImage& left,
                          const EeArm64CodeImage& right) noexcept;

    std::array<Slot, kCapacity> slots_{};
    Stats stats_{};
    std::size_t nextReplacement_ = 0U;
};

} // namespace droidsx2::core::ps2
