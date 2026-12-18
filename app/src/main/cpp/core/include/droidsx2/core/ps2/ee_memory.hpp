#pragma once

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
    static constexpr std::uint32_t kMainRamBase = 0x00000000U;
    static constexpr std::size_t kMainRamSize = 32U * 1024U * 1024U;
    static constexpr std::size_t kCodePageSize = 4096U;

    static constexpr std::uint32_t kScratchpadBase = 0x70000000U;
    static constexpr std::size_t kScratchpadSize = 16U * 1024U;

    static constexpr std::uint32_t kBiosBase = 0x1FC00000U;
    static constexpr std::uint32_t kBiosCachedBase = 0x9FC00000U;
    static constexpr std::uint32_t kBiosUncachedBase = 0xBFC00000U;
    static constexpr std::size_t kBiosSize = 4U * 1024U * 1024U;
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
