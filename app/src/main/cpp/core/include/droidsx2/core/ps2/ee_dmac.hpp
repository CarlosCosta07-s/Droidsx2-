#pragma once

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * First-stage EE DMAC controller.
 *
 * Channel 2 (GIF) supports normal and chained EE-to-GS transfers. Channel 1
 * (VIF1) supports GS-to-EE readback, channel 5 (SIF0) supports normal and
 * initial destination-chain IOP-to-EE transfers, and channel 6 (SIF1) supports
 * normal and source-chain EE-to-IOP FIFO transfers. Channel 7/SIF2 supports
 * the first normal-mode bidirectional DMA path. Channels 8/9 support normal
 * transfers between main RAM and the 16 KiB scratchpad; their chain and
 * interleave modes remain outside this first slice. PS1/PGIF and special-mode
 * handshakes also remain outside.
 */
class EeDmac final {
public:
    using ReadQwordCallback = bool (*)(void* context,
                                       std::uint32_t physicalAddress,
                                       std::uint64_t& low,
                                       std::uint64_t& high) noexcept;
    using WriteGifQwordCallback = bool (*)(void* context,
                                           std::uint64_t low,
                                           std::uint64_t high) noexcept;
    using WriteSif1QwordCallback = bool (*)(void* context,
                                            std::uint64_t low,
                                            std::uint64_t high) noexcept;
    using ReadSif2QwordCallback = bool (*)(void* context,
                                           std::uint64_t& low,
                                           std::uint64_t& high) noexcept;
    using WriteSif2QwordCallback = bool (*)(void* context,
                                            std::uint64_t low,
                                            std::uint64_t high) noexcept;
    using GetSif1FreeQwordsCallback = std::size_t (*)(void* context) noexcept;
    using IsSif0QwordAvailableCallback = bool (*)(void* context) noexcept;
    using ReadSif0QwordCallback = bool (*)(void* context,
                                           std::uint64_t& low,
                                           std::uint64_t& high) noexcept;
    using IsVif1QwordAvailableCallback = bool (*)(void* context) noexcept;
    using ReadVif1QwordCallback = bool (*)(void* context,
                                           std::uint64_t& low,
                                           std::uint64_t& high) noexcept;
    using WriteDmaQwordCallback = bool (*)(void* context,
                                          std::uint32_t physicalAddress,
                                          std::uint64_t low,
                                          std::uint64_t high) noexcept;

    static constexpr std::uint32_t kVif1Chcr = hardware_data::ee::kEeDmaChannels[1].chcr;
    static constexpr std::uint32_t kVif1Madr = hardware_data::ee::kEeDmaChannels[1].madr;
    static constexpr std::uint32_t kVif1Qwc = hardware_data::ee::kEeDmaChannels[1].qwc;
    static constexpr std::uint32_t kVif1Tadr = hardware_data::ee::kEeDmaChannels[1].tadr;
    static constexpr std::uint32_t kVif1Asr0 = hardware_data::ee::kEeDmaChannels[1].asr0;
    static constexpr std::uint32_t kVif1Asr1 = hardware_data::ee::kEeDmaChannels[1].asr1;

    static constexpr std::uint32_t kGifChcr =
        hardware_data::ee::kEeDmaChannels[2].chcr;
    static constexpr std::uint32_t kGifMadr =
        hardware_data::ee::kEeDmaChannels[2].madr;
    static constexpr std::uint32_t kGifQwc =
        hardware_data::ee::kEeDmaChannels[2].qwc;
    static constexpr std::uint32_t kGifTadr =
        hardware_data::ee::kEeDmaChannels[2].tadr;
    static constexpr std::uint32_t kGifAsr0 =
        hardware_data::ee::kEeDmaChannels[2].asr0;
    static constexpr std::uint32_t kGifAsr1 =
        hardware_data::ee::kEeDmaChannels[2].asr1;

    static constexpr std::uint32_t kSif0Chcr =
        hardware_data::ee::kEeDmaChannels[5].chcr;
    static constexpr std::uint32_t kSif0Madr =
        hardware_data::ee::kEeDmaChannels[5].madr;
    static constexpr std::uint32_t kSif0Qwc =
        hardware_data::ee::kEeDmaChannels[5].qwc;

    static constexpr std::uint32_t kSif1Chcr =
        hardware_data::ee::kEeDmaChannels[6].chcr;
    static constexpr std::uint32_t kSif1Madr =
        hardware_data::ee::kEeDmaChannels[6].madr;
    static constexpr std::uint32_t kSif1Qwc =
        hardware_data::ee::kEeDmaChannels[6].qwc;
    static constexpr std::uint32_t kSif1Tadr =
        hardware_data::ee::kEeDmaChannels[6].tadr;

