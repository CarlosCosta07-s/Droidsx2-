#pragma once

#include "droidsx2/core/ps2/ee_memory.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace droidsx2::core::ps2 {

/**
 * First-stage IOP memory map: 2 MiB R3000A RAM and shared 4 MiB system BIOS.
 * Hardware windows (SIF, CDVD, SPU2, timers and DMA) are separate devices.
 */
class IopMemory final {
public:
    static constexpr std::uint32_t kRamBase = hardware_data::iop::kIopRamBase;
    static constexpr std::size_t kRamSize = hardware_data::memory::kIopRamBytes;
    static constexpr std::uint32_t kRamPhysicalMask =
        hardware_data::memory::kIopRamPhysicalMask;
    static constexpr std::uint32_t kBiosBase = hardware_data::iop::kIopBiosBase;
    static constexpr std::size_t kBiosSize = hardware_data::iop::kIopBiosBytes;
    static constexpr std::uint32_t kKseg0Base = hardware_data::memory::kKseg0Base;
    static constexpr std::uint32_t kKsegEnd = hardware_data::memory::kKsegEnd;
    static constexpr std::uint32_t kPhysicalAddressMask =
        hardware_data::memory::kPhysicalAddressMask;

    explicit IopMemory(const EeMemory& biosMemory);
    void reset() noexcept;
    bool hasBios() const noexcept;

    bool read8(std::uint32_t address, std::uint8_t& value) const noexcept;
    bool read16(std::uint32_t address, std::uint16_t& value) const noexcept;
    bool read32(std::uint32_t address, std::uint32_t& value) const noexcept;
    bool read64(std::uint32_t address, std::uint64_t& value) const noexcept;
    bool read128(std::uint32_t address, std::uint64_t& low,
                 std::uint64_t& high) const noexcept;

    bool write8(std::uint32_t address, std::uint8_t value) noexcept;
    bool write16(std::uint32_t address, std::uint16_t value) noexcept;
    bool write32(std::uint32_t address, std::uint32_t value) noexcept;
    bool write64(std::uint32_t address, std::uint64_t value) noexcept;
    bool write128(std::uint32_t address, std::uint64_t low,
                  std::uint64_t high) noexcept;

private:
    enum class Region : std::uint8_t { Ram, Bios };
    struct Mapping final {
        Region region = Region::Ram;
        std::size_t offset = 0U;
        std::uint32_t physicalAddress = 0U;
    };

    static std::uint32_t normalizeAddress(std::uint32_t address) noexcept;
    bool resolve(std::uint32_t address, std::size_t width,
                 Mapping& mapping) const noexcept;
    bool readValue(std::uint32_t address, std::uint8_t width,
                   std::uint64_t& value) const noexcept;
    bool writeValue(std::uint32_t address, std::uint8_t width,
                    std::uint64_t value) noexcept;

    const EeMemory& biosMemory_;
    std::vector<std::uint8_t> ram_;
};

} // namespace droidsx2::core::ps2
