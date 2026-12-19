#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/hardware_data.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kRamCachedBase = hardware_data::memory::kKseg0Base;
constexpr std::uint32_t kRamUncachedBase = hardware_data::memory::kKseg1Base;
constexpr std::uint64_t kAddressSpaceLimit = 0x1'0000'0000ULL;

void setError(std::string* error, const char* message) {
    if (error != nullptr) {
        *error = message;
    }
}

template <typename T>
T readLittleEndian(const std::uint8_t* source) noexcept {
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    // On Android ARM64 this becomes a single native load while memcpy keeps
    // unaligned host-side memory tests well-defined.
    T value{};
    std::memcpy(&value, source, sizeof(value));
    return value;
#else
    T value = 0;
    for (std::size_t index = 0U; index < sizeof(T); ++index) {
        value |= static_cast<T>(source[index]) << (index * 8U);
    }
    return value;
#endif
}

template <typename T>
void writeLittleEndian(std::uint8_t* destination, T value) noexcept {
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    // Matching native store for the little-endian Android ARM64 target.
    std::memcpy(destination, &value, sizeof(value));
#else
    for (std::size_t index = 0U; index < sizeof(T); ++index) {
        destination[index] = static_cast<std::uint8_t>(
            (value >> (index * 8U)) & static_cast<T>(0xFFU));
    }
#endif
}
} // namespace

EeMemory::EeMemory() : mainRam_(kMainRamSize, 0U) {}

bool EeMemory::loadBiosFile(const std::string& path, std::string* error) {
    if (path.empty()) {
        setError(error, "Caminho da BIOS vazio.");
        return false;
    }

    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input.is_open()) {
        setError(error, "Não foi possível abrir o arquivo da BIOS.");
        return false;
    }

    const std::ifstream::pos_type end = input.tellg();
    if (end < 0) {
        setError(error, "Não foi possível determinar o tamanho da BIOS.");
        return false;
    }

    const auto fileSize = static_cast<std::uint64_t>(end);
    if (fileSize < kBiosSize || fileSize > kMaximumBiosFileSize) {
        setError(error, "Tamanho de BIOS não suportado: esperado entre 4 MiB e 8 MiB.");
        return false;
    }

    std::vector<std::uint8_t> bytes(kBiosSize);
    input.seekg(0, std::ios::beg);
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (input.gcount() != static_cast<std::streamsize>(bytes.size())) {
        setError(error, "Leitura incompleta da ROM principal da BIOS.");
        return false;
    }

    biosRom_.swap(bytes);
    ++biosCodeVersion_;
    if (error != nullptr) {
        error->clear();
    }
    return true;
}

bool EeMemory::loadBiosBytes(const std::uint8_t* bytes, std::size_t size, std::string* error) {
    if (bytes == nullptr) {
        setError(error, "Buffer da BIOS nulo.");
        return false;
    }
    if (size < kBiosSize || size > kMaximumBiosFileSize) {
        setError(error, "Tamanho de BIOS não suportado: esperado entre 4 MiB e 8 MiB.");
        return false;
    }

    std::vector<std::uint8_t> candidate(bytes, bytes + kBiosSize);
    biosRom_.swap(candidate);
    ++biosCodeVersion_;
    if (error != nullptr) {
        error->clear();
    }
    return true;
}

void EeMemory::reset() {
    std::fill(mainRam_.begin(), mainRam_.end(), 0U);
    scratchpad_.fill(0U);
    for (auto& version : mainRamPageVersions_) ++version;
    for (auto& version : scratchpadPageVersions_) ++version;
}

void EeMemory::unloadBios() noexcept {
    std::vector<std::uint8_t>().swap(biosRom_);
    ++biosCodeVersion_;
}

bool EeMemory::hasBios() const noexcept {
    return biosRom_.size() == kBiosSize;
}

bool EeMemory::getCodePageVersion(std::uint32_t address,
                                  std::uint64_t& version) const noexcept {
    Mapping mapping{};
    if (!resolve(address, 1U, mapping)) return false;
    switch (mapping.region) {
    case Region::MainRam:
        version = mainRamPageVersions_[mapping.offset / kCodePageSize];
        return true;
    case Region::Scratchpad:
        version = scratchpadPageVersions_[mapping.offset / kCodePageSize];
        return true;
    case Region::Bios:
        version = biosCodeVersion_;
        return !biosRom_.empty();
    }
    return false;
}

void EeMemory::markModified(const Mapping& mapping, std::size_t width) noexcept {
    if (width == 0U) return;
    const std::size_t firstPage = mapping.offset / kCodePageSize;
    const std::size_t lastPage = (mapping.offset + width - 1U) / kCodePageSize;
    switch (mapping.region) {
    case Region::MainRam:
        for (std::size_t page = firstPage; page <= lastPage; ++page) ++mainRamPageVersions_[page];
        break;
    case Region::Scratchpad:
        for (std::size_t page = firstPage; page <= lastPage; ++page) ++scratchpadPageVersions_[page];
        break;
    case Region::Bios:
        break;
    }
}

