#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <cstddef>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kKseg0Base = 0x80000000U;
constexpr std::uint32_t kKseg1Base = 0xA0000000U;
constexpr std::uint32_t kKsegEnd = 0xC0000000U;
constexpr std::uint32_t kPhysicalAddressMask = 0x1FFFFFFFU;
constexpr std::uint8_t kKseg0Cached = 3U;
constexpr std::uint8_t kKseg1Uncached = 2U;
constexpr std::uint32_t kTimerStart = 0x10000000U;
constexpr std::uint32_t kTimerEnd = 0x10002000U;
constexpr std::uint32_t kDmacExtensionStart = 0x1000F500U;
constexpr std::uint32_t kDmacExtensionEnd = 0x1000F600U;

constexpr bool isSupportedWidth(std::uint8_t width) noexcept {
    return width == 1U || width == 2U || width == 4U || width == 8U || width == 16U;
}
} // namespace



bool EeMemoryBus::isDeviceRegion(std::uint32_t physicalAddress) noexcept {
    return (physicalAddress >= kTimerStart && physicalAddress < kTimerEnd) ||
           (physicalAddress >= kDmacExtensionStart && physicalAddress < kDmacExtensionEnd);
}

bool EeMemoryBus::readDevice(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if (timers_.read(physicalAddress, width, value)) {
        return true;
    }

    if (physicalAddress >= kDmacExtensionStart &&
        physicalAddress < kDmacExtensionEnd &&
        width <= 8U &&
        physicalAddress + width <= kDmacExtensionEnd) {
        value = 0U;
        const std::size_t offset = physicalAddress - kDmacExtensionStart;
        for (std::uint8_t byte = 0U; byte < width; ++byte) {
            value |= static_cast<std::uint64_t>(dmacExtension_[offset + byte]) <<
                     (static_cast<std::uint32_t>(byte) * 8U);
        }
        return true;
    }
    return false;
}

bool EeMemoryBus::writeDevice(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    if (timers_.write(physicalAddress, width, value)) {
        return true;
    }

    if (physicalAddress >= kDmacExtensionStart &&
        physicalAddress < kDmacExtensionEnd &&
        width <= 8U &&
        physicalAddress + width <= kDmacExtensionEnd) {
        const std::size_t offset = physicalAddress - kDmacExtensionStart;
        for (std::uint8_t byte = 0U; byte < width; ++byte) {
            dmacExtension_[offset + byte] = static_cast<std::uint8_t>(
                (value >> (static_cast<std::uint32_t>(byte) * 8U)) & 0xFFU);
        }
        return true;
    }
    return false;
}

EeMemoryFault EeMemoryBus::mapTlbFault(EeTlbFault fault) noexcept {
    switch (fault) {
    case EeTlbFault::None: return EeMemoryFault::None;
    case EeTlbFault::Miss: return EeMemoryFault::TlbMiss;
    case EeTlbFault::Invalid: return EeMemoryFault::TlbInvalid;
    case EeTlbFault::Modified: return EeMemoryFault::TlbModified;
    }
    return EeMemoryFault::BusError;
}

EeMemoryAccessResult EeMemoryBus::accessFailure(
    std::uint32_t virtualAddress,
    EeMemoryFault fault) noexcept {
    EeMemoryAccessResult result{};
    result.fault = fault;
    result.virtualAddress = virtualAddress;
    return result;
}

