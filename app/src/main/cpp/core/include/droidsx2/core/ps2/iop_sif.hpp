#pragma once

#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * Shared EE/IOP Subsystem Interface mailboxes and flag semaphores.
 *
 * Only the documented four 32-bit registers are implemented here. SIF_CTRL
 * and the additional SBUS words remain unmapped until their behavior is
 * verified; SIF DMA is a separate subsystem.
 */
class IopSif final {
public:
    static constexpr std::uint32_t kEeRegisterBase = 0x1000F200U;
    static constexpr std::uint32_t kIopRegisterBase = 0x1D000000U;
    static constexpr std::uint32_t kRegisterWindowEndOffset = 0x50U;

    static constexpr std::uint32_t kMscomOffset = 0x00U;
    static constexpr std::uint32_t kSmcomOffset = 0x10U;
    static constexpr std::uint32_t kMsflagOffset = 0x20U;
    static constexpr std::uint32_t kSmflagOffset = 0x30U;
    static constexpr std::uint32_t kControlOffset = 0x40U;

    static constexpr std::uint32_t kFlagSifInitialized = 1U << 16U;
    static constexpr std::uint32_t kFlagCommandInitialized = 1U << 17U;
    static constexpr std::uint32_t kFlagBootComplete = 1U << 18U;

    void reset() noexcept;

    bool readEeRegister(std::uint32_t physicalAddress, std::uint8_t width,
                        std::uint64_t& value) const noexcept;
    bool writeEeRegister(std::uint32_t physicalAddress, std::uint8_t width,
                         std::uint64_t value) noexcept;
    bool readIopRegister(std::uint32_t physicalAddress, std::uint8_t width,
                         std::uint64_t& value) const noexcept;
    bool writeIopRegister(std::uint32_t physicalAddress, std::uint8_t width,
                          std::uint64_t value) noexcept;

    std::uint32_t mscom() const noexcept { return mscom_; }
    std::uint32_t smcom() const noexcept { return smcom_; }
    std::uint32_t msflag() const noexcept { return msflag_; }
    std::uint32_t smflag() const noexcept { return smflag_; }

private:
    enum class Register : std::uint8_t { Mscom, Smcom, Msflag, Smflag };

    static bool decode(std::uint32_t address, std::uint32_t base,
                       std::uint8_t width, Register& reg) noexcept;
    std::uint32_t read(Register reg) const noexcept;

    std::uint32_t mscom_ = 0U;
    std::uint32_t smcom_ = 0U;
    std::uint32_t msflag_ = 0U;
    std::uint32_t smflag_ = 0U;
};

} // namespace droidsx2::core::ps2
