#include "droidsx2/core/ps2/ee_intc.hpp"

namespace droidsx2::core::ps2 {

void EeIntc::reset() noexcept {
    status_ = 0U;
    mask_ = 0U;
}

bool EeIntc::decodeAccess(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint32_t& alignedAddress,
    std::uint8_t& lane) noexcept {
    if ((width != 1U && width != 2U && width != 4U) ||
        (physicalAddress & 0x03U) + width > 4U) {
        return false;
    }
    alignedAddress = physicalAddress & ~0x03U;
    lane = static_cast<std::uint8_t>(physicalAddress & 0x03U);
    return true;
}

bool EeIntc::registerValue(
    std::uint32_t address,
    std::uint32_t& value) const noexcept {
    switch (address) {
    case kRegisterStatus: value = status_; return true;
    case kRegisterMask: value = mask_; return true;
    default: return false;
    }
}

bool EeIntc::readRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    std::uint32_t alignedAddress = 0U;
    std::uint8_t lane = 0U;
    if (!decodeAccess(physicalAddress, width, alignedAddress, lane)) {
        return false;
    }

    std::uint32_t raw = 0U;
    if (!registerValue(alignedAddress, raw)) {
        return false;
    }
    const std::uint32_t shift = static_cast<std::uint32_t>(lane) * 8U;
    const std::uint32_t mask = width == 4U
        ? 0xFFFFFFFFU
        : ((1U << (static_cast<std::uint32_t>(width) * 8U)) - 1U);
    value = (raw >> shift) & mask;
    return true;
}

bool EeIntc::writeRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    std::uint32_t alignedAddress = 0U;
    std::uint8_t lane = 0U;
    if (!decodeAccess(physicalAddress, width, alignedAddress, lane)) {
        return false;
    }
    if (alignedAddress != kRegisterStatus &&
        alignedAddress != kRegisterMask) {
        return false;
    }

    const std::uint32_t shift = static_cast<std::uint32_t>(lane) * 8U;
    const std::uint32_t widthMask = width == 4U
        ? 0xFFFFFFFFU
        : ((1U << (static_cast<std::uint32_t>(width) * 8U)) - 1U);
    const std::uint32_t shiftedValue =
        (static_cast<std::uint32_t>(value) & widthMask) << shift;
    return writeFullRegister(alignedAddress, shiftedValue);
}

bool EeIntc::writeFullRegister(
    std::uint32_t address,
    std::uint32_t value) noexcept {
    switch (address) {
    case kRegisterStatus:
        status_ &= ~(value & kSourceMask);
        return true;
    case kRegisterMask:
        mask_ ^= value & kSourceMask;
        return true;
    default:
        return false;
    }
}

void EeIntc::raise(std::uint8_t source) noexcept {
    if (source < kSourceCount) {
        status_ |= 1U << source;
    }
}

} // namespace droidsx2::core::ps2
