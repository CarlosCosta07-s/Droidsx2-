#include "droidsx2/core/ps2/ee_timers.hpp"
#include "droidsx2/core/ps2/hardware_data.hpp"

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kRegisterCountOffset = hardware_data::memory::kEeTimerCountOffset;
constexpr std::uint32_t kRegisterModeOffset = hardware_data::memory::kEeTimerModeOffset;
constexpr std::uint32_t kRegisterTargetOffset = hardware_data::memory::kEeTimerTargetOffset;
constexpr std::uint32_t kRegisterHoldOffset = hardware_data::memory::kEeTimerHoldOffset;
constexpr std::uint32_t kRegisterFutureTarget = 0x00010000U;

constexpr std::uint32_t kModeClockSourceMask = 0x00000003U;
constexpr std::uint32_t kModeGateEnable = 1U << 2U;
constexpr std::uint32_t kModeZeroReturn = 1U << 6U;
constexpr std::uint32_t kModeCounting = 1U << 7U;
constexpr std::uint32_t kModeTargetInterrupt = 1U << 8U;
constexpr std::uint32_t kModeOverflowInterrupt = 1U << 9U;
constexpr std::uint32_t kModeTargetReached = 1U << 10U;
constexpr std::uint32_t kModeOverflowReached = 1U << 11U;
constexpr std::uint32_t kModeStatusMask = kModeTargetReached | kModeOverflowReached;

constexpr std::uint64_t widthMask(std::uint8_t width) noexcept {
    return width >= 8U ? 0xFFFFFFFFFFFFFFFFULL :
           ((1ULL << (static_cast<std::uint32_t>(width) * 8U)) - 1ULL);
}
} // namespace

bool EeTimers::locateRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint8_t& counterIndex,
    Register& reg,
    std::uint8_t& byteOffset) noexcept {
    if (width != 1U && width != 2U && width != 4U) {
        return false;
    }

    for (std::uint8_t index = 0; index < 4U; ++index) {
        const std::uint32_t base = kCounterBase +
            static_cast<std::uint32_t>(index) * kCounterStride;
        if (physicalAddress < base || physicalAddress >= base + 0x40U) {
            continue;
        }

        const std::uint32_t offset = physicalAddress - base;
        const std::uint32_t registerOffset = offset & ~0x3U;
        if (registerOffset == kRegisterCountOffset) {
            reg = Register::Count;
        } else if (registerOffset == kRegisterModeOffset) {
            reg = Register::Mode;
        } else if (registerOffset == kRegisterTargetOffset) {
            reg = Register::Target;
        } else if (registerOffset == kRegisterHoldOffset && index < 2U) {
            reg = Register::Hold;
        } else {
            return false;
        }

        byteOffset = static_cast<std::uint8_t>(offset & 0x3U);
        if (static_cast<std::uint32_t>(byteOffset) + width > 4U) {
            return false;
        }

        counterIndex = index;
        return true;
    }
    return false;
}

std::uint32_t EeTimers::readRegister(
    const Counter& counter,
    Register reg) noexcept {
    switch (reg) {
    case Register::Count: return counter.count & 0xFFFFU;
    case Register::Mode: return counter.mode & 0x0FFFU;
    case Register::Target: return counter.target & 0xFFFFU;
    case Register::Hold: return counter.hold & 0xFFFFU;
    }
    return 0U;
}

void EeTimers::writeRegister(
    Counter& counter,
    Register reg,
    std::uint32_t value) noexcept {
    switch (reg) {
    case Register::Count:
        counter.count = value & 0xFFFFU;
        counter.target &= 0xFFFFU;
        if (counter.count >= counter.target) {
            counter.target |= kRegisterFutureTarget;
        }
        break;

    case Register::Mode: {
        // TargetReached and OverflowReached are write-one-to-clear status bits.
        std::uint32_t status = counter.mode & kModeStatusMask;
        status &= ~(value & kModeStatusMask);
        counter.mode = status | (value & 0x03FFU);

        switch (counter.mode & kModeClockSourceMask) {
        case 0U: counter.rate = 2U; break;
        case 1U: counter.rate = 32U; break;
        case 2U: counter.rate = 512U; break;
        case 3U: counter.rate = 1U; break; // HBlank events, not bus-clock cycles.
        }
        counter.cycleRemainder = 0U;
        break;
    }

    case Register::Target:
        counter.target = value & 0xFFFFU;
        if (counter.target <= counter.count) {
            counter.target |= kRegisterFutureTarget;
        }
        break;

    case Register::Hold:
        counter.hold = value & 0xFFFFU;
        break;
    }
}

