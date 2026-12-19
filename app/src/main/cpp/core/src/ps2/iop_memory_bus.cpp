#include "droidsx2/core/ps2/iop_memory_bus.hpp"

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kKseg0Base = hardware_data::memory::kKseg0Base;
constexpr std::uint32_t kKsegEnd = hardware_data::memory::kKsegEnd;
constexpr std::uint32_t kPhysicalAddressMask =
    hardware_data::memory::kPhysicalAddressMask;
}

void IopMemoryBus::reset() noexcept {
    hardwarePage3_.fill(0U);
    interruptController_.reset();
    timers_.reset();
    sifDma_.reset();
    sif_.reset();
}

void IopMemoryBus::advanceIopCycles(std::uint64_t cycles) noexcept {
    // Advance timer state and the SIF DMA engines at each IOP cycle boundary.
    // This keeps DMA progress proportional to elapsed IOP time instead of
    // draining an entire FIFO-sized batch from a single host-side call.
    for (std::uint64_t cycle = 0U; cycle < cycles; ++cycle) {
        timers_.advanceSystemCycles(1U);
        sifDma_.service(kSifDmaWordsPerIopCycle);
    }
}
std::uint32_t IopMemoryBus::normalizeAddress(std::uint32_t address) noexcept {
    if (address >= kKseg0Base && address < kKsegEnd) {
        return address & kPhysicalAddressMask;
    }
    return address;
}

bool IopMemoryBus::readHardwarePage3(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if (width == 0U || width > 8U || physicalAddress < kHardwarePage3Base) {
        return false;
    }
    const std::uint64_t end =
        static_cast<std::uint64_t>(physicalAddress) + width;
    if (end > kHardwarePage3End) return false;

    if (width == 1U &&
        physicalAddress == hardware_data::iop::kToolConfigSwitches) {
        value = hardware_data::iop::kToolConfigSwitchesReadback;
        return true;
    }
    if (width == 1U &&
        physicalAddress == hardware_data::iop::kToolBoardId) {
        value = hardware_data::iop::kToolBoardIdReadback;
        return true;
    }

    const std::size_t offset = physicalAddress - kHardwarePage3Base;
    std::uint64_t result = 0U;
    for (std::uint8_t byte = 0U; byte < width; ++byte) {
        result |= static_cast<std::uint64_t>(hardwarePage3_[offset + byte]) <<
                  (static_cast<std::uint32_t>(byte) * 8U);
    }
    value = result;
    return true;
}

bool IopMemoryBus::writeHardwarePage3(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    if (width == 0U || width > 8U || physicalAddress < kHardwarePage3Base) {
        return false;
    }
    const std::uint64_t end =
        static_cast<std::uint64_t>(physicalAddress) + width;
    if (end > kHardwarePage3End) return false;

    const std::size_t offset = physicalAddress - kHardwarePage3Base;
    for (std::uint8_t byte = 0U; byte < width; ++byte) {
        hardwarePage3_[offset + byte] = static_cast<std::uint8_t>(
            (value >> (static_cast<std::uint32_t>(byte) * 8U)) & 0xFFU);
    }
    return true;
}

bool IopMemoryBus::read(
    std::uint32_t address, std::uint8_t width,
    std::uint64_t& value) const noexcept {
    const std::uint32_t physicalAddress = normalizeAddress(address);
    if (sifDma_.readRegister(physicalAddress, width, value)) return true;
    if (sif_.readIopRegister(physicalAddress, width, value)) return true;
    if (timers_.readRegister(physicalAddress, width, value)) return true;
    if (interruptController_.readRegister(physicalAddress, width, value)) return true;
    switch (width) {
    case 1U: {
        std::uint8_t result = 0U;
        if (memory_.read8(address, result)) { value = result; return true; }
        break;
    }
    case 2U: {
        std::uint16_t result = 0U;
        if (memory_.read16(address, result)) { value = result; return true; }
        break;
    }
    case 4U: {
        std::uint32_t result = 0U;
        if (memory_.read32(address, result)) { value = result; return true; }
        break;
    }
    case 8U:
        if (memory_.read64(address, value)) return true;
        break;
    default:
        return false;
    }
    return readHardwarePage3(normalizeAddress(address), width, value);
}

bool IopMemoryBus::write(
    std::uint32_t address, std::uint8_t width,
    std::uint64_t value) noexcept {
    const std::uint32_t physicalAddress = normalizeAddress(address);
    if (sifDma_.writeRegister(physicalAddress, width, value)) return true;
    if (sif_.writeIopRegister(physicalAddress, width, value)) return true;
    if (timers_.writeRegister(physicalAddress, width, value)) return true;
    if (interruptController_.writeRegister(physicalAddress, width, value)) return true;
    switch (width) {
    case 1U:
        if (memory_.write8(address, static_cast<std::uint8_t>(value))) return true;
        break;
    case 2U:
        if (memory_.write16(address, static_cast<std::uint16_t>(value))) return true;
        break;
    case 4U:
        if (memory_.write32(address, static_cast<std::uint32_t>(value))) return true;
        break;
    case 8U:
        if (memory_.write64(address, value)) return true;
        break;
    default:
        return false;
    }
    return writeHardwarePage3(normalizeAddress(address), width, value);
}

bool IopMemoryBus::read8(std::uint32_t address, std::uint8_t& value) const noexcept {
    std::uint64_t result = 0U;
    if (!read(address, 1U, result)) return false;
    value = static_cast<std::uint8_t>(result);
    return true;
}
bool IopMemoryBus::read16(std::uint32_t address, std::uint16_t& value) const noexcept {
    std::uint64_t result = 0U;
    if (!read(address, 2U, result)) return false;
    value = static_cast<std::uint16_t>(result);
    return true;
}
bool IopMemoryBus::read32(std::uint32_t address, std::uint32_t& value) const noexcept {
    std::uint64_t result = 0U;
    if (!read(address, 4U, result)) return false;
    value = static_cast<std::uint32_t>(result);
    return true;
}
bool IopMemoryBus::read64(std::uint32_t address, std::uint64_t& value) const noexcept {
    return read(address, 8U, value);
}
bool IopMemoryBus::read128(std::uint32_t address, std::uint64_t& low,
                           std::uint64_t& high) const noexcept {
    return memory_.read128(address, low, high);
}
bool IopMemoryBus::write8(std::uint32_t address, std::uint8_t value) noexcept {
    return write(address, 1U, value);
}
bool IopMemoryBus::write16(std::uint32_t address, std::uint16_t value) noexcept {
    return write(address, 2U, value);
}
bool IopMemoryBus::write32(std::uint32_t address, std::uint32_t value) noexcept {
    return write(address, 4U, value);
}
bool IopMemoryBus::write64(std::uint32_t address, std::uint64_t value) noexcept {
    return write(address, 8U, value);
}
bool IopMemoryBus::write128(std::uint32_t address, std::uint64_t low,
                            std::uint64_t high) noexcept {
    return memory_.write128(address, low, high);
}

} // namespace droidsx2::core::ps2
