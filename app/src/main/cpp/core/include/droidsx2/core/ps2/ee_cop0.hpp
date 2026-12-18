#pragma once

#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * Minimal R5900 COP0 register bank with the architectural TLB management
 * operations. Exception entry/return and Count/Compare timing are separate
 * stages and are intentionally not implied by this class.
 */
class EeCop0 final {
public:
    static constexpr std::uint32_t kRegisterCount = 32;
    static constexpr std::uint32_t kTlbIndexMask = 0x3FU;
    static constexpr std::uint32_t kIndexProbeFailure = 0x80000000U;
    static constexpr std::uint32_t kPageMaskRegisterMask = 0x01FFE000U;

    enum Register : std::uint8_t {
        Index = 0,
        Random = 1,
        EntryLo0 = 2,
        EntryLo1 = 3,
        Context = 4,
        PageMask = 5,
        Wired = 6,
        BadVAddr = 8,
        Count = 9,
        EntryHi = 10,
        Compare = 11,
        Status = 12,
        Cause = 13,
        Epc = 14,
        Prid = 15,
        Config = 16
    };

    EeCop0() = default;

    void reset() noexcept;
    std::uint32_t readRegister(std::uint8_t index) const noexcept;
    bool writeRegister(std::uint8_t index, std::uint32_t value) noexcept;

    bool tlbRead() noexcept;
    bool tlbWriteIndexed() noexcept;
    bool tlbWriteRandom() noexcept;
    void tlbProbe() noexcept;
    void advanceRandom() noexcept;

    EeTlbResult translate(std::uint32_t virtualAddress, EeTlbAccess access) const noexcept;
    const EeTlb& tlb() const noexcept { return tlb_; }

private:
    std::array<std::uint32_t, kRegisterCount> registers_{};
    EeTlb tlb_{};
};

} // namespace droidsx2::core::ps2