    static constexpr std::uint32_t kSif2Chcr =
        hardware_data::ee::kEeDmaChannels[7].chcr;
    static constexpr std::uint32_t kSif2Madr =
        hardware_data::ee::kEeDmaChannels[7].madr;
    static constexpr std::uint32_t kSif2Qwc =
        hardware_data::ee::kEeDmaChannels[7].qwc;

    static constexpr std::uint32_t kSprFromChcr =
        hardware_data::ee::kEeDmaChannels[8].chcr;
    static constexpr std::uint32_t kSprFromMadr =
        hardware_data::ee::kEeDmaChannels[8].madr;
    static constexpr std::uint32_t kSprFromQwc =
        hardware_data::ee::kEeDmaChannels[8].qwc;
    static constexpr std::uint32_t kSprFromSadr =
        hardware_data::ee::kEeDmaChannels[8].sadr;

    static constexpr std::uint32_t kSprToChcr =
        hardware_data::ee::kEeDmaChannels[9].chcr;
    static constexpr std::uint32_t kSprToMadr =
        hardware_data::ee::kEeDmaChannels[9].madr;
    static constexpr std::uint32_t kSprToQwc =
        hardware_data::ee::kEeDmaChannels[9].qwc;
    static constexpr std::uint32_t kSprToSadr =
        hardware_data::ee::kEeDmaChannels[9].sadr;

    static constexpr std::uint32_t kControl =
        hardware_data::ee::kDmacGlobalRegisters[0].address;
    static constexpr std::uint32_t kStatus =
        hardware_data::ee::kDmacGlobalRegisters[1].address;
    static constexpr std::uint32_t kPriorityControl =
        hardware_data::ee::kDmacGlobalRegisters[2].address;
    static constexpr std::uint32_t kSkipQuadword =
        hardware_data::ee::kDmacGlobalRegisters[3].address;
    static constexpr std::uint32_t kRingBufferSize =
        hardware_data::ee::kDmacGlobalRegisters[4].address;
    static constexpr std::uint32_t kRingBufferOffset =
        hardware_data::ee::kDmacGlobalRegisters[5].address;
    static constexpr std::uint32_t kStallAddress =
        hardware_data::ee::kDmacGlobalRegisters[6].address;
    static constexpr std::uint32_t kFakeStatus =
        hardware_data::ee::kDmacGlobalRegisters[7].address;
    static constexpr std::uint32_t kEnableRead =
        hardware_data::ee::kDmacGlobalRegisters[10].address;
    static constexpr std::uint32_t kEnableWrite =
        hardware_data::ee::kDmacGlobalRegisters[11].address;

    static constexpr std::uint32_t kChcrDirectionMask =
        hardware_data::ee::kDmaChcrFields[0].mask;
    static constexpr std::uint32_t kChcrModeMask =
        hardware_data::ee::kDmaChcrFields[1].mask;
    static constexpr std::uint32_t kChcrStartMask =
        hardware_data::ee::kDmaChcrFields[5].mask;
    static constexpr std::uint32_t kChcrTagInterruptMask =
        hardware_data::ee::kDmaChcrFields[4].mask;
    static constexpr std::uint32_t kDmaEnableMask =
        hardware_data::ee::kDmacCtrlFields[0].mask;
    static constexpr std::uint32_t kMasterDisableMask = hardware_data::ee::kDmacMasterDisableMask;
    static constexpr std::uint32_t kGifChannelInterruptMask = 1U << hardware_data::ee::kEeDmaChannels[2].number;
    static constexpr std::uint32_t kBusErrorInterruptMask =
        hardware_data::ee::kDmacStatusFields[3].mask;

    EeDmac() noexcept = default;

    void reset() noexcept;

    bool readRegister(std::uint32_t physicalAddress,
                      std::uint8_t width,
                      std::uint64_t& value) const noexcept;
    bool writeRegister(std::uint32_t physicalAddress,
                       std::uint8_t width,
                       std::uint64_t value) noexcept;

