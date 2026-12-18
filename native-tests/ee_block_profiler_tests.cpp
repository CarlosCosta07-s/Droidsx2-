#include "droidsx2/core/ps2/ee_block_profiler.hpp"

#include <cstdint>
#include <iostream>

namespace {
using namespace droidsx2::core::ps2;
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << std::endl;
    }
}

void testRepeatedBlocksBecomeHotCandidates() {
    EeBlockProfiler profiler;
    for (std::uint32_t hit = 0U; hit < 40U; ++hit) {
        profiler.recordBlock(0x80001000U, 0x80001020U, 8U);
    }

    EeBlockProfile profile{};
    check(profiler.getProfile(0x80001000U, profile),
          "profile lookup finds a repeatedly executed guest block");
    check(profile.executionCount == 40U,
          "profile counts each completed block execution");
    check(profile.totalInstructionCount == 320U &&
              profile.maxInstructionCount == 8U &&
              profile.lastInstructionCount == 8U,
          "profile tracks aggregate, maximum and most recent block lengths");

    const auto hottest = profiler.hottestBlocks();
    check(hottest[0].startPc == 0x80001000U &&
              hottest[0].executionCount == 40U &&
              hottest[0].averageInstructionCount == 8U,
          "repeated block appears in the hot-block candidate snapshot");
}

void testHashCollisionAndOrdering() {
    EeBlockProfiler profiler;
    // Addresses differ by 0x4000 bytes, producing the same home hash.
    for (std::uint32_t hit = 0U; hit < 24U; ++hit) {
        profiler.recordBlock(0x80002000U, 0x80002010U, 4U);
    }
    for (std::uint32_t hit = 0U; hit < 16U; ++hit) {
        profiler.recordBlock(0x80006000U, 0x80006018U, 6U);
    }
    for (std::uint32_t hit = 0U; hit < 8U; ++hit) {
        profiler.recordBlock(0x8000A000U, 0x8000A008U, 2U);
    }

    EeBlockProfile first{};
    EeBlockProfile second{};
    check(profiler.getProfile(0x80002000U, first) && first.executionCount == 24U,
          "profiler retains first block across hash collisions");
    check(profiler.getProfile(0x80006000U, second) && second.executionCount == 16U,
          "profiler retains second block across hash collisions");

    const auto hottest = profiler.hottestBlocks();
    check(hottest[0].startPc == 0x80002000U &&
              hottest[1].startPc == 0x80006000U &&
              hottest[2].startPc == 0x8000A000U,
          "hot-block snapshot is sorted by execution frequency");
}

void testResetClearsProfiles() {
    EeBlockProfiler profiler;
    for (std::uint32_t hit = 0U; hit < EeBlockProfiler::kHotExecutionThreshold; ++hit) {
        profiler.recordBlock(0x80005000U, 0x80005004U, 1U);
    }
    profiler.reset();

    EeBlockProfile profile{};
    check(!profiler.getProfile(0x80005000U, profile),
          "reset removes stale guest block profiles");
    check(profiler.hottestBlocks()[0].executionCount == 0U,
          "reset clears hot-block candidates");
}
} // namespace

int main() {
    testRepeatedBlocksBecomeHotCandidates();
    testHashCollisionAndOrdering();
    testResetClearsProfiles();

    if (failures != 0) {
        std::cerr << failures << " EE block profiler test(s) failed." << std::endl;
        return 1;
    }
    std::cout << "All EE block profiler tests passed." << std::endl;
    return 0;
}
