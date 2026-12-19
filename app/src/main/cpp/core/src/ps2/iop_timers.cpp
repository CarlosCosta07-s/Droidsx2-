#include "droidsx2/core/ps2/iop_timers.hpp"

#include <algorithm>
#include <limits>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kModeGateEnable = 1U << 0U;
constexpr std::uint32_t kModeZeroReturn = 1U << 3U;
constexpr std::uint32_t kModeCompareIrq = 1U << 4U;
constexpr std::uint32_t kModeOverflowIrq = 1U << 5U;
constexpr std::uint32_t kModeRepeat = 1U << 6U;
constexpr std::uint32_t kModeToggle = 1U << 7U;
constexpr std::uint32_t kModeExternalClock = 1U << 8U;
constexpr std::uint32_t kModeTimer2Prescaler = 1U << 9U;
constexpr std::uint32_t kModeInterruptEnabled = 1U << 10U;
constexpr std::uint32_t kModeCompareRaised = 1U << 11U;
constexpr std::uint32_t kModeOverflowRaised = 1U << 12U;
constexpr std::uint32_t kModeTimer345PrescalerMask = 3U << 13U;
constexpr std::uint32_t kMaxCounter16 = 0xFFFFU;
constexpr std::uint64_t kNoTargetEvent = std::numeric_limits<std::uint64_t>::max();
}

void IopTimers::reset() noexcept {
    timers_ = {};
}

std::uint32_t IopTimers::counterMask(std::uint8_t timerIndex) noexcept {
    return timerIndex < 3U ? kMaxCounter16 : 0xFFFFFFFFU;
}

std::uint32_t IopTimers::writableModeMask(std::uint8_t timerIndex) noexcept {
    std::uint32_t mask = 0x01FFU;
    if (timerIndex == 2U) mask |= kModeTimer2Prescaler;
    if (timerIndex >= 4U) mask |= kModeTimer345PrescalerMask;
    return mask;
}

std::uint32_t IopTimers::interruptSource(std::uint8_t timerIndex) noexcept {
    constexpr std::uint8_t sources[kTimerCount] = {4U, 5U, 6U, 14U, 15U, 16U};
    return sources[timerIndex < kTimerCount ? timerIndex : 0U];
}

std::uint32_t IopTimers::prescaler(
    std::uint8_t timerIndex,
    std::uint32_t modeValue) noexcept {
    if (timerIndex == 2U) {
        return (modeValue & kModeTimer2Prescaler) != 0U ? 8U : 1U;
    }
    if (timerIndex >= 4U) {
        switch ((modeValue & kModeTimer345PrescalerMask) >> 13U) {
        case 1U: return 8U;
        case 2U: return 16U;
        case 3U: return 256U;
        default: return 1U;
        }
    }
    return 1U;
}

bool IopTimers::decodeRegister(
    std::uint32_t address,
    std::uint8_t& timerIndex,
    std::uint32_t& offset) const noexcept {
    for (std::uint8_t index = 0U; index < kTimerCount; ++index) {
        const std::uint32_t base = kTimerBases[index];
        if (address >= base && address <= base + kTargetOffset) {
            const std::uint32_t registerOffset = address - base;
            if (registerOffset == kCountOffset ||
                registerOffset == kModeOffset ||
                registerOffset == kTargetOffset) {
                timerIndex = index;
                offset = registerOffset;
                return true;
            }
        }
    }
    return false;
}

bool IopTimers::readRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if (width != 4U) return false;
    std::uint8_t index = 0U;
    std::uint32_t offset = 0U;
    if (!decodeRegister(physicalAddress, index, offset)) return false;

    const TimerState& timer = timers_[index];
    if (offset == kCountOffset) {
        value = timer.count & counterMask(index);
        return true;
    }
    if (offset == kTargetOffset) {
        value = timer.target & counterMask(index);
        return true;
    }

    std::uint32_t modeValue = timer.mode;
    if (timer.interruptEnabled) modeValue |= kModeInterruptEnabled;
    if (timer.compareRaised) modeValue |= kModeCompareRaised;
    if (timer.overflowRaised) modeValue |= kModeOverflowRaised;
    value = modeValue;

    timer.compareRaised = false;
    timer.overflowRaised = false;
    return true;
}

bool IopTimers::writeRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    if (width != 4U) return false;
    std::uint8_t index = 0U;
    std::uint32_t offset = 0U;
    if (!decodeRegister(physicalAddress, index, offset)) return false;

    TimerState& timer = timers_[index];
    const std::uint32_t maskedValue =
        static_cast<std::uint32_t>(value) & counterMask(index);
    if (offset == kCountOffset) {
        timer.count = maskedValue;
        timer.prescalerRemainder = 0U;
        return true;
    }
    if (offset == kTargetOffset) {
        timer.target = maskedValue;
        if ((timer.mode & kModeToggle) == 0U) {
            timer.interruptEnabled = true;
        }
        return true;
    }

    timer.mode = static_cast<std::uint32_t>(value) & writableModeMask(index);
    timer.count = 0U;
    timer.prescalerRemainder = 0U;
    timer.interruptEnabled = true;
    timer.compareRaised = false;
    timer.overflowRaised = false;
    return true;
}