EeMemoryAccessResult EeMemoryBus::translate(
    std::uint32_t virtualAddress,
    std::uint8_t width,
    EeTlbAccess access) const noexcept {
    if (!isSupportedWidth(width)) {
        return accessFailure(virtualAddress, EeMemoryFault::BusError);
    }

    if (width > 1U && (virtualAddress & (static_cast<std::uint32_t>(width) - 1U)) != 0U) {
        return accessFailure(virtualAddress, EeMemoryFault::AddressError);
    }

    // KSEG0 and KSEG1 are the EE's direct-mapped kernel segments.
    if (virtualAddress >= kKseg0Base && virtualAddress < kKsegEnd) {
        EeMemoryAccessResult result{};
        result.fault = EeMemoryFault::None;
        result.virtualAddress = virtualAddress;
        result.physicalAddress = virtualAddress & kPhysicalAddressMask;
        result.cacheMode = virtualAddress < kKseg1Base ? kKseg0Cached : kKseg1Uncached;
        result.directMapped = true;
        return result;
    }

    const EeTlbResult translated = cop0_.translate(virtualAddress, access);
    const EeMemoryFault fault = mapTlbFault(translated.fault);
    if (fault != EeMemoryFault::None) {
        EeMemoryAccessResult result = accessFailure(virtualAddress, fault);
        result.tlbIndex = translated.index;
        return result;
    }

    EeMemoryAccessResult result{};
    result.fault = EeMemoryFault::None;
    result.virtualAddress = virtualAddress;
    result.physicalAddress = translated.physicalAddress;
    result.cacheMode = translated.cacheMode;
    result.tlbIndex = translated.index;
    return result;
}

bool EeMemoryBus::getCodePageStamp(std::uint32_t virtualAddress,
                                   EeCodePageStamp& stamp) const noexcept {
    const EeMemoryAccessResult translated =
        translate(virtualAddress, 1U, EeTlbAccess::Execute);
    if (!translated.succeeded() || isDeviceRegion(translated.physicalAddress)) {
        return false;
    }

    std::uint64_t generation = 0U;
    if (!memory_.getCodePageVersion(translated.physicalAddress, generation)) {
        return false;
    }
    constexpr std::uint32_t pageMask =
        ~static_cast<std::uint32_t>(EeMemory::kCodePageSize - 1U);
    stamp.virtualPageBase = virtualAddress & pageMask;
    stamp.physicalPageBase = translated.physicalAddress & pageMask;
    stamp.generation = generation;
    stamp.cacheMode = translated.cacheMode;
    return true;
}

bool EeMemoryBus::isCodePageStampCurrent(const EeCodePageStamp& stamp) const noexcept {
    EeCodePageStamp current{};
    return getCodePageStamp(stamp.virtualPageBase, current) &&
           current.virtualPageBase == stamp.virtualPageBase &&
           current.physicalPageBase == stamp.physicalPageBase &&
           current.generation == stamp.generation &&
           current.cacheMode == stamp.cacheMode;
}

EeExceptionResult EeMemoryBus::enterExceptionForFault(
    const EeMemoryAccessResult& accessResult,
    EeTlbAccess access,
    std::uint32_t currentPc,
    bool inBranchDelaySlot) noexcept {
    if (accessResult.succeeded()) {
        return {false, false, false, currentPc};
    }

    EeExceptionCode code = EeExceptionCode::DataBus;
    bool hasBadAddress = false;

    switch (accessResult.fault) {
    case EeMemoryFault::None:
        return {false, false, false, currentPc};

    case EeMemoryFault::AddressError:
        code = access == EeTlbAccess::Write ?
            EeExceptionCode::AddressStore : EeExceptionCode::AddressLoad;
        hasBadAddress = true;
        break;

    case EeMemoryFault::TlbMiss:
    case EeMemoryFault::TlbInvalid:
        code = access == EeTlbAccess::Write ?
            EeExceptionCode::TlbStore : EeExceptionCode::TlbLoad;
        hasBadAddress = true;
        break;

    case EeMemoryFault::TlbModified:
        code = EeExceptionCode::TlbModified;
        hasBadAddress = true;
        break;

    case EeMemoryFault::BusError:
        code = access == EeTlbAccess::Execute ?
            EeExceptionCode::InstructionBus : EeExceptionCode::DataBus;
        break;
    }

    return cop0_.enterException(
        code,
        currentPc,
        inBranchDelaySlot,
        hasBadAddress,
        accessResult.virtualAddress);
}

