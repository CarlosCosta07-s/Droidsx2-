#include "droidsx2/core/ps2/iop_memory.hpp"
#include "droidsx2/core/common/byte_order.hpp"

#include <algorithm>
#include <cstdint>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint64_t kAddressSpaceLimit = 0x1'0000'0000ULL;
}

IopMemory::IopMemory(const EeMemory& biosMemory)
    : biosMemory_(biosMemory), ram_(kRamSize, 0U) {}

void IopMemory::reset() noexcept {
    std::fill(ram_.begin(), ram_.end(), 0U);
}

bool IopMemory::hasBios() const noexcept {
    return biosMemory_.hasBios();
}

std::uint32_t IopMemory::normalizeAddress(std::uint32_t address) noexcept {
    if (address >= kKseg0Base && address < kKsegEnd) {
        return address & kPhysicalAddressMask;
    }
    return address;
}

bool IopMemory::resolve(std::uint32_t address,
                        std::size_t width,
                        Mapping& mapping) const noexcept {
    if (width == 0U || width > 16U) return false;

    const std::uint32_t physicalAddress = normalizeAddress(address);
    const std::uint64_t end =
        static_cast<std::uint64_t>(physicalAddress) + width;
    if (end > kAddressSpaceLimit) return false;

    if (physicalAddress < kRamSize &&
        end <= static_cast<std::uint64_t>(kRamSize)) {
        mapping = {Region::Ram, physicalAddress, physicalAddress};
        return true;
    }

    const std::uint64_t biosStart = kBiosBase;
    const std::uint64_t biosEnd = biosStart + kBiosSize;
    if (physicalAddress >= biosStart && end <= biosEnd &&
        biosMemory_.hasBios()) {
        mapping = {Region::Bios,
                   static_cast<std::size_t>(physicalAddress - kBiosBase),
                   physicalAddress};
        return true;
    }
    return false;
}

bool IopMemory::readValue(std::uint32_t address,
                          std::uint8_t width,
                          std::uint64_t& value) const noexcept {
    Mapping mapping{};
    if (width == 0U || width > 8U ||
        !resolve(address, width, mapping)) return false;

    std::uint64_t readback = 0U;
    if (mapping.region == Region::Ram) {
        const auto* source = ram_.data() + mapping.offset;
        switch (width) {
        case 1U:
            readback = droidsx2::core::common::loadLittleEndian<std::uint8_t>(source);
            break;
        case 2U:
            readback = droidsx2::core::common::loadLittleEndian<std::uint16_t>(source);
            break;
        case 4U:
            readback = droidsx2::core::common::loadLittleEndian<std::uint32_t>(source);
            break;
        case 8U:
            readback = droidsx2::core::common::loadLittleEndian<std::uint64_t>(source);
            break;
        default:
            return false;
        }
    } else {
        // Keep ROM access on the shared EE BIOS path, preserving its checks.
        switch (width) {
        case 1U: {
            std::uint8_t part = 0U;
            if (!biosMemory_.read8(mapping.physicalAddress, part)) return false;
            readback = part;
            break;
        }
        case 2U: {
            std::uint16_t part = 0U;
            if (!biosMemory_.read16(mapping.physicalAddress, part)) return false;
            readback = part;
            break;
        }
        case 4U: {
            std::uint32_t part = 0U;
            if (!biosMemory_.read32(mapping.physicalAddress, part)) return false;
            readback = part;
            break;
        }
        case 8U: {
            std::uint64_t part = 0U;
            if (!biosMemory_.read64(mapping.physicalAddress, part)) return false;
            readback = part;
            break;
        }
        default:
            return false;
        }
    }
    value = readback;
    return true;
}

bool IopMemory::writeValue(std::uint32_t address,
                           std::uint8_t width,
                           std::uint64_t value) noexcept {
    Mapping mapping{};
    if (width == 0U || width > 8U ||
        !resolve(address, width, mapping) ||
        mapping.region != Region::Ram) return false;

    auto* destination = ram_.data() + mapping.offset;
    switch (width) {
    case 1U:
        droidsx2::core::common::storeLittleEndian(
            destination, static_cast<std::uint8_t>(value));
        break;
    case 2U:
        droidsx2::core::common::storeLittleEndian(
            destination, static_cast<std::uint16_t>(value));
        break;
    case 4U:
        droidsx2::core::common::storeLittleEndian(
            destination, static_cast<std::uint32_t>(value));
        break;
    case 8U:
        droidsx2::core::common::storeLittleEndian(destination, value);
        break;
    default:
        return false;
    }
    return true;
}

bool IopMemory::read8(std::uint32_t address, std::uint8_t& value) const noexcept {
    std::uint64_t result = 0U;
    if (!readValue(address, 1U, result)) return false;
    value = static_cast<std::uint8_t>(result);
    return true;
}
bool IopMemory::read16(std::uint32_t address, std::uint16_t& value) const noexcept {
    std::uint64_t result = 0U;
    if (!readValue(address, 2U, result)) return false;
    value = static_cast<std::uint16_t>(result);
    return true;
}
bool IopMemory::read32(std::uint32_t address, std::uint32_t& value) const noexcept {
    std::uint64_t result = 0U;
    if (!readValue(address, 4U, result)) return false;
    value = static_cast<std::uint32_t>(result);
    return true;
}
bool IopMemory::read64(std::uint32_t address, std::uint64_t& value) const noexcept {
    return readValue(address, 8U, value);
}

bool IopMemory::read128(std::uint32_t address, std::uint64_t& low,
                        std::uint64_t& high) const noexcept {
    Mapping mapping{};
    if (!resolve(address, 16U, mapping) || mapping.region != Region::Ram)
        return false;
    const auto* source = ram_.data() + mapping.offset;
    const std::uint64_t lowValue =
        droidsx2::core::common::loadLittleEndian<std::uint64_t>(source);
    const std::uint64_t highValue =
        droidsx2::core::common::loadLittleEndian<std::uint64_t>(source + 8U);
    low = lowValue;
    high = highValue;
    return true;
}

bool IopMemory::write8(std::uint32_t address, std::uint8_t value) noexcept {
    return writeValue(address, 1U, value);
}
bool IopMemory::write16(std::uint32_t address, std::uint16_t value) noexcept {
    return writeValue(address, 2U, value);
}
bool IopMemory::write32(std::uint32_t address, std::uint32_t value) noexcept {
    return writeValue(address, 4U, value);
}
bool IopMemory::write64(std::uint32_t address, std::uint64_t value) noexcept {
    return writeValue(address, 8U, value);
}

bool IopMemory::write128(std::uint32_t address, std::uint64_t low,
                         std::uint64_t high) noexcept {
    Mapping mapping{};
    if (!resolve(address, 16U, mapping) || mapping.region != Region::Ram)
        return false;
    auto* destination = ram_.data() + mapping.offset;
    droidsx2::core::common::storeLittleEndian(destination, low);
    droidsx2::core::common::storeLittleEndian(destination + 8U, high);
    return true;
}

} // namespace droidsx2::core::ps2