bool EeMemory::resolve(std::uint32_t address, std::size_t width, Mapping& mapping) const noexcept {
    if (width == 0U || width > 8U) {
        return false;
    }

    const std::uint64_t end = static_cast<std::uint64_t>(address) + width;
    if (end > kAddressSpaceLimit) {
        return false;
    }

    const auto mapRange = [address, width, &mapping](std::uint32_t base,
                                                     std::size_t size,
                                                     Region region) noexcept {
        const std::uint64_t start = base;
        const std::uint64_t finish = start + size;
        const std::uint64_t accessStart = address;
        const std::uint64_t accessEnd = accessStart + width;
        if (accessStart < start || accessEnd > finish) {
            return false;
        }
        mapping = {region, static_cast<std::size_t>(accessStart - start)};
        return true;
    };

    // Physical RAM window plus the direct cached/uncached kernel aliases.
    if (mapRange(kMainRamBase, kMainRamSize, Region::MainRam) ||
        mapRange(kRamCachedBase, kMainRamSize, Region::MainRam) ||
        mapRange(kRamUncachedBase, kMainRamSize, Region::MainRam)) {
        return true;
    }

    // The EE scratchpad is a separate on-chip region, not part of main RAM.
    if (mapRange(kScratchpadBase, kScratchpadSize, Region::Scratchpad)) {
        return true;
    }

    // BIOS ROM is visible through physical, cached and uncached addresses.
    return mapRange(kBiosBase, kBiosSize, Region::Bios) ||
           mapRange(kBiosCachedBase, kBiosSize, Region::Bios) ||
           mapRange(kBiosUncachedBase, kBiosSize, Region::Bios);
}

const std::uint8_t* EeMemory::regionData(Region region) const noexcept {
    switch (region) {
        case Region::MainRam: return mainRam_.data();
        case Region::Scratchpad: return scratchpad_.data();
        case Region::Bios: return biosRom_.empty() ? nullptr : biosRom_.data();
    }
    return nullptr;
}

std::uint8_t* EeMemory::writableRegionData(Region region) noexcept {
    switch (region) {
        case Region::MainRam: return mainRam_.data();
        case Region::Scratchpad: return scratchpad_.data();
        case Region::Bios: return nullptr; // ROM is deliberately read-only.
    }
    return nullptr;
}

std::size_t EeMemory::regionSize(Region region) const noexcept {
    switch (region) {
        case Region::MainRam: return mainRam_.size();
        case Region::Scratchpad: return scratchpad_.size();
        case Region::Bios: return biosRom_.size();
    }
    return 0U;
}

bool EeMemory::read8(std::uint32_t address, std::uint8_t& value) const noexcept {
    Mapping mapping{};
    if (!resolve(address, 1U, mapping)) return false;
    const auto* data = regionData(mapping.region);
    if (data == nullptr || mapping.offset >= regionSize(mapping.region)) return false;
    value = data[mapping.offset];
    return true;
}

bool EeMemory::read16(std::uint32_t address, std::uint16_t& value) const noexcept {
    Mapping mapping{};
    if (!resolve(address, 2U, mapping)) return false;
    const auto* data = regionData(mapping.region);
    if (data == nullptr) return false;
    value = readLittleEndian<std::uint16_t>(data + mapping.offset);
    return true;
}

bool EeMemory::read32(std::uint32_t address, std::uint32_t& value) const noexcept {
    Mapping mapping{};
    if (!resolve(address, 4U, mapping)) return false;
    const auto* data = regionData(mapping.region);
    if (data == nullptr) return false;
    value = readLittleEndian<std::uint32_t>(data + mapping.offset);
    return true;
}

bool EeMemory::read64(std::uint32_t address, std::uint64_t& value) const noexcept {
    Mapping mapping{};
    if (!resolve(address, 8U, mapping)) return false;
    const auto* data = regionData(mapping.region);
    if (data == nullptr) return false;
    value = readLittleEndian<std::uint64_t>(data + mapping.offset);
    return true;
}

bool EeMemory::write8(std::uint32_t address, std::uint8_t value) noexcept {
    Mapping mapping{};
    if (!resolve(address, 1U, mapping)) return false;
    auto* data = writableRegionData(mapping.region);
    if (data == nullptr || mapping.offset >= regionSize(mapping.region)) return false;
    data[mapping.offset] = value;
    markModified(mapping, 1U);
    return true;
}

bool EeMemory::write16(std::uint32_t address, std::uint16_t value) noexcept {
    Mapping mapping{};
    if (!resolve(address, 2U, mapping)) return false;
    auto* data = writableRegionData(mapping.region);
    if (data == nullptr) return false;
    writeLittleEndian(data + mapping.offset, value);
    markModified(mapping, 2U);
    return true;
}

bool EeMemory::write32(std::uint32_t address, std::uint32_t value) noexcept {
    Mapping mapping{};
    if (!resolve(address, 4U, mapping)) return false;
    auto* data = writableRegionData(mapping.region);
    if (data == nullptr) return false;
    writeLittleEndian(data + mapping.offset, value);
    markModified(mapping, 4U);
    return true;
}

bool EeMemory::write64(std::uint32_t address, std::uint64_t value) noexcept {
    Mapping mapping{};
    if (!resolve(address, 8U, mapping)) return false;
    auto* data = writableRegionData(mapping.region);
    if (data == nullptr) return false;
    writeLittleEndian(data + mapping.offset, value);
    markModified(mapping, 8U);
    return true;
}

} // namespace droidsx2::core::ps2