EeMemoryAccessResult EeMemoryBus::fetch32(
    std::uint32_t virtualAddress,
    std::uint32_t& value) const noexcept {
    auto result = translate(virtualAddress, 4U, EeTlbAccess::Execute);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress) ||
        !memory_.read32(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}

EeMemoryAccessResult EeMemoryBus::read8(
    std::uint32_t virtualAddress, std::uint8_t& value) const noexcept {
    auto result = translate(virtualAddress, 1U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        std::uint64_t deviceValue = 0U;
        if (!readDevice(result.physicalAddress, 1U, deviceValue))
            result.fault = EeMemoryFault::BusError;
        else
            value = static_cast<std::uint8_t>(deviceValue);
    } else if (!memory_.read8(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::read16(
    std::uint32_t virtualAddress, std::uint16_t& value) const noexcept {
    auto result = translate(virtualAddress, 2U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        std::uint64_t deviceValue = 0U;
        if (!readDevice(result.physicalAddress, 2U, deviceValue))
            result.fault = EeMemoryFault::BusError;
        else
            value = static_cast<std::uint16_t>(deviceValue);
    } else if (!memory_.read16(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::read32(
    std::uint32_t virtualAddress, std::uint32_t& value) const noexcept {
    auto result = translate(virtualAddress, 4U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        std::uint64_t deviceValue = 0U;
        if (!readDevice(result.physicalAddress, 4U, deviceValue))
            result.fault = EeMemoryFault::BusError;
        else
            value = static_cast<std::uint32_t>(deviceValue);
    } else if (!memory_.read32(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::read64(
    std::uint32_t virtualAddress, std::uint64_t& value) const noexcept {
    auto result = translate(virtualAddress, 8U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!readDevice(result.physicalAddress, 8U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.read64(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}

EeMemoryAccessResult EeMemoryBus::read128(
    std::uint32_t virtualAddress,
    std::uint64_t& low,
    std::uint64_t& high) const noexcept {
    auto result = translate(virtualAddress, 16U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;

    if (result.physicalAddress > 0xFFFFFFF7U) {
        result.fault = EeMemoryFault::BusError;
        return result;
    }

    if (isDeviceRegion(result.physicalAddress) ||
        isDeviceRegion(result.physicalAddress + 8U)) {
        result.fault = EeMemoryFault::BusError;
        return result;
    }

    std::uint64_t lowValue = 0U;
    std::uint64_t highValue = 0U;
    if (!memory_.read64(result.physicalAddress, lowValue) ||
        !memory_.read64(result.physicalAddress + 8U, highValue)) {
        result.fault = EeMemoryFault::BusError;
        return result;
    }

    low = lowValue;
    high = highValue;
    return result;
}


EeMemoryAccessResult EeMemoryBus::write8(
    std::uint32_t virtualAddress, std::uint8_t value) noexcept {
    auto result = translate(virtualAddress, 1U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 1U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write8(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::write16(
    std::uint32_t virtualAddress, std::uint16_t value) noexcept {
    auto result = translate(virtualAddress, 2U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 2U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write16(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::write32(
    std::uint32_t virtualAddress, std::uint32_t value) noexcept {
    auto result = translate(virtualAddress, 4U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 4U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write32(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::write64(
    std::uint32_t virtualAddress, std::uint64_t value) noexcept {
    auto result = translate(virtualAddress, 8U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 8U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write64(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}

EeMemoryAccessResult EeMemoryBus::write128(
    std::uint32_t virtualAddress,
    std::uint64_t low,
    std::uint64_t high) noexcept {
    auto result = translate(virtualAddress, 16U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;

    if (result.physicalAddress > 0xFFFFFFF7U ||
        isDeviceRegion(result.physicalAddress) ||
        isDeviceRegion(result.physicalAddress + 8U)) {
        result.fault = EeMemoryFault::BusError;
        return result;
    }

    if (!memory_.write64(result.physicalAddress, low) ||
        !memory_.write64(result.physicalAddress + 8U, high)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}


} // namespace droidsx2::core::ps2
