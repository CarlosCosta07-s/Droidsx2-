#pragma once

#include "droidsx2/core/ps2/iop_memory.hpp"
#include "droidsx2/core/ps2/iop_intc.hpp"
#include "droidsx2/core/ps2/iop_timers.hpp"
#include "droidsx2/core/ps2/iop_sif.hpp"
#include "droidsx2/core/ps2/iop_sif_dma.hpp"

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

    // The IOP-side DMA data path advances in 32-bit words. Four words per
    // IOP cycle provide one 128-bit SIF beat while keeping FIFO pressure
    // observable at the CPU/device clock boundary.
    static constexpr std::size_t kSifDmaWordsPerIopCycle = 4U;

    explicit IopMemoryBus(IopMemory& memory) noexcept
        : memory_(memory), timers_(interruptController_),
          sifDma_(memory_, sif_, interruptController_) {}

    void reset() noexcept;
    bool readEeSifRegister(std::uint32_t physicalAddress, std::uint8_t width,
                           std::uint64_t& value) const noexcept {
        return sif_.readEeRegister(physicalAddress, width, value);
    }
    bool writeEeSifRegister(std::uint32_t physicalAddress, std::uint8_t width,
                            std::uint64_t value) noexcept {
        return sif_.writeEeRegister(physicalAddress, width, value);
    }
    IopSif& sif() noexcept { return sif_; }
    const IopSif& sif() const noexcept { return sif_; }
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
    void raiseInterrupt(std::uint8_t source) noexcept { interruptController_.raise(source); }
    bool interruptPending() const noexcept { return interruptController_.interruptPending(); }
    void advanceIopCycles(std::uint64_t cycles) noexcept;
    bool advanceExternalTimerTicks(std::uint8_t timerIndex, std::uint64_t ticks) noexcept {
        return timers_.advanceExternalTicks(timerIndex, ticks);
    }
    const IopTimers& timers() const noexcept { return timers_; }
    IopSifDma& sifDmaUnit() noexcept { return sifDma_; }
    const IopSifDma& sifDmaUnit() const noexcept { return sifDma_; }
    const IopInterruptController& interruptController() const noexcept { return interruptController_; }

private:
    static std::uint32_t normalizeAddress(std::uint32_t address) noexcept;
    bool readHardwarePage3(std::uint32_t physicalAddress, std::uint8_t width,
                           std::uint64_t& value) const noexcept;
    bool writeHardwarePage3(std::uint32_t physicalAddress, std::uint8_t width,
                            std::uint64_t value) noexcept;

    IopMemory& memory_;
    IopInterruptController interruptController_{};
    IopTimers timers_;
    IopSif sif_{};
    IopSifDma sifDma_;
    std::array<std::uint8_t, kHardwarePage3Bytes> hardwarePage3_{};
};

} // namespace droidsx2::core::ps2