    void service(void* context,
                 ReadQwordCallback readQword,
                 WriteGifQwordCallback writeGifQword,
                 std::size_t qwordBudget = 64U) noexcept;
    void serviceSif0(void* context,
                     IsSif0QwordAvailableCallback isSif0QwordAvailable,
                     ReadSif0QwordCallback readSif0Qword,
                     WriteDmaQwordCallback writeDmaQword,
                     std::size_t qwordBudget = 64U) noexcept;
    void serviceSif1(void* context,
                     ReadQwordCallback readQword,
                     WriteSif1QwordCallback writeSif1Qword,
                     GetSif1FreeQwordsCallback getSif1FreeQwords,
                     std::size_t qwordBudget = 64U) noexcept;
    void serviceSif2(void* context,
                     ReadQwordCallback readQword,
                     WriteDmaQwordCallback writeDmaQword,
                     ReadSif2QwordCallback readSif2Qword,
                     WriteSif2QwordCallback writeSif2Qword,
                     std::size_t qwordBudget = 64U) noexcept;
    void serviceVif1Readback(void* context,
                             IsVif1QwordAvailableCallback isVif1QwordAvailable,
                             ReadVif1QwordCallback readVif1Qword,
                             WriteDmaQwordCallback writeDmaQword,
                             std::size_t qwordBudget = 64U) noexcept;
    void serviceScratchpad(void* context,
                           ReadQwordCallback readQword,
                           WriteDmaQwordCallback writeDmaQword,
                           std::size_t qwordBudget = 64U) noexcept;

    bool sif0TransferActive() const noexcept { return sif0TransferActive_; }
    std::uint32_t sif0Chcr() const noexcept { return sif0Chcr_; }
    std::uint32_t sif0Madr() const noexcept { return sif0Madr_; }
    std::uint32_t sif0Qwc() const noexcept { return sif0Qwc_; }
    bool sif1TransferActive() const noexcept { return sif1TransferActive_; }
    bool sif2TransferActive() const noexcept { return sif2TransferActive_; }
    std::uint32_t sif2Madr() const noexcept { return sif2Madr_; }
    std::uint32_t sif2Qwc() const noexcept { return sif2Qwc_; }
    std::uint32_t sif1Chcr() const noexcept { return sif1Chcr_; }
    std::uint32_t sif1Madr() const noexcept { return sif1Madr_; }
    std::uint32_t sif1Qwc() const noexcept { return sif1Qwc_; }
    bool gifTransferActive() const noexcept { return gifTransferActive_; }
    bool sprFromTransferActive() const noexcept { return sprFromTransferActive_; }
    bool sprToTransferActive() const noexcept { return sprToTransferActive_; }
    bool vif1TransferActive() const noexcept { return vif1TransferActive_; }
    std::uint32_t vif1TransferRemaining() const noexcept { return vif1TransferRemaining_; }
    std::uint32_t vif1Chcr() const noexcept { return vif1Chcr_; }
    std::uint32_t vif1Madr() const noexcept { return vif1Madr_; }
    std::uint32_t vif1Qwc() const noexcept { return vif1Qwc_; }
    std::uint32_t gifTransferRemaining() const noexcept {
        return transferRemaining_;
    }
    std::uint32_t gifChcr() const noexcept { return gifChcr_; }
    std::uint32_t gifMadr() const noexcept { return gifMadr_; }
    std::uint32_t gifQwc() const noexcept { return gifQwc_; }
    std::uint32_t status() const noexcept { return status_; }
    static bool evaluateCop0Condition0(std::uint32_t completionFlags,
                                       std::uint32_t channelSelection) noexcept;
    /** Mirrors the runtime's raw DMAC_STAT pending test, including BEIS. */
    static bool hasPendingCpuInterruptCause(
        std::uint32_t status,
        std::uint32_t interruptMask) noexcept {
        return (status & interruptMask) != 0U ||
               (status & kBusErrorInterruptMask) != 0U;
    }
    bool cop0Condition0() const noexcept {
        return evaluateCop0Condition0(status_, priorityControl_);
    }
    bool interruptPending() const noexcept {
        if ((control_ & kDmaEnableMask) == 0U ||
            (enableRead_ & kMasterDisableMask) != 0U) {
            return false;
        }
        constexpr std::uint32_t maskShift =
            hardware_data::ee::kDmacStatusFields[4].shift;
        const std::uint32_t flags =
            status_ & hardware_data::ee::kDmacStatusFields[0].mask;
        const std::uint32_t masks =
            (status_ & hardware_data::ee::kDmacStatusFields[4].mask) >> maskShift;
        const bool stallInterruptPending =
            (status_ & hardware_data::ee::kDmacStatusFields[1].mask) != 0U &&
            (status_ & hardware_data::ee::kDmacStatusFields[5].mask) != 0U;
        return (flags & masks) != 0U ||
               (status_ & kBusErrorInterruptMask) != 0U ||
               stallInterruptPending;
    }

private:
    bool registerValue(std::uint32_t alignedAddress,
                       std::uint32_t& value) const noexcept;
    bool writeFullRegister(std::uint32_t alignedAddress,
                            std::uint32_t value) noexcept;
    bool isChannelTransferEnabled(std::uint8_t channel) const noexcept;
    static bool decodeAccess(std::uint32_t physicalAddress,
                             std::uint8_t width,
                             std::uint32_t& alignedAddress,
                             std::uint8_t& lane) noexcept;
    void startSif0Transfer() noexcept;
    void failSif0Transfer() noexcept;
    void completeSif0Transfer() noexcept;
    void startSif1Transfer() noexcept;
    void failSif1Transfer() noexcept;
    void completeSif1Transfer() noexcept;
    void startSif2Transfer() noexcept;
    void failSif2Transfer() noexcept;
    void completeSif2Transfer() noexcept;
    void startGifTransfer() noexcept;
    void failGifTransfer() noexcept;
    void completeGifTransfer() noexcept;
    void startVif1Transfer() noexcept;
    void failVif1Transfer() noexcept;
    void completeVif1Transfer() noexcept;
    void startSprFromTransfer() noexcept;
    void failSprFromTransfer() noexcept;
    void completeSprFromTransfer() noexcept;
    void startSprToTransfer() noexcept;
    void failSprToTransfer() noexcept;
    void completeSprToTransfer() noexcept;

