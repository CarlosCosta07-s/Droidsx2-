#pragma once

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace droidsx2::core::ps2 {

/**
 * First-stage Emotion Engine memory map.
 *
 * This deliberately models only RAM, scratchpad and the primary ROM window.
 * TLB translation, MMIO devices, IOP memory and DMA are separate future layers.
 */
class EeMemory final {
public:
    static constexpr std::uint32_t kMainRamBase = hardware_data::memory::kEeRamBase;
    static constexpr std::size_t kMainRamSize = hardware_data::memory::kEeRamBytes;
    static constexpr std::size_t kCodePageSize = 4096U;

    static constexpr std::uint32_t kScratchpadBase = hardware_data::memory::kScratchpadVirtualBase;
    static constexpr std::size_t kScratchpadSize = hardware_data::memory::kScratchpadBytes;

    static constexpr std::uint32_t kBiosBase = hardware_data::memory::kBiosRomBase;
    static constexpr std::uint32_t kBiosCachedBase = hardware_data::memory::kBiosCachedVirtualBase;
    static constexpr std::uint32_t kBiosUncachedBase = hardware_data::memory::kBiosUncachedVirtualBase;
    static constexpr std::size_t kBiosSize = hardware_data::memory::kBiosRomBytes;
    static constexpr std::size_t kMaximumBiosFileSize = 8U * 1024U * 1024U;

    EeMemory();

    /** Loads the primary 4 MiB ROM from a user-selected BIOS file. */
    bool loadBiosFile(const std::string& path, std::string* error = nullptr);

    /** Exposed for deterministic unit tests and in-memory import paths. */
    bool loadBiosBytes(const std::uint8_t* bytes, std::size_t size,
                       std::string* error = nullptr);

    void reset();
    void unloadBios() noexcept;
    bool hasBios() const noexcept;

    /** Returns the current write generation for the page containing this address. */
    bool getCodePageVersion(std::uint32_t address, std::uint64_t& version) const noexcept;

    bool read8(std::uint32_t address, std::uint8_t& value) const noexcept;
    bool read16(std::uint32_t address, std::uint16_t& value) const noexcept;
    bool read32(std::uint32_t address, std::uint32_t& value) const noexcept;
    bool read64(std::uint32_t address, std::uint64_t& value) const noexcept;

    bool write8(std::uint32_t address, std::uint8_t value) noexcept;
    bool write16(std::uint32_t address, std::uint16_t value) noexcept;
    bool write32(std::uint32_t address, std::uint32_t value) noexcept;
    bool write64(std::uint32_t address, std::uint64_t value) noexcept;

private:
    enum class Region : std::uint8_t { MainRam, Scratchpad, Bios };

    struct Mapping final {
        Region region;
        std::size_t offset;
    };

    bool resolve(std::uint32_t address, std::size_t width, Mapping& mapping) const noexcept;
    const std::uint8_t* regionData(Region region) const noexcept;
    std::uint8_t* writableRegionData(Region region) noexcept;
    std::size_t regionSize(Region region) const noexcept;
    void markModified(const Mapping& mapping, std::size_t width) noexcept;

    std::vector<std::uint8_t> mainRam_;
    std::array<std::uint8_t, kScratchpadSize> scratchpad_{};
    std::vector<std::uint8_t> biosRom_;
    std::array<std::uint64_t, kMainRamSize / kCodePageSize> mainRamPageVersions_{};
    std::array<std::uint64_t, kScratchpadSize / kCodePageSize> scratchpadPageVersions_{};
    std::uint64_t biosCodeVersion_ = 0U;
};

} // namespace droidsx2::core::ps2
