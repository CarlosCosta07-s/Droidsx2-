#include "droidsx2/core/ps2/ee_arm64_executable_cache.hpp"
#include "droidsx2/core/common/scope_guard.hpp"

#include <cstdint>
#include <iostream>
#include <utility>

namespace {
using namespace droidsx2::core::ps2;
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << std::endl;
    }
}

EeArm64CodeImage makeImage(EeMemoryBus& bus, std::uint32_t address) {
    EeArm64CodeImage image{};
    image.status = EeArm64CompileStatus::Compiled;
    image.startPc = address;
    image.resumePc = address + 4U;
    image.sourceInstructionCount = 1U;
    image.compiledInstructionCount = 1U;
    image.codeWordCount = 1U;
    image.pageStampCount = 1U;
    image.words[0] = 0xD65F03C0U; // RET; data only in this test.
    if (!bus.getCodePageStamp(address, image.pageStamps[0])) {
        image.status = EeArm64CompileStatus::InvalidBlock;
    }
    return image;
}

void testScopeGuardLifecycle() {
    int cleanupCalls = 0;
    {
        auto guard = droidsx2::core::common::ScopeGuard(
            [&cleanupCalls]() noexcept { ++cleanupCalls; });
        check(guard.active(), "scope guard starts active");
    }
    check(cleanupCalls == 1,
          "scope guard executes cleanup when leaving scope");

    {
        auto guard = droidsx2::core::common::ScopeGuard(
            [&cleanupCalls]() noexcept { ++cleanupCalls; });
        guard.dismiss();
    }
    check(cleanupCalls == 1,
          "dismiss prevents cleanup after ownership is transferred");

    {
        auto guard = droidsx2::core::common::ScopeGuard(
            [&cleanupCalls]() noexcept { ++cleanupCalls; });
        guard.run();
        guard.run();
    }
    check(cleanupCalls == 2,
          "explicit run executes cleanup exactly once");

    {
        auto original = droidsx2::core::common::ScopeGuard(
            [&cleanupCalls]() noexcept { ++cleanupCalls; });
        auto moved = std::move(original);
        check(!original.active() && moved.active(),
              "moving a scope guard transfers cleanup ownership");
    }
    check(cleanupCalls == 3,
          "moved scope guard executes cleanup once at final scope exit");
}

void testRejectsMalformedImages() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeArm64ExecutableCache cache;
    EeArm64CodeImage malformed{};

    const auto result = cache.acquire(malformed, bus);
    check(result.status == EeArm64ExecutableStatus::InvalidCodeImage &&
              result.buffer == nullptr,
          "malformed code images are rejected before allocation");
    check(cache.stats().malformedImages == 1U,
          "malformed-image diagnostics are counted");
}

void testUnsupportedHostFallsBackWithoutPublishing() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeArm64ExecutableCache cache;
    EeArm64CodeImage image = makeImage(bus, 0x80104000U);

    check(image.status == EeArm64CompileStatus::Compiled,
          "test image captures a valid guest code-page stamp");
    const auto result = cache.acquire(image, bus);
#if defined(__ANDROID__) && defined(__aarch64__)
    check(result.status == EeArm64ExecutableStatus::Ready &&
              result.buffer != nullptr && result.buffer->valid(),
          "Android ARM64 publishes an immutable executable mapping");
    check(result.buffer->entryPoint() != nullptr &&
              (reinterpret_cast<std::uintptr_t>(result.buffer->entryPoint()) & 3U) == 0U,
          "published indirect-call entry starts at the aligned BTI landing pad");
#else
    check(result.status == EeArm64ExecutableStatus::UnsupportedPlatform &&
              result.buffer == nullptr,
          "non-Android or non-ARM64 hosts never create executable mappings");
    check(cache.stats().unsupportedPlatforms == 1U &&
              cache.stats().residentBuffers == 0U,
          "unsupported platforms retain no executable pages");
#endif
}

void testRejectsStaleSourceBeforePublication() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeArm64ExecutableCache cache;
    EeArm64CodeImage image = makeImage(bus, 0x80105000U);

    check(image.status == EeArm64CompileStatus::Compiled,
          "stale-source test captures the initial page generation");
    check(bus.write32(image.startPc, 0x00000000U).succeeded(),
          "guest write modifies the compiled source page");

    const auto result = cache.acquire(image, bus);
    check(result.status == EeArm64ExecutableStatus::StaleSourceCode &&
              result.buffer == nullptr,
          "stale source images are rejected before executable publication");
    check(cache.stats().staleSources == 1U &&
              cache.stats().residentBuffers == 0U,
          "stale-source rejection leaves no executable mapping resident");
}

void testBufferMoveAndInvalidImageSafety() {
    EeArm64ExecutableBuffer first;
    EeArm64ExecutableBuffer second;
    EeArm64CodeImage malformed{};
    EeArm64ExecutableStatus status = EeArm64ExecutableStatus::Ready;

    check(!first.create(malformed, status) &&
              status == EeArm64ExecutableStatus::InvalidCodeImage &&
              !first.valid(),
          "invalid images cannot allocate or expose an entry point");
    second = std::move(first);
    check(!second.valid() && second.entryPoint() == nullptr,
          "moving an empty executable buffer preserves an empty state");
}
} // namespace

int main() {
    testScopeGuardLifecycle();
    testRejectsMalformedImages();
    testUnsupportedHostFallsBackWithoutPublishing();
    testRejectsStaleSourceBeforePublication();
    testBufferMoveAndInvalidImageSafety();
    if (failures != 0) {
        std::cerr << failures << " EE ARM64 executable-cache test(s) failed." << std::endl;
        return 1;
    }
    std::cout << "All EE ARM64 executable-cache tests passed." << std::endl;
    return 0;
}
