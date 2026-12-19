#pragma once

#include "droidsx2/core/ps2/iop_intc.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * Six IOP hardware timers. The device is clocked explicitly by its caller:
 * system-cycle advancement never fabricates pixel-clock or HBlank pulses.
 *
 * The register model covers COUNT/MODE/TARGET, count widths, prescalers,
 * target/overflow latches, one-shot/repeat and pulse/toggle interrupt modes.
 * Video gate synchronization is intentionally not synthesized here.
 */
class IopTimers final {
public:
    static constexpr std::uint32_t kTimerCount = 6U;
    static constexpr std::array<std::uint32_t, kTimerCount> kTimerBases = {
        0x1F801100U, 0x1F801110U, 0x1F801120U,
        0x1F801480U, 0x1F801490U, 0x1F8014A0U
    };

    static constexpr std::uint32_t kCountOffset = 0x0U;
    static constexpr std::uint32_t kModeOffset = 0x4U;
    static constexpr std::uint32_t kTargetOffset = 0x8U;

    explicit IopTimers(IopInterruptController& intc) noexcept : intc_(intc) {}

    void reset() noexcept;

    bool readRegister(std::uint32_t physicalAddress, std::uint8_t width,
                      std::uint64_t& value) const noexcept;
    bool writeRegister(std::uint32_t physicalAddress, std::uint8_t width,
                       std::uint64_t value) noexcept;

    void advanceSystemCycles(std::uint64_t cycles) noexcept;
    bool advanceExternalTicks(std::uint8_t timerIndex,
                              std::uint64_t ticks) noexcept;

    std::uint32_t count(std::uint8_t timerIndex) const noexcept;
    std::uint32_t target(std::uint8_t timerIndex) const noexcept;
    std::uint32_t mode(std::uint8_t timerIndex) const noexcept;

private:
    struct TimerState final {
        std::uint32_t count = 0U;
        std::uint32_t target = 0U;
        std::uint32_t mode = 0U;
        std::uint64_t prescalerRemainder = 0U;
        bool interruptEnabled = false;
        mutable bool compareRaised = false;
        mutable bool overflowRaised = false;
    };

    static std::uint32_t counterMask(std::uint8_t timerIndex) noexcept;
    static std::uint32_t writableModeMask(std::uint8_t timerIndex) noexcept;
    static std::uint32_t interruptSource(std::uint8_t timerIndex) noexcept;
    static std::uint32_t prescaler(std::uint8_t timerIndex,
                                   std::uint32_t mode) noexcept;

    bool decodeRegister(std::uint32_t address, std::uint8_t& timerIndex,
                        std::uint32_t& offset) const noexcept;
    void advanceTicks(std::uint8_t timerIndex,
                      std::uint64_t ticks) noexcept;
    void processInterrupt(std::uint8_t timerIndex,
                          bool compareEvent) noexcept;
    void advanceWithPrescaler(std::uint8_t timerIndex,
                              std::uint64_t ticks) noexcept;

    IopInterruptController& intc_;
    std::array<TimerState, kTimerCount> timers_{};
};

} // namespace droidsx2::core::ps2
