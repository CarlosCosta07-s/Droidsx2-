#pragma once

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * First-stage EE root-counter bank.
 *
 * Bus-clock dividers are modeled directly. Clock source 3 uses a deterministic
 * bootstrap HBlank cadence until the GS supplies real scanline timing.
 * Interrupt delivery and gate/vsync/hblank phase coupling remain separate.
 */
class EeTimers final {
public:
    static constexpr std::uint32_t kCounterBase = hardware_data::memory::kEeTimerCounterBase;
    static constexpr std::uint32_t kCounterStride = hardware_data::memory::kEeTimerCounterStride;
    static constexpr std::uint32_t kBootstrapHblankCycles = 18'800U;

    bool read(
        std::uint32_t physicalAddress,
        std::uint8_t width,
        std::uint64_t& value) const noexcept;

    bool write(
        std::uint32_t physicalAddress,
        std::uint8_t width,
        std::uint64_t value) noexcept;

    void advanceCycles(std::uint32_t cycles) noexcept;

    std::uint32_t count(std::uint8_t index) const noexcept;
    std::uint32_t mode(std::uint8_t index) const noexcept;

private:
    enum class Register : std::uint8_t {
        Count,
        Mode,
        Target,
        Hold
    };

    struct Counter final {
        std::uint32_t count = 0;
        std::uint32_t mode = 0;
        std::uint32_t target = 0;
        std::uint32_t hold = 0;
        std::uint32_t cycleRemainder = 0;
        std::uint32_t rate = 2U;
    };

    static bool locateRegister(
        std::uint32_t physicalAddress,
        std::uint8_t width,
        std::uint8_t& counterIndex,
        Register& reg,
        std::uint8_t& byteOffset) noexcept;

    static std::uint32_t readRegister(
        const Counter& counter,
        Register reg) noexcept;

    static void writeRegister(
        Counter& counter,
        Register reg,
        std::uint32_t value) noexcept;

    static void increment(Counter& counter, std::uint32_t amount) noexcept;
    void advanceHblank() noexcept;

    std::array<Counter, 4> counters_{};
    std::uint32_t hblankRemainder_ = 0;
};

} // namespace droidsx2::core::ps2
