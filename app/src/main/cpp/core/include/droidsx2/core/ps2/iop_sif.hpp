#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * Shared EE/IOP Subsystem Interface mailboxes and flag semaphores.
 *
 * Mailboxes, flag semaphores, the conservative SIF_CTRL register view,
 * and bounded SIF0/SIF1 word FIFOs are modeled here. Unknown SIF_CTRL bits
 * are retained as register state but do not trigger unverified side effects.
 * DMA scheduling lives in the EE/IOP DMAC controllers.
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

    // SIF_CTRL facts exposed by the PS2SDK register definitions. Bit 8 has
    // processor-dependent readback; bits 28-31 read as ones on both views.
    static constexpr std::uint32_t kControlGpuInterruptMask = 1U << 0U;
    static constexpr std::uint32_t kControlMsClockMask = 1U << 8U;
    static constexpr std::uint32_t kControlMsInterruptMask = 1U << 18U;
    static constexpr std::uint32_t kControlPs1ModeResetMask = 1U << 19U;
    static constexpr std::uint32_t kControlReadbackOnesMask = 0xF0000000U;
    static constexpr std::uint32_t kControlStoredMask = 0x0FFFFEFFU;

    static constexpr std::uint32_t kFlagSifInitialized = 1U << 16U;
    static constexpr std::uint32_t kFlagCommandInitialized = 1U << 17U;
    static constexpr std::uint32_t kFlagBootComplete = 1U << 18U;

    void reset() noexcept;

    static constexpr std::size_t kFifoWordCapacity = 128U;

    // SIF0 carries IOP -> EE words; SIF1 carries EE -> IOP words.
    // Calls may transfer fewer words than requested when the bounded FIFO
    // is full or empty. The returned count is the number actually transferred.
    std::size_t pushSif0FromIop(const std::uint32_t* words,
                                std::size_t count) noexcept;
    std::size_t popSif0ForEe(std::uint32_t* words,
                             std::size_t count) noexcept;
    std::size_t pushSif1FromEe(const std::uint32_t* words,
                               std::size_t count) noexcept;
    std::size_t popSif1ForIop(std::uint32_t* words,
                              std::size_t count) noexcept;

    std::size_t sif0WordsAvailable() const noexcept;
    std::size_t sif0WordsFree() const noexcept;
    std::size_t sif0PaddingWordsNeeded() const noexcept;
    bool appendSif0PaddingFromLastQuadword(std::size_t missingWords) noexcept;
    std::size_t sif1WordsAvailable() const noexcept;
    std::size_t sif1WordsFree() const noexcept;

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
    std::uint32_t controlState() const noexcept { return control_; }

private:
    enum class Register : std::uint8_t { Mscom, Smcom, Msflag, Smflag, Control };

    static bool decode(std::uint32_t address, std::uint32_t base,
                       std::uint8_t width, Register& reg) noexcept;
    std::uint32_t read(Register reg) const noexcept;

    class WordFifo final {
    public:
        std::size_t write(const std::uint32_t* words,
                          std::size_t count) noexcept;
        std::size_t read(std::uint32_t* words,
                         std::size_t count) noexcept;
        std::size_t available() const noexcept { return size_; }
        std::size_t free() const noexcept {
            return kFifoWordCapacity - size_;
        }
        void reset() noexcept;

    private:
        std::array<std::uint32_t, kFifoWordCapacity> words_{};
        std::size_t readPosition_ = 0U;
        std::size_t writePosition_ = 0U;
        std::size_t size_ = 0U;
    };

    WordFifo sif0Fifo_{};
    std::array<std::uint32_t, 4U> sif0LastCompleteQuadword_{};
    std::array<std::uint32_t, 4U> sif0PendingQuadword_{};
    std::size_t sif0PendingWordCount_ = 0U;
    bool sif0HasCompleteQuadword_ = false;
    WordFifo sif1Fifo_{};

    std::uint32_t mscom_ = 0U;
    std::uint32_t smcom_ = 0U;
    std::uint32_t msflag_ = 0U;
    std::uint32_t smflag_ = 0U;
    std::uint32_t control_ = 0U;
};

} // namespace droidsx2::core::ps2
