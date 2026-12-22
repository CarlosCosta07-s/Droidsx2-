#pragma once

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * Initial EE interrupt-controller register bank.
 *
 * INTC_STAT is write-one-to-clear. INTC_MASK toggles selected bits on write.
 * The 15 documented hardware sources are latched independently of CPU
 * interrupt-enable state; the CPU line is asserted only for STAT & MASK.
 */
class EeIntc final {
public:
    static constexpr std::uint32_t kRegisterStatus =
        hardware_data::ee::kDmacGlobalRegisters[8].address;
    static constexpr std::uint32_t kRegisterMask =
        hardware_data::ee::kDmacGlobalRegisters[9].address;
    static constexpr std::uint32_t kSourceCount = 15U;
    static constexpr std::uint32_t kSourceMask = (1U << kSourceCount) - 1U;

    void reset() noexcept;

    bool readRegister(std::uint32_t physicalAddress,
                      std::uint8_t width,
                      std::uint64_t& value) const noexcept;
    bool writeRegister(std::uint32_t physicalAddress,
                       std::uint8_t width,
                       std::uint64_t value) noexcept;

    static bool hasPendingCpuInterruptCause(
        std::uint32_t status,
        std::uint32_t mask) noexcept {
        return (status & mask) != 0U;
    }

    void raise(std::uint8_t source) noexcept;
    bool interruptPending() const noexcept {
        return (status_ & mask_ & kSourceMask) != 0U;
    }
    std::uint32_t pendingSources() const noexcept {
        return status_ & mask_ & kSourceMask;
    }
    std::uint32_t status() const noexcept { return status_; }
    std::uint32_t mask() const noexcept { return mask_; }

private:
    static bool decodeAccess(std::uint32_t physicalAddress,
                             std::uint8_t width,
                             std::uint32_t& alignedAddress,
                             std::uint8_t& lane) noexcept;
    bool registerValue(std::uint32_t address,
                       std::uint32_t& value) const noexcept;
    bool writeFullRegister(std::uint32_t address,
                           std::uint32_t value) noexcept;

    std::uint32_t status_ = 0U;
    std::uint32_t mask_ = 0U;
};

} // namespace droidsx2::core::ps2