void IopTimers::processInterrupt(
    std::uint8_t timerIndex,
    bool compareEvent) noexcept {
    TimerState& timer = timers_[timerIndex];
    const std::uint32_t eventMask =
        compareEvent ? kModeCompareIrq : kModeOverflowIrq;
    if ((timer.mode & eventMask) == 0U) return;

    const bool repeat = (timer.mode & kModeRepeat) != 0U;
    const bool toggle = (timer.mode & kModeToggle) != 0U;
    bool raiseInterrupt = false;

    if (!repeat) {
        if (!timer.interruptEnabled) return;
        timer.interruptEnabled = false;
        raiseInterrupt = true;
    } else if (toggle) {
        raiseInterrupt = timer.interruptEnabled;
        timer.interruptEnabled = !timer.interruptEnabled;
    } else {
        if (!timer.interruptEnabled) return;
        raiseInterrupt = true;
    }

    if (!raiseInterrupt) return;
    if (compareEvent) timer.compareRaised = true;
    else timer.overflowRaised = true;
    intc_.raise(static_cast<std::uint8_t>(interruptSource(timerIndex)));
}

void IopTimers::advanceTicks(
    std::uint8_t timerIndex,
    std::uint64_t ticks) noexcept {
    if (timerIndex >= kTimerCount || ticks == 0U) return;
    TimerState& timer = timers_[timerIndex];
    const std::uint32_t mask = counterMask(timerIndex);

    // Gate input is supplied by the video timing unit in a later integration.
    // Until then, a timer configured for gate synchronization stays stopped.
    if ((timer.mode & kModeGateEnable) != 0U) return;

    while (ticks != 0U) {
        const std::uint64_t untilOverflow =
            static_cast<std::uint64_t>(mask) - timer.count + 1U;
        const std::uint64_t untilTarget =
            timer.target > timer.count
                ? static_cast<std::uint64_t>(timer.target) - timer.count
                : kNoTargetEvent;
        const std::uint64_t nextEvent = std::min(untilOverflow, untilTarget);

        if (ticks < nextEvent) {
            timer.count = static_cast<std::uint32_t>(
                static_cast<std::uint64_t>(timer.count) + ticks) & mask;
            return;
        }

        timer.count = static_cast<std::uint32_t>(
            static_cast<std::uint64_t>(timer.count) + nextEvent) & mask;
        ticks -= nextEvent;

        const bool targetReached = untilTarget == nextEvent;
        const bool overflowReached = untilOverflow == nextEvent;

        if (targetReached) {
            processInterrupt(timerIndex, true);
            if ((timer.mode & kModeZeroReturn) != 0U) {
                timer.count = 0U;
            }
        }

        if (overflowReached) {
            processInterrupt(timerIndex, false);
            timer.count = 0U;
            if (timer.target == 0U) processInterrupt(timerIndex, true);
        }
    }
}

void IopTimers::advanceWithPrescaler(
    std::uint8_t timerIndex,
    std::uint64_t ticks) noexcept {
    if (timerIndex >= kTimerCount || ticks == 0U) return;
    const std::uint32_t divider = prescaler(timerIndex, timers_[timerIndex].mode);
    const std::uint64_t total = ticks + timers_[timerIndex].prescalerRemainder;
    const std::uint64_t timerTicks = total / divider;
    timers_[timerIndex].prescalerRemainder = total % divider;
    advanceTicks(timerIndex, timerTicks);
}

void IopTimers::advanceSystemCycles(std::uint64_t cycles) noexcept {
    if (cycles == 0U) return;
    for (std::uint8_t index = 0U; index < kTimerCount; ++index) {
        const TimerState& timer = timers_[index];
        const bool hasExternalClock =
            (timer.mode & kModeExternalClock) != 0U &&
            (index == 0U || index == 1U || index == 3U);
        if (!hasExternalClock) {
            advanceWithPrescaler(index, cycles);
        }
    }
}

bool IopTimers::advanceExternalTicks(
    std::uint8_t timerIndex,
    std::uint64_t ticks) noexcept {
    if (timerIndex >= kTimerCount) return false;
    if ((timerIndex != 0U && timerIndex != 1U && timerIndex != 3U) ||
        (timers_[timerIndex].mode & kModeExternalClock) == 0U) {
        return false;
    }
    advanceWithPrescaler(timerIndex, ticks);
    return true;
}

std::uint32_t IopTimers::count(std::uint8_t timerIndex) const noexcept {
    return timerIndex < kTimerCount ? timers_[timerIndex].count : 0U;
}

std::uint32_t IopTimers::target(std::uint8_t timerIndex) const noexcept {
    return timerIndex < kTimerCount ? timers_[timerIndex].target : 0U;
}

std::uint32_t IopTimers::mode(std::uint8_t timerIndex) const noexcept {
    if (timerIndex >= kTimerCount) return 0U;
    const TimerState& timer = timers_[timerIndex];
    std::uint32_t value = timer.mode;
    if (timer.interruptEnabled) value |= kModeInterruptEnabled;
    if (timer.compareRaised) value |= kModeCompareRaised;
    if (timer.overflowRaised) value |= kModeOverflowRaised;
    return value;
}

} // namespace droidsx2::core::ps2