bool EeTimers::read(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    std::uint8_t index = 0U;
    std::uint8_t byteOffset = 0U;
    Register reg = Register::Count;
    if (!locateRegister(physicalAddress, width, index, reg, byteOffset)) {
        return false;
    }

    const std::uint32_t registerValue = readRegister(counters_[index], reg);
    value = (registerValue >> (static_cast<std::uint32_t>(byteOffset) * 8U)) &
            static_cast<std::uint32_t>(widthMask(width));
    return true;
}

bool EeTimers::write(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    std::uint8_t index = 0U;
    std::uint8_t byteOffset = 0U;
    Register reg = Register::Count;
    if (!locateRegister(physicalAddress, width, index, reg, byteOffset)) {
        return false;
    }

    Counter& counter = counters_[index];
    const std::uint32_t oldValue = readRegister(counter, reg);
    const std::uint32_t shiftedMask =
        static_cast<std::uint32_t>(widthMask(width) << (static_cast<std::uint32_t>(byteOffset) * 8U));
    const std::uint32_t shiftedValue =
        static_cast<std::uint32_t>(value << (static_cast<std::uint32_t>(byteOffset) * 8U));
    const std::uint32_t merged = (oldValue & ~shiftedMask) | (shiftedValue & shiftedMask);
    writeRegister(counter, reg, merged);
    return true;
}

void EeTimers::increment(Counter& counter, std::uint32_t amount) noexcept {
    if (amount == 0U) {
        return;
    }

    const std::uint64_t total = static_cast<std::uint64_t>(counter.count) + amount;
    counter.count = static_cast<std::uint32_t>(total);

    if (counter.target <= 0xFFFFU && counter.count >= counter.target) {
        if ((counter.mode & kModeTargetInterrupt) != 0U) {
            counter.mode |= kModeTargetReached;
        }

        if ((counter.mode & kModeZeroReturn) != 0U && counter.target != 0U) {
            counter.count -= counter.target;
        } else {
            counter.target |= kRegisterFutureTarget;
        }
    }

    if (counter.count > 0xFFFFU) {
        if ((counter.mode & kModeOverflowInterrupt) != 0U) {
            counter.mode |= kModeOverflowReached;
        }
        counter.count -= 0x10000U;
        counter.target &= 0xFFFFU;
    }
}

void EeTimers::advanceHblank() noexcept {
    for (Counter& counter : counters_) {
        if ((counter.mode & kModeCounting) == 0U ||
            (counter.mode & kModeGateEnable) != 0U ||
            (counter.mode & kModeClockSourceMask) != 3U) {
            continue;
        }
        increment(counter, 1U);
    }
}

void EeTimers::advanceCycles(std::uint32_t cycles) noexcept {
    for (Counter& counter : counters_) {
        if ((counter.mode & kModeCounting) == 0U ||
            (counter.mode & kModeGateEnable) != 0U) {
            continue;
        }

        const std::uint32_t clockSource = counter.mode & kModeClockSourceMask;
        if (clockSource == 3U) {
            continue;
        }

        const std::uint64_t accumulated =
            static_cast<std::uint64_t>(counter.cycleRemainder) + cycles;
        const std::uint32_t ticks =
            static_cast<std::uint32_t>(accumulated / counter.rate);
        counter.cycleRemainder =
            static_cast<std::uint32_t>(accumulated % counter.rate);
        increment(counter, ticks);
    }

    hblankRemainder_ += cycles;
    while (hblankRemainder_ >= kBootstrapHblankCycles) {
        hblankRemainder_ -= kBootstrapHblankCycles;
        advanceHblank();
    }
}

std::uint32_t EeTimers::count(std::uint8_t index) const noexcept {
    return index < counters_.size() ? counters_[index].count & 0xFFFFU : 0U;
}

std::uint32_t EeTimers::mode(std::uint8_t index) const noexcept {
    return index < counters_.size() ? counters_[index].mode & 0x0FFFU : 0U;
}

} // namespace droidsx2::core::ps2
