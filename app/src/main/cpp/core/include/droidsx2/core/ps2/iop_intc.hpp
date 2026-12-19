#pragma once

#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * IOP interrupt controller (I_STAT/I_MASK/I_CTRL).
 *
 * I_STAT is a latched request register acknowledged by writing zero bits.
 * I_MASK is a normal read/write enable mask. Reading I_CTRL returns the
 * current global-enable bit and clears it; writing bit zero changes it.
 * Peripherals raise source edges explicitly through raise().
 */
class IopInterruptController final {
public:
    static constexpr std::uint32_t kStatusAddress = 0x1F801070U;
    static constexpr std::uint32_t kMaskAddress = 0x1F801074U;
    static constexpr std::uint32_t kControlAddress = 0x1F801078U;
    static constexpr std::uint32_t kSourceCount = 26U;
    static constexpr std::uint32_t kSourceMask = (1U << kSourceCount) - 1U;

    void reset() noexcept;

    bool readRegister(std::uint32_t physicalAddress, std::uint8_t width,
                      std::uint64_t& value) const noexcept;
    bool writeRegister(std::uint32_t physicalAddress, std::uint8_t width,
                       std::uint64_t value) noexcept;

    void raise(std::uint8_t source) noexcept;
    bool interruptPending() const noexcept;

    std::uint32_t status() const noexcept { return status_; }
    std::uint32_t mask() const noexcept { return mask_; }
    bool globalEnabled() const noexcept { return globalEnabled_; }

private:
    std::uint32_t status_ = 0U;
    std::uint32_t mask_ = 0U;
    // Reading I_CTRL is architecturally state-changing.
    mutable bool globalEnabled_ = false;
};

} // namespace droidsx2::core::ps2
