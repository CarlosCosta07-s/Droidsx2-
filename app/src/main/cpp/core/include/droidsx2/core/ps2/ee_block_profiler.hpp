#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace droidsx2::core::ps2 {

struct EeBlockProfile final {
    bool valid = false;
    std::uint32_t startPc = 0U;
    std::uint32_t lastEndPc = 0U;
    std::uint32_t executionCount = 0U;
    std::uint32_t maxInstructionCount = 0U;
    std::uint64_t totalInstructionCount = 0U;
    std::uint32_t lastInstructionCount = 0U;
};

struct EeHotBlock final {
    std::uint32_t startPc = 0U;
    std::uint32_t lastEndPc = 0U;
    std::uint32_t executionCount = 0U;
    std::uint32_t averageInstructionCount = 0U;
    std::uint32_t maxInstructionCount = 0U;
};

/** Fixed-memory profiler used to select guest blocks for future ARM64 recompilation. */
class EeBlockProfiler final {
public:
    static constexpr std::size_t kProfileCapacity = 1024U;
    static constexpr std::size_t kHotBlockCapacity = 4U;
    static constexpr std::uint32_t kHotExecutionThreshold = 8U;

    void reset() noexcept {
        profiles_.fill(EeBlockProfile{});
    }

    // Called only when a basic block closes. No dynamic allocation is performed.
    void recordBlock(std::uint32_t startPc,
                     std::uint32_t endPc,
                     std::uint32_t instructionCount) noexcept {
        if (instructionCount == 0U) {
            return;
        }
        EeBlockProfile* profile = findOrCreate(startPc);
        if (profile == nullptr) {
            return;
        }

        saturatingIncrement(profile->executionCount, 1U);
        saturatingIncrement(profile->totalInstructionCount,
                            static_cast<std::uint64_t>(instructionCount));
        profile->maxInstructionCount =
            profile->maxInstructionCount > instructionCount
                ? profile->maxInstructionCount
                : instructionCount;
        profile->lastInstructionCount = instructionCount;
        profile->lastEndPc = endPc;
    }

    bool getProfile(std::uint32_t startPc, EeBlockProfile& profile) const noexcept {
        const EeBlockProfile* found = find(startPc);
        if (found == nullptr) {
            return false;
        }
        profile = *found;
        return true;
    }

    std::array<EeHotBlock, kHotBlockCapacity> hottestBlocks() const noexcept {
        std::array<EeHotBlock, kHotBlockCapacity> hottest{};
        for (const EeBlockProfile& profile : profiles_) {
            if (!profile.valid || profile.executionCount < kHotExecutionThreshold) {
                continue;
            }
            const EeHotBlock candidate{
                profile.startPc,
                profile.lastEndPc,
                profile.executionCount,
                static_cast<std::uint32_t>(
                    profile.totalInstructionCount / profile.executionCount),
                profile.maxInstructionCount
            };

            for (std::size_t index = 0U; index < hottest.size(); ++index) {
                if (hottest[index].executionCount == 0U ||
                    ranksAhead(candidate, hottest[index])) {
                    for (std::size_t move = hottest.size() - 1U; move > index; --move) {
                        hottest[move] = hottest[move - 1U];
                    }
                    hottest[index] = candidate;
                    break;
                }
            }
        }
        return hottest;
    }

private:
    template <typename T>
    static void saturatingIncrement(T& value, T amount) noexcept {
        const T maximum = std::numeric_limits<T>::max();
        value = amount > maximum - value ? maximum : static_cast<T>(value + amount);
    }

    static bool ranksAhead(const EeHotBlock& candidate,
                           const EeHotBlock& current) noexcept {
        if (candidate.executionCount != current.executionCount) {
            return candidate.executionCount > current.executionCount;
        }
        if (candidate.averageInstructionCount != current.averageInstructionCount) {
            return candidate.averageInstructionCount > current.averageInstructionCount;
        }
        return candidate.startPc < current.startPc;
    }

    std::size_t hashPc(std::uint32_t pc) const noexcept {
        const std::uint32_t wordAddress = pc >> 2U;
        return static_cast<std::size_t>(
            (wordAddress * 0x9E3779B1U) &
            static_cast<std::uint32_t>(kProfileCapacity - 1U));
    }

    EeBlockProfile* findOrCreate(std::uint32_t startPc) noexcept {
        const std::size_t first = hashPc(startPc);
        for (std::size_t probe = 0U; probe < kProfileCapacity; ++probe) {
            const std::size_t index = (first + probe) & (kProfileCapacity - 1U);
            EeBlockProfile& profile = profiles_[index];
            if (!profile.valid || profile.startPc == startPc) {
                if (!profile.valid) {
                    profile = EeBlockProfile{};
                    profile.valid = true;
                    profile.startPc = startPc;
                }
                return &profile;
            }
        }

        // The table is bounded; replace its home slot rather than allocating.
        EeBlockProfile& replacement = profiles_[first];
        replacement = EeBlockProfile{};
        replacement.valid = true;
        replacement.startPc = startPc;
        return &replacement;
    }

    const EeBlockProfile* find(std::uint32_t startPc) const noexcept {
        const std::size_t first = hashPc(startPc);
        for (std::size_t probe = 0U; probe < kProfileCapacity; ++probe) {
            const std::size_t index = (first + probe) & (kProfileCapacity - 1U);
            const EeBlockProfile& profile = profiles_[index];
            if (!profile.valid) {
                return nullptr;
            }
            if (profile.startPc == startPc) {
                return &profile;
            }
        }
        return nullptr;
    }

    std::array<EeBlockProfile, kProfileCapacity> profiles_{};
};

} // namespace droidsx2::core::ps2