    std::uint32_t vif1Chcr_ = 0U;
    std::uint32_t vif1Madr_ = 0U;
    std::uint32_t vif1Qwc_ = 0U;
    std::uint32_t vif1Tadr_ = 0U;
    std::uint32_t vif1Asr0_ = 0U;
    std::uint32_t vif1Asr1_ = 0U;
    std::uint32_t vif1TransferRemaining_ = 0U;
    bool vif1TransferActive_ = false;
    bool vif1DestinationTagLoaded_ = false;
    bool vif1DestinationStopAfterPayload_ = false;

    std::uint32_t sif0Chcr_ = 0U;
    std::uint32_t sif0Madr_ = 0U;
    std::uint32_t sif0Qwc_ = 0U;
    std::uint32_t sif0TransferRemaining_ = 0U;
    bool sif0TransferActive_ = false;
    bool sif0DestinationTagLoaded_ = false;
    bool sif0DestinationStopAfterPayload_ = false;

    std::uint32_t sif1Chcr_ = 0U;
    std::uint32_t sif1Madr_ = 0U;
    std::uint32_t sif1Qwc_ = 0U;
    std::uint32_t sif1Tadr_ = 0U;
    std::uint32_t sif1TransferRemaining_ = 0U;
    std::uint32_t sif2Chcr_ = 0U;
    std::uint32_t sif2Madr_ = 0U;
    std::uint32_t sif2Qwc_ = 0U;
    std::uint32_t sif2TransferRemaining_ = 0U;
    bool sif2TransferActive_ = false;
    bool sif1TransferActive_ = false;
    bool sif1ChainModeActive_ = false;
    bool sif1TagLoaded_ = false;
    bool sif1StopAfterPayload_ = false;
    bool sif1ChainAdvanceTadrToMadr_ = false;

    std::uint32_t sprFromChcr_ = 0U;
    std::uint32_t sprFromMadr_ = 0U;
    std::uint32_t sprFromQwc_ = 0U;
    std::uint32_t sprFromSadr_ = 0U;
    std::uint32_t sprFromTransferRemaining_ = 0U;
    bool sprFromTransferActive_ = false;

    std::uint32_t sprToChcr_ = 0U;
    std::uint32_t sprToMadr_ = 0U;
    std::uint32_t sprToQwc_ = 0U;
    std::uint32_t sprToSadr_ = 0U;
    std::uint32_t sprToTransferRemaining_ = 0U;
    bool sprToTransferActive_ = false;

    std::uint32_t gifChcr_ = 0U;
    std::uint32_t gifMadr_ = 0U;
    std::uint32_t gifQwc_ = 0U;
    std::uint32_t gifTadr_ = 0U;
    std::uint32_t gifAsr0_ = 0U;
    std::uint32_t gifAsr1_ = 0U;

    std::uint32_t control_ = 0U;
    std::uint32_t status_ = 0U;
    std::uint32_t priorityControl_ = 0U;
    std::uint32_t skipQuadword_ = 0U;
    std::uint32_t ringBufferSize_ = 0U;
    std::uint32_t ringBufferOffset_ = 0U;
    std::uint32_t stallAddress_ = 0U;
    std::uint32_t enableRead_ = 0U;
    std::uint32_t enableWrite_ = 0U;

    std::uint32_t transferRemaining_ = 0U;
    bool gifTransferActive_ = false;
    bool chainModeActive_ = false;
    bool chainTagLoaded_ = false;
    bool chainStopAfterPayload_ = false;
    bool chainAdvanceTadrToMadr_ = false;
};

} // namespace droidsx2::core::ps2
