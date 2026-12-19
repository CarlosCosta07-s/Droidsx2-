#pragma once

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * First-stage EE DMAC controller.
 *
 * This implementation executes channel 2 (GIF) in normal and chained modes.
 * Other channels, interleave mode and MFIFO remain outside this first stage.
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

    bool gifTransferActive() const noexcept { return gifTransferActive_; }
    std::uint32_t gifTransferRemaining() const noexcept {
        return transferRemaining_;
    }
    std::uint32_t gifChcr() const noexcept { return gifChcr_; }
    std::uint32_t gifMadr() const noexcept { return gifMadr_; }
    std::uint32_t gifQwc() const noexcept { return gifQwc_; }
    std::uint32_t status() const noexcept { return status_; }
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
        return (flags & masks) != 0U ||
               (status_ & kBusErrorInterruptMask) != 0U;
    }

private:
    bool registerValue(std::uint32_t alignedAddress,
                       std::uint32_t& value) const noexcept;
    bool writeFullRegister(std::uint32_t alignedAddress,
                            std::uint32_t value) noexcept;
    static bool decodeAccess(std::uint32_t physicalAddress,
                             std::uint8_t width,
                             std::uint32_t& alignedAddress,
                             std::uint8_t& lane) noexcept;
    void startGifTransfer() noexcept;
    void failGifTransfer() noexcept;
    void completeGifTransfer() noexcept;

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
