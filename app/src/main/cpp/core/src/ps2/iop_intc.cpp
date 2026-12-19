#include "droidsx2/core/ps2/iop_intc.hpp"

namespace droidsx2::core::ps2 {

void IopInterruptController::reset() noexcept {
    status_ = 0U;
    mask_ = 0U;
    globalEnabled_ = false;
}

bool IopInterruptController::readRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if (physicalAddress == kStatusAddress && width == 4U) {
        value = status_;
        return true;
    }
    if (physicalAddress == kMaskAddress && width == 4U) {
        value = mask_;
        return true;
    }
    if (physicalAddress == kControlAddress && width == 1U) {
        value = globalEnabled_ ? 1U : 0U;
        globalEnabled_ = false;
        return true;
    }
    return false;
}

bool IopInterruptController::writeRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    if (physicalAddress == kStatusAddress && width == 4U) {
        status_ &= static_cast<std::uint32_t>(value) & kSourceMask;
        return true;
    }
    if (physicalAddress == kMaskAddress && width == 4U) {
        mask_ = static_cast<std::uint32_t>(value) & kSourceMask;
        return true;
    }
    if (physicalAddress == kControlAddress && width == 1U) {
        globalEnabled_ = (value & 1U) != 0U;
        return true;
    }
    return false;
}

void IopInterruptController::raise(std::uint8_t source) noexcept {
    if (source < kSourceCount) {
        status_ |= 1U << source;
    }
}

bool IopInterruptController::interruptPending() const noexcept {
    return globalEnabled_ && (status_ & mask_) != 0U;
}

} // namespace droidsx2::core::ps2
