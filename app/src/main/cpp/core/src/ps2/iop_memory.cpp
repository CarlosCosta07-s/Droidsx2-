#include "droidsx2/core/ps2/iop_memory.hpp"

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
    for (std::uint8_t byte = 0U; byte < width; ++byte) {
        std::uint8_t part = 0U;
        const bool readOk = mapping.region == Region::Ram
            ? (part = ram_[mapping.offset + byte], true)
            : biosMemory_.read8(mapping.physicalAddress + byte, part);
        if (!readOk) return false;
        readback |= static_cast<std::uint64_t>(part) <<
                    (static_cast<std::uint32_t>(byte) * 8U);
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

    for (std::uint8_t byte = 0U; byte < width; ++byte) {
        ram_[mapping.offset + byte] = static_cast<std::uint8_t>(
            (value >> (static_cast<std::uint32_t>(byte) * 8U)) & 0xFFU);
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
    std::uint64_t lowValue = 0U, highValue = 0U;
    for (std::uint32_t byte = 0U; byte < 8U; ++byte) {
        lowValue |= static_cast<std::uint64_t>(ram_[mapping.offset + byte]) <<
                    (byte * 8U);
        highValue |= static_cast<std::uint64_t>(ram_[mapping.offset + byte + 8U]) <<
                     (byte * 8U);
    }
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
    for (std::uint32_t byte = 0U; byte < 8U; ++byte) {
        ram_[mapping.offset + byte] = static_cast<std::uint8_t>(
            (low >> (byte * 8U)) & 0xFFU);
        ram_[mapping.offset + byte + 8U] = static_cast<std::uint8_t>(
            (high >> (byte * 8U)) & 0xFFU);
    }
    return true;
}

} // namespace droidsx2::core::ps2
