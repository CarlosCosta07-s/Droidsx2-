#pragma once

#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * Converts EE clock cycles into IOP clock cycles without losing fractional
 * time between runner batches. The base PS2 clock relationship is 8:1.
 *
 * This divider models clock-domain frequency only. The EE runner currently
 * assigns one provisional EE cycle to each interpreted instruction; accurate
 * per-instruction and stall timing is a separate scheduler task.
 */
class IopClockDivider final {
public:
    static constexpr std::uint64_t kEeCyclesPerIopCycle = 8U;

    std::uint64_t advanceEeCycles(std::uint64_t eeCycles) noexcept {
        const std::uint64_t wholeIopCycles =
            eeCycles / kEeCyclesPerIopCycle;
        const std::uint64_t partialEeCycles =
            eeCycles % kEeCyclesPerIopCycle;
        const std::uint64_t accumulated =
            remainder_ + partialEeCycles;
        remainder_ = accumulated % kEeCyclesPerIopCycle;
        return wholeIopCycles + accumulated / kEeCyclesPerIopCycle;
    }

    void reset() noexcept { remainder_ = 0U; }

    std::uint8_t remainder() const noexcept {
        return static_cast<std::uint8_t>(remainder_);
    }

private:
    std::uint64_t remainder_ = 0U;
};

} // namespace droidsx2::core::ps2
