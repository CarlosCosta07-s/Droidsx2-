#pragma once

#include "droidsx2/core/ps2/iop_memory.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * IOP CPU address bus. RAM and ROM0 are delegated to IopMemory.
 * Page 3 exposes the known TOOL readbacks and shared byte backing only.
 * Other IOP MMIO windows remain unmapped until their device semantics exist.
 */
class IopMemoryBus final {
public:
    static constexpr std::uint32_t kHardwarePage3Base =
        hardware_data::iop::kHardwarePage3Base;
    static constexpr std::uint32_t kHardwarePage3End =
        hardware_data::iop::kHardwarePage3End;
    static constexpr std::size_t kHardwarePage3Bytes =
        kHardwarePage3End - kHardwarePage3Base;

    explicit IopMemoryBus(IopMemory& memory) noexcept : memory_(memory) {}

    void reset() noexcept;
    bool read(std::uint32_t address, std::uint8_t width,
              std::uint64_t& value) const noexcept;
    bool write(std::uint32_t address, std::uint8_t width,
               std::uint64_t value) noexcept;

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

    IopMemory& memory() noexcept { return memory_; }
    const IopMemory& memory() const noexcept { return memory_; }

private:
    static std::uint32_t normalizeAddress(std::uint32_t address) noexcept;
    bool readHardwarePage3(std::uint32_t physicalAddress, std::uint8_t width,
                           std::uint64_t& value) const noexcept;
    bool writeHardwarePage3(std::uint32_t physicalAddress, std::uint8_t width,
                            std::uint64_t value) noexcept;

    IopMemory& memory_;
    std::array<std::uint8_t, kHardwarePage3Bytes> hardwarePage3_{};
};

} // namespace droidsx2::core::ps2
