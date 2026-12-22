#include "droidsx2/core/ps2/ee_dmac.hpp"

#include <algorithm>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kChcrModeShift =
    hardware_data::ee::kDmaChcrFields[1].shift;
constexpr std::uint32_t kDmacFlagStall =
    hardware_data::ee::kDmacStatusFields[1].mask;
constexpr std::uint32_t kDmacFlagBusError =
    hardware_data::ee::kDmacStatusFields[3].mask;
constexpr std::uint32_t kDmacStallInterruptMask =
    hardware_data::ee::kDmacStatusFields[5].mask;
constexpr std::uint32_t kDmacStallSourceMask =
    hardware_data::ee::kDmacCtrlFields[3].mask;
constexpr std::uint32_t kDmacStallSourceShift =
    hardware_data::ee::kDmacCtrlFields[3].shift;
constexpr std::uint32_t kDmacSif0StallSource = 1U;
constexpr std::uint32_t kDmacStallDestinationMask =
    hardware_data::ee::kDmacCtrlFields[4].mask;
constexpr std::uint32_t kDmacStallDestinationShift =
    hardware_data::ee::kDmacCtrlFields[4].shift;
constexpr std::uint32_t kDmacSif1StallDestination = 3U;
constexpr std::uint32_t kDmacInterruptFlagMask =
    hardware_data::ee::kDmacStatusFields[0].mask;
constexpr std::uint32_t kDmacInterruptMaskShift =
    hardware_data::ee::kDmacStatusFields[4].shift;
constexpr std::uint32_t kDmacPcrChannelEnableMask =
    hardware_data::ee::kDmacPcrFields[1].mask;
constexpr std::uint32_t kDmacPcrChannelEnableShift =
    hardware_data::ee::kDmacPcrFields[1].shift;
constexpr std::uint32_t kDmacPcrPriorityEnableMask =
    hardware_data::ee::kDmacPcrFields[2].mask;
constexpr std::uint32_t kDmaAddressMask =
    hardware_data::ee::kDmaTagFields[4].mask &
    ~hardware_data::ee::kDmaQwordAlignmentMask;
constexpr std::uint32_t kDmaScratchpadFlag = hardware_data::ee::kDmaTagFields[5].mask;
constexpr std::uint32_t kDmaQwordBytes =
    hardware_data::ee::kDmaQwordBytes;
constexpr std::uint32_t kNormalTransferQwcZero =
    hardware_data::ee::kDmacNormalZeroQwcTransferCount;

constexpr bool isValidVif1DestinationQword(std::uint32_t address) noexcept {
    if ((address & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
        return false;
    }
    if ((address & kDmaScratchpadFlag) != 0U) {
        return true;
    }

    const std::uint32_t physicalAddress =
        address & hardware_data::ee::kDmaPhysicalAddressMask;
    return physicalAddress <=
        hardware_data::memory::kEeRamBytes - kDmaQwordBytes;
}
} // namespace

bool EeDmac::evaluateCop0Condition0(
    std::uint32_t completionFlags,
    std::uint32_t channelSelection) noexcept {
    constexpr std::uint32_t mask =
        hardware_data::ee::kDmacPcrFields[0].mask;
    constexpr std::uint32_t channelMask =
        hardware_data::ee::kDmacStatusFields[0].mask;
    return ((completionFlags & channelMask) |
            (~channelSelection & mask)) == channelMask;
}

void EeDmac::reset() noexcept {
    vif1Chcr_ = 0U;
    vif1Madr_ = 0U;
    vif1Qwc_ = 0U;
    vif1Tadr_ = 0U;
    vif1Asr0_ = 0U;
    vif1Asr1_ = 0U;
    vif1TransferRemaining_ = 0U;
    vif1TransferActive_ = false;
    vif1DestinationTagLoaded_ = false;
    vif1DestinationStopAfterPayload_ = false;
    sif0Chcr_ = 0U;
    sif0Madr_ = 0U;
    sif0Qwc_ = 0U;
    sif0TransferRemaining_ = 0U;
    sif0TransferActive_ = false;
    sif0DestinationTagLoaded_ = false;
    sif0DestinationStopAfterPayload_ = false;
    sif1Chcr_ = 0U;
    sif1Madr_ = 0U;
    sif1Qwc_ = 0U;
    sif1Tadr_ = 0U;
    sif1TransferRemaining_ = 0U;
    sif2Chcr_ = 0U;
    sif2Madr_ = 0U;
    sif2Qwc_ = 0U;
    sif2TransferRemaining_ = 0U;
    sif2TransferActive_ = false;
    sprFromChcr_ = 0U;
    sprFromMadr_ = 0U;
    sprFromQwc_ = 0U;
    sprFromSadr_ = 0U;
    sprFromTransferRemaining_ = 0U;
    sprFromTransferActive_ = false;
    sprToChcr_ = 0U;
    sprToMadr_ = 0U;
    sprToQwc_ = 0U;
    sprToSadr_ = 0U;
    sprToTransferRemaining_ = 0U;
    sprToTransferActive_ = false;
    sif1TransferActive_ = false;
    sif1ChainModeActive_ = false;
    sif1TagLoaded_ = false;
    sif1StopAfterPayload_ = false;
    sif1ChainAdvanceTadrToMadr_ = false;
    gifChcr_ = 0U;
    gifMadr_ = 0U;
    gifQwc_ = 0U;
    gifTadr_ = 0U;
    gifAsr0_ = 0U;
    gifAsr1_ = 0U;
    control_ = 0U;
    status_ = 0U;
    priorityControl_ = 0U;
    skipQuadword_ = 0U;
    ringBufferSize_ = 0U;
    ringBufferOffset_ = 0U;
    stallAddress_ = 0U;
    enableRead_ = 0U;
    enableWrite_ = 0U;
    transferRemaining_ = 0U;
    gifTransferActive_ = false;
    chainModeActive_ = false;
    chainTagLoaded_ = false;
    chainStopAfterPayload_ = false;
    chainAdvanceTadrToMadr_ = false;
}

bool EeDmac::decodeAccess(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint32_t& alignedAddress,
    std::uint8_t& lane) noexcept {
    if ((width != 1U && width != 2U && width != 4U) ||
        (physicalAddress & 0x03U) + width > 4U) {
        return false;
    }
    alignedAddress = physicalAddress & ~0x03U;
    lane = static_cast<std::uint8_t>(physicalAddress & 0x03U);
    return true;
}

bool EeDmac::registerValue(
    std::uint32_t address,
    std::uint32_t& value) const noexcept {
    switch (address) {
    case kVif1Chcr: value = vif1Chcr_; return true;
    case kVif1Madr: value = vif1Madr_; return true;
    case kVif1Qwc: value = vif1Qwc_; return true;
    case kVif1Tadr: value = vif1Tadr_; return true;
    case kVif1Asr0: value = vif1Asr0_; return true;
    case kVif1Asr1: value = vif1Asr1_; return true;
    case kSif0Chcr: value = sif0Chcr_; return true;
    case kSif0Madr: value = sif0Madr_; return true;
    case kSif0Qwc: value = sif0Qwc_; return true;
    case kSif1Chcr: value = sif1Chcr_; return true;
    case kSif1Madr: value = sif1Madr_; return true;
    case kSif1Qwc: value = sif1Qwc_; return true;
    case kSif1Tadr: value = sif1Tadr_; return true;
    case kSif2Chcr: value = sif2Chcr_; return true;
    case kSif2Madr: value = sif2Madr_; return true;
    case kSif2Qwc: value = sif2Qwc_; return true;
    case kSprFromChcr: value = sprFromChcr_; return true;
    case kSprFromMadr: value = sprFromMadr_; return true;
    case kSprFromQwc: value = sprFromQwc_; return true;
    case kSprFromSadr: value = sprFromSadr_; return true;
    case kSprToChcr: value = sprToChcr_; return true;
    case kSprToMadr: value = sprToMadr_; return true;
    case kSprToQwc: value = sprToQwc_; return true;
    case kSprToSadr: value = sprToSadr_; return true;
    case kGifChcr: value = gifChcr_; return true;
    case kGifMadr: value = gifMadr_; return true;
    case kGifQwc: value = gifQwc_; return true;
    case kGifTadr: value = gifTadr_; return true;
    case kGifAsr0: value = gifAsr0_; return true;
    case kGifAsr1: value = gifAsr1_; return true;
    case kControl: value = control_; return true;
    case kStatus:
    case kFakeStatus: value = status_; return true;
    case kPriorityControl: value = priorityControl_; return true;
    case kSkipQuadword: value = skipQuadword_; return true;
    case kRingBufferSize: value = ringBufferSize_; return true;
    case kRingBufferOffset: value = ringBufferOffset_; return true;
    case kStallAddress: value = stallAddress_; return true;
    case kEnableRead: value = enableRead_; return true;
    case kEnableWrite: value = enableWrite_; return true;
    default: return false;
    }
}

bool EeDmac::readRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    std::uint32_t alignedAddress = 0U;
    std::uint8_t lane = 0U;
    if (!decodeAccess(physicalAddress, width, alignedAddress, lane)) {
        return false;
    }

    std::uint32_t raw = 0U;
    if (!registerValue(alignedAddress, raw)) {
        return false;
    }

    const std::uint32_t shift = static_cast<std::uint32_t>(lane) * 8U;
    const std::uint32_t mask = width == 4U
        ? 0xFFFFFFFFU
        : ((1U << (static_cast<std::uint32_t>(width) * 8U)) - 1U);
    value = static_cast<std::uint64_t>((raw >> shift) & mask);
    return true;
}

bool EeDmac::writeRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    std::uint32_t alignedAddress = 0U;
    std::uint8_t lane = 0U;
    if (!decodeAccess(physicalAddress, width, alignedAddress, lane)) {
        return false;
    }

    std::uint32_t previous = 0U;
    if (!registerValue(alignedAddress, previous)) {
        return false;
    }

    const std::uint32_t shift = static_cast<std::uint32_t>(lane) * 8U;
    const std::uint32_t mask = width == 4U
        ? 0xFFFFFFFFU
        : ((1U << (static_cast<std::uint32_t>(width) * 8U)) - 1U);
    const std::uint32_t writeMask = mask << shift;
    const std::uint32_t merged = (previous & ~writeMask) |
        ((static_cast<std::uint32_t>(value) & mask) << shift);
    return writeFullRegister(alignedAddress, merged);
}

bool EeDmac::writeFullRegister(
    std::uint32_t address,
    std::uint32_t value) noexcept {
    if (address >= kVif1Chcr && address <= kVif1Asr1) {
        if (vif1TransferActive_ && address != kVif1Chcr) {
            return true;
        }
        switch (address) {
        case kVif1Chcr:
            if (vif1TransferActive_) {
                if ((value & kChcrStartMask) == 0U) {
                    vif1Chcr_ = value;
                    vif1TransferActive_ = false;
                    vif1TransferRemaining_ = 0U;
                    vif1DestinationTagLoaded_ = false;
                    vif1DestinationStopAfterPayload_ = false;
                }
                return true;
            }
            vif1Chcr_ = value;
            if ((vif1Chcr_ & kChcrStartMask) != 0U) {
                startVif1Transfer();
            }
            return true;
        case kVif1Madr: vif1Madr_ = value & (kDmaAddressMask | kDmaScratchpadFlag); return true;
        case kVif1Qwc: vif1Qwc_ = value & 0x0000FFFFU; return true;
        case kVif1Tadr: vif1Tadr_ = value & (kDmaAddressMask | kDmaScratchpadFlag); return true;
        case kVif1Asr0: vif1Asr0_ = value & (kDmaAddressMask | kDmaScratchpadFlag); return true;
        case kVif1Asr1: vif1Asr1_ = value & (kDmaAddressMask | kDmaScratchpadFlag); return true;
        default: return false;
        }
    }



    if (address >= kSif0Chcr && address <= kSif0Qwc) {
        if (sif0TransferActive_ && address != kSif0Chcr) return true;
        switch (address) {
        case kSif0Chcr:
            if (sif0TransferActive_) {
                if ((value & kChcrStartMask) == 0U) {
                    sif0Chcr_ = value;
                    sif0TransferActive_ = false;
                    sif0TransferRemaining_ = 0U;
                    sif0DestinationTagLoaded_ = false;
                    sif0DestinationStopAfterPayload_ = false;
                }
                return true;
            }
            sif0Chcr_ = value;
            if ((sif0Chcr_ & kChcrStartMask) != 0U) startSif0Transfer();
            return true;
        case kSif0Madr:
            sif0Madr_ = value & (kDmaAddressMask | kDmaScratchpadFlag);
            return true;
        case kSif0Qwc:
            sif0Qwc_ = value & 0x0000FFFFU;
            return true;
        default: return false;
        }
    }

    if (address >= kSif1Chcr && address <= kSif1Tadr) {
        if (sif1TransferActive_ && address != kSif1Chcr) {
            return true;
        }
        switch (address) {
        case kSif1Chcr:
            if (sif1TransferActive_) {
                if ((value & kChcrStartMask) == 0U) {
                    sif1Chcr_ = value;
                    sif1TransferActive_ = false;
                    sif1TransferRemaining_ = 0U;
                    sif1ChainModeActive_ = false;
                    sif1TagLoaded_ = false;
                    sif1StopAfterPayload_ = false;
                    sif1ChainAdvanceTadrToMadr_ = false;
                }
                return true;
            }
            sif1Chcr_ = value;
            if ((sif1Chcr_ & kChcrStartMask) != 0U) {
                startSif1Transfer();
            }
            return true;
        case kSif1Madr:
            sif1Madr_ = value & (kDmaAddressMask | kDmaScratchpadFlag);
            return true;
        case kSif1Qwc:
            sif1Qwc_ = value & 0x0000FFFFU;
            return true;
        case kSif1Tadr:
            sif1Tadr_ = value & (kDmaAddressMask | kDmaScratchpadFlag);
            return true;
        default:
            return false;
        }
    }

    if (address >= kSif2Chcr && address <= kSif2Qwc) {
        if (sif2TransferActive_ && address != kSif2Chcr) return true;
        switch (address) {
        case kSif2Chcr:
            if (sif2TransferActive_) {
                if ((value & kChcrStartMask) == 0U) {
                    sif2Chcr_ = value;
                    sif2TransferActive_ = false;
                    sif2TransferRemaining_ = 0U;
                }
                return true;
            }
            sif2Chcr_ = value;
            if ((sif2Chcr_ & kChcrStartMask) != 0U) startSif2Transfer();
            return true;
        case kSif2Madr:
            sif2Madr_ = value & (kDmaAddressMask | kDmaScratchpadFlag);
            return true;
        case kSif2Qwc:
            sif2Qwc_ = value & 0x0000FFFFU;
            return true;
        default: return false;
        }
    }

    if (address >= kGifChcr && address <= kGifAsr1) {
        if (gifTransferActive_ && address != kGifChcr) {
            return true;
        }
        switch (address) {
        case kGifChcr:
            if (gifTransferActive_) {
                // Clearing STR aborts the active channel. Parameter writes
                // during a transfer are ignored until the channel is stopped.
                if ((value & kChcrStartMask) == 0U) {
                    gifChcr_ = value;
                    gifTransferActive_ = false;
                    transferRemaining_ = 0U;
                    chainModeActive_ = false;
                    chainTagLoaded_ = false;
                    chainStopAfterPayload_ = false;
                    chainAdvanceTadrToMadr_ = false;
                }
                return true;
            }
            gifChcr_ = value;
            if ((gifChcr_ & kChcrStartMask) != 0U) {
                startGifTransfer();
            }
            return true;
        case kGifMadr: gifMadr_ = value & kDmaAddressMask; return true;
        case kGifQwc: gifQwc_ = value & 0x0000FFFFU; return true;
        case kGifTadr: gifTadr_ = value & kDmaAddressMask; return true;
        case kGifAsr0: gifAsr0_ = value & kDmaAddressMask; return true;
        case kGifAsr1: gifAsr1_ = value & kDmaAddressMask; return true;
        default: return false;
        }
    }

    if (address >= kSprFromChcr && address <= kSprFromSadr) {
        if (sprFromTransferActive_ && address != kSprFromChcr) {
            return true;
        }
        switch (address) {
        case kSprFromChcr:
            if (sprFromTransferActive_) {
                if ((value & kChcrStartMask) == 0U) {
                    sprFromChcr_ = value;
                    sprFromTransferActive_ = false;
                    sprFromTransferRemaining_ = 0U;
                }
                return true;
            }
            sprFromChcr_ = value;
            if ((sprFromChcr_ & kChcrStartMask) != 0U) {
                startSprFromTransfer();
            }
            return true;
        case kSprFromMadr:
            sprFromMadr_ = value & kDmaAddressMask;
            return true;
        case kSprFromQwc:
            sprFromQwc_ = value & 0x0000FFFFU;
            return true;
        case kSprFromSadr:
            sprFromSadr_ = value &
                (static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) - 16U);
            return true;
        default:
            return false;
        }
    }

    if (address >= kSprToChcr && address <= kSprToSadr) {
        if (sprToTransferActive_ && address != kSprToChcr) {
            return true;
        }
        switch (address) {
        case kSprToChcr:
            if (sprToTransferActive_) {
                if ((value & kChcrStartMask) == 0U) {
                    sprToChcr_ = value;
                    sprToTransferActive_ = false;
                    sprToTransferRemaining_ = 0U;
                }
                return true;
            }
            sprToChcr_ = value;
            if ((sprToChcr_ & kChcrStartMask) != 0U) {
                startSprToTransfer();
            }
            return true;
        case kSprToMadr:
            sprToMadr_ = value & kDmaAddressMask;
            return true;
        case kSprToQwc:
            sprToQwc_ = value & 0x0000FFFFU;
            return true;
        case kSprToSadr:
            sprToSadr_ = value &
                (static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) - 16U);
            return true;
        default:
            return false;
        }
    }

    switch (address) {
    case kControl:
        control_ = value;
        return true;
    case kStatus:
    case kFakeStatus: {
        const std::uint32_t clearFlags = value & 0x0000FFFFU;
        const std::uint32_t toggleMasks =
            (value >> kDmacInterruptMaskShift) & kDmacInterruptFlagMask;
        status_ &= ~clearFlags;
        status_ ^= toggleMasks << kDmacInterruptMaskShift;
        if ((value & kDmacStallInterruptMask) != 0U) {
            status_ ^= kDmacStallInterruptMask;
        }
        return true;
    }
    case kPriorityControl:
        priorityControl_ = value;
        return true;
    case kSkipQuadword:
        skipQuadword_ = value;
        return true;
    case kRingBufferSize:
        ringBufferSize_ = value & 0x7FFFFFFFU;
        return true;
    case kRingBufferOffset:
        ringBufferOffset_ = value & 0x7FFFFFFFU;
        return true;
    case kStallAddress:
        stallAddress_ = value & kDmaAddressMask;
        return true;
    case kEnableRead:
        return true;
    case kEnableWrite:
        enableWrite_ = value;
        enableRead_ = value;
        return true;
    default:
        return false;
    }
}

bool EeDmac::isChannelTransferEnabled(std::uint8_t channel) const noexcept {
    if ((control_ & kDmaEnableMask) == 0U ||
        (enableRead_ & kMasterDisableMask) != 0U) {
        return false;
    }

    // D_PCR.CDE only gates channels while D_PCR.PCE is asserted. Keeping
    // this policy here makes every channel service obey the same hardware
    // gate without introducing a second DMA controller or transfer path.
    if ((priorityControl_ & kDmacPcrPriorityEnableMask) == 0U) {
        return true;
    }
    if (channel >= 10U) {
        return false;
    }

    const std::uint32_t enabledChannels =
        (priorityControl_ & kDmacPcrChannelEnableMask) >>
        kDmacPcrChannelEnableShift;
    return (enabledChannels & (1U << channel)) != 0U;
}

void EeDmac::startVif1Transfer() noexcept {
    const std::uint32_t mode =
        (vif1Chcr_ & kChcrModeMask) >> kChcrModeShift;
    const bool fromVif1ToEe =
        (vif1Chcr_ & kChcrDirectionMask) == 0U;

    // D1 destination-chain descriptors are supplied by the VIF1 peripheral,
    // unlike GIF source-chain descriptors which are fetched from TADR.
    vif1TransferActive_ = fromVif1ToEe && (mode == 0U || mode == 1U);
    vif1TransferRemaining_ = !vif1TransferActive_
        ? 0U
        : (vif1Qwc_ == 0U && mode == 0U
            ? kNormalTransferQwcZero
            : vif1Qwc_);
    // Destination-chain mode first drains the programmed MADR/QWC segment.
    // Only after that initial segment reaches zero is the first tag requested
    // from the VIF1 peripheral stream.
    vif1DestinationTagLoaded_ =
        vif1TransferActive_ && mode == 1U && vif1TransferRemaining_ != 0U;
    vif1DestinationStopAfterPayload_ = false;
}

void EeDmac::failVif1Transfer() noexcept {
    status_ |= kDmacFlagBusError;
    vif1Chcr_ &= ~kChcrStartMask;
    vif1TransferActive_ = false;
    vif1TransferRemaining_ = 0U;
    vif1DestinationTagLoaded_ = false;
    vif1DestinationStopAfterPayload_ = false;
}

void EeDmac::completeVif1Transfer() noexcept {
    vif1Chcr_ &= ~kChcrStartMask;
    status_ |= (1U << hardware_data::ee::kEeDmaChannels[1].number);
    vif1TransferActive_ = false;
    vif1TransferRemaining_ = 0U;
    vif1DestinationTagLoaded_ = false;
    vif1DestinationStopAfterPayload_ = false;
}



void EeDmac::startSif0Transfer() noexcept {
    const std::uint32_t mode =
        (sif0Chcr_ & kChcrModeMask) >> kChcrModeShift;
    sif0TransferActive_ = mode == 0U || mode == 1U;
    sif0TransferRemaining_ = !sif0TransferActive_ ? 0U :
        (mode == 0U && sif0Qwc_ == 0U ? kNormalTransferQwcZero : sif0Qwc_);
    sif0DestinationTagLoaded_ =
        sif0TransferActive_ && mode == 1U && sif0TransferRemaining_ != 0U;
    sif0DestinationStopAfterPayload_ = false;
}

void EeDmac::failSif0Transfer() noexcept {
    status_ |= kDmacFlagBusError;
    sif0Chcr_ &= ~kChcrStartMask;
    sif0TransferActive_ = false;
    sif0TransferRemaining_ = 0U;
    sif0DestinationTagLoaded_ = false;
    sif0DestinationStopAfterPayload_ = false;
}

void EeDmac::completeSif0Transfer() noexcept {
    sif0Chcr_ &= ~kChcrStartMask;
    status_ |= (1U << hardware_data::ee::kEeDmaChannels[5].number);
    sif0TransferActive_ = false;
    sif0TransferRemaining_ = 0U;
    sif0DestinationTagLoaded_ = false;
    sif0DestinationStopAfterPayload_ = false;
}

void EeDmac::serviceSif0(
    void* context,
    IsSif0QwordAvailableCallback isSif0QwordAvailable,
    ReadSif0QwordCallback readSif0Qword,
    WriteDmaQwordCallback writeDmaQword,
    std::size_t qwordBudget) noexcept {
    if (!sif0TransferActive_ || isSif0QwordAvailable == nullptr ||
        readSif0Qword == nullptr || writeDmaQword == nullptr ||
        qwordBudget == 0U) return;
    if (!isChannelTransferEnabled(5U)) return;

    const std::uint32_t mode =
        (sif0Chcr_ & kChcrModeMask) >> kChcrModeShift;
    if (mode != 0U && mode != 1U) return;
    const bool destinationChain = mode == 1U;
    const std::uint32_t tagQwcMask = hardware_data::ee::kDmaTagFields[0].mask;
    const std::uint32_t tagIdMask = hardware_data::ee::kDmaTagFields[2].mask;
    const std::uint32_t tagIdShift = hardware_data::ee::kDmaTagFields[2].shift;
    const std::uint32_t tagIrqMask = hardware_data::ee::kDmaTagFields[3].mask;
    const std::uint32_t tagAddressMask = hardware_data::ee::kDmaTagFields[4].mask;
    const std::uint32_t tagSprMask = hardware_data::ee::kDmaTagFields[5].mask;

    const auto advanceAddress = [](std::uint32_t base,
                                   std::uint32_t& result) noexcept {
        if ((base & hardware_data::ee::kDmaQwordAlignmentMask) != 0U)
            return false;
        constexpr std::uint32_t scratchpadOffsetMask =
            static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) - 16U;
        if ((base & kDmaScratchpadFlag) != 0U) {
            result = kDmaScratchpadFlag |
                ((base + kDmaQwordBytes) & scratchpadOffsetMask);
            return true;
        }
        const std::uint64_t next = static_cast<std::uint64_t>(base) + kDmaQwordBytes;
        if (next > kDmaAddressMask) return false;
        result = static_cast<std::uint32_t>(next);
        return true;
    };

    std::size_t workDone = 0U;
    while (workDone < qwordBudget && sif0TransferActive_) {
        if (destinationChain && !sif0DestinationTagLoaded_) {
            if (!isSif0QwordAvailable(context)) return;
            std::uint64_t tagLow = 0U, tagHigh = 0U;
            if (!readSif0Qword(context, tagLow, tagHigh)) return;
            (void)tagHigh;
            ++workDone;
            const std::uint32_t header = static_cast<std::uint32_t>(tagLow);
            const std::uint32_t tagId = (header & tagIdMask) >> tagIdShift;
            const std::uint32_t tagQwc = header & tagQwcMask;
            const bool tagIrq = (header & tagIrqMask) != 0U;
            // First destination-chain slice: CNT, CNTS and END only.
            if (tagId != 0U && tagId != 1U && tagId != 7U) {
                failSif0Transfer();
                return;
            }
            const std::uint32_t address = static_cast<std::uint32_t>(tagLow >> 32U);
            sif0Madr_ = address & (tagAddressMask | tagSprMask);
            // CNTS participates in the SIF0 stall-control path. When D_CTRL.STS
            // selects SIF0, STADR is advanced to the end of this destination
            // window so the producer can stop before overwriting unread data.
            const std::uint32_t stallSource =
                (control_ & kDmacStallSourceMask) >>
                kDmacStallSourceShift;
            if (tagId == 1U && stallSource == kDmacSif0StallSource) {
                const std::uint64_t windowEnd =
                    static_cast<std::uint64_t>(sif0Madr_) +
                    static_cast<std::uint64_t>(tagQwc) * kDmaQwordBytes;
                if ((sif0Madr_ & kDmaScratchpadFlag) != 0U) {
                    constexpr std::uint32_t scratchpadOffsetMask =
                        static_cast<std::uint32_t>(
                            hardware_data::memory::kScratchpadBytes) - 16U;
                    stallAddress_ = kDmaScratchpadFlag |
                        (static_cast<std::uint32_t>(windowEnd) &
                         scratchpadOffsetMask);
                } else {
                    stallAddress_ =
                        static_cast<std::uint32_t>(windowEnd) & kDmaAddressMask;
                }
            }
            sif0TransferRemaining_ = tagQwc;
            sif0Qwc_ = tagQwc;
            sif0Chcr_ = (sif0Chcr_ & 0x0000FFFFU) | (header & 0xFFFF0000U);
            sif0DestinationTagLoaded_ = true;
            sif0DestinationStopAfterPayload_ =
                tagId == 7U ||
                (((sif0Chcr_ & kChcrTagInterruptMask) != 0U) && tagIrq);
            if (sif0TransferRemaining_ == 0U) {
                const bool finish = sif0DestinationStopAfterPayload_;
                sif0DestinationTagLoaded_ = false;
                sif0DestinationStopAfterPayload_ = false;
                if (finish) { completeSif0Transfer(); return; }
                continue;
            }
        }

        if (sif0TransferRemaining_ == 0U) {
            if (!destinationChain) { completeSif0Transfer(); return; }
            const bool finish = sif0DestinationStopAfterPayload_;
            sif0DestinationTagLoaded_ = false;
            sif0DestinationStopAfterPayload_ = false;
            if (finish) { completeSif0Transfer(); return; }
            continue;
        }
        if (!isSif0QwordAvailable(context)) return;
        if (!isValidVif1DestinationQword(sif0Madr_)) {
            failSif0Transfer();
            return;
        }
        std::uint64_t low = 0U, high = 0U;
        if (!readSif0Qword(context, low, high)) return;
        if (!writeDmaQword(context, sif0Madr_, low, high)) {
            failSif0Transfer();
            return;
        }
        std::uint32_t nextAddress = 0U;
        if (!advanceAddress(sif0Madr_, nextAddress)) {
            failSif0Transfer();
            return;
        }
        sif0Madr_ = nextAddress;
        --sif0TransferRemaining_;
        sif0Qwc_ = sif0TransferRemaining_ & 0x0000FFFFU;
        ++workDone;
        if (sif0TransferRemaining_ == 0U) {
            if (!destinationChain) { completeSif0Transfer(); return; }
            const bool finish = sif0DestinationStopAfterPayload_;
            sif0DestinationTagLoaded_ = false;
            sif0DestinationStopAfterPayload_ = false;
            if (finish) { completeSif0Transfer(); return; }
        }
    }
}

void EeDmac::startSif1Transfer() noexcept {
    const std::uint32_t mode =
        (sif1Chcr_ & kChcrModeMask) >> kChcrModeShift;
    sif1ChainModeActive_ = mode == 1U;
    sif1TransferActive_ = mode == 0U || mode == 1U;
    sif1TransferRemaining_ =
        sif1TransferActive_ && mode == 0U ? sif1Qwc_ : 0U;
    sif1TagLoaded_ = false;
    sif1StopAfterPayload_ = false;
    sif1ChainAdvanceTadrToMadr_ = false;
    if (sif1TransferActive_ && !sif1ChainModeActive_ &&
        sif1TransferRemaining_ == 0U) {
        completeSif1Transfer();
    }
}

void EeDmac::failSif1Transfer() noexcept {
    status_ |= kDmacFlagBusError;
    sif1Chcr_ &= ~kChcrStartMask;
    sif1TransferActive_ = false;
    sif1TransferRemaining_ = 0U;
    sif1ChainModeActive_ = false;
    sif1TagLoaded_ = false;
    sif1StopAfterPayload_ = false;
    sif1ChainAdvanceTadrToMadr_ = false;
}

void EeDmac::completeSif1Transfer() noexcept {
    sif1Chcr_ &= ~kChcrStartMask;
    status_ |= (1U << hardware_data::ee::kEeDmaChannels[6].number);
    sif1TransferActive_ = false;
    sif1TransferRemaining_ = 0U;
    sif1ChainModeActive_ = false;
    sif1TagLoaded_ = false;
    sif1StopAfterPayload_ = false;
    sif1ChainAdvanceTadrToMadr_ = false;
}

void EeDmac::serviceSif1(
    void* context,
    ReadQwordCallback readQword,
    WriteSif1QwordCallback writeSif1Qword,
    GetSif1FreeQwordsCallback getSif1FreeQwords,
    std::size_t qwordBudget) noexcept {
    if (!sif1TransferActive_ || readQword == nullptr ||
        writeSif1Qword == nullptr || getSif1FreeQwords == nullptr ||
        qwordBudget == 0U) {
        return;
    }
    if (!isChannelTransferEnabled(6U)) {
        return;
    }

    const auto advanceAddress = [](std::uint32_t base,
                                   std::uint32_t& result) noexcept {
        if ((base & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
            return false;
        }
        constexpr std::uint32_t scratchpadOffsetMask =
            static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) -
            kDmaQwordBytes;
        if ((base & kDmaScratchpadFlag) != 0U) {
            result = kDmaScratchpadFlag |
                ((base + kDmaQwordBytes) & scratchpadOffsetMask);
            return true;
        }
        const std::uint64_t next =
            static_cast<std::uint64_t>(base) + kDmaQwordBytes;
        if (next > kDmaAddressMask) {
            return false;
        }
        result = static_cast<std::uint32_t>(next);
        return true;
    };

    const auto stallsAtStadr = [&](std::uint32_t currentAddress,
                                    std::uint32_t qwc) noexcept {
        const std::uint32_t stallDestination =
            (control_ & kDmacStallDestinationMask) >>
            kDmacStallDestinationShift;
        if (stallDestination != kDmacSif1StallDestination) {
            return false;
        }
        constexpr std::uint32_t currentTagIdMask =
            hardware_data::ee::kDmaTagFields[2].mask;
        constexpr std::uint32_t currentTagIdShift =
            hardware_data::ee::kDmaTagFields[2].shift;
        const std::uint32_t currentTagId =
            (sif1Chcr_ & currentTagIdMask) >> currentTagIdShift;
        if (sif1ChainModeActive_ && currentTagId != 4U) {
            return false;
        }

        const std::size_t fifoFreeQwords = getSif1FreeQwords(context);
        const std::size_t plannedQwords = std::min<std::size_t>(
            static_cast<std::size_t>(qwc), fifoFreeQwords);
        const std::uint64_t plannedEnd =
            static_cast<std::uint64_t>(currentAddress) +
            static_cast<std::uint64_t>(plannedQwords) * kDmaQwordBytes;
        if (plannedEnd <= stallAddress_) {
            return false;
        }

        status_ |= kDmacFlagStall;
        return true;
    };

    if (!sif1ChainModeActive_) {
        if (stallsAtStadr(sif1Madr_, sif1TransferRemaining_)) {
            return;
        }
        for (std::size_t transferred = 0U;
             transferred < qwordBudget && sif1TransferRemaining_ != 0U;
             ++transferred) {
            if ((sif1Madr_ & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
                failSif1Transfer();
                return;
            }
            std::uint64_t low = 0U;
            std::uint64_t high = 0U;
            if (!readQword(context, sif1Madr_, low, high)) {
                failSif1Transfer();
                return;
            }
            // FIFO pressure is a stall: keep the current QW pending and do not
            // advance MADR/QWC until all four words fit atomically.
            if (!writeSif1Qword(context, low, high)) {
                return;
            }
            std::uint32_t nextAddress = 0U;
            if (!advanceAddress(sif1Madr_, nextAddress)) {
                failSif1Transfer();
                return;
            }
            sif1Madr_ = nextAddress;
            --sif1TransferRemaining_;
            sif1Qwc_ = sif1TransferRemaining_ & 0x0000FFFFU;
        }
        if (sif1TransferRemaining_ == 0U) {
            completeSif1Transfer();
        }
        return;
    }

    const std::uint32_t tagQwcMask = hardware_data::ee::kDmaTagFields[0].mask;
    const std::uint32_t tagIdMask = hardware_data::ee::kDmaTagFields[2].mask;
    const std::uint32_t tagIdShift = hardware_data::ee::kDmaTagFields[2].shift;
    const std::uint32_t tagIrqMask = hardware_data::ee::kDmaTagFields[3].mask;
    const std::uint32_t tagAddressMask = hardware_data::ee::kDmaTagFields[4].mask;
    const std::uint32_t tagSprMask = hardware_data::ee::kDmaTagFields[5].mask;
    const std::uint32_t tagTransferEnableMask =
        hardware_data::ee::kDmaChcrFields[3].mask;

    std::size_t workDone = 0U;
    while (workDone < qwordBudget && sif1TransferActive_) {
        if (!sif1TagLoaded_) {
            const std::uint32_t tagAddress = sif1Tadr_;
            if ((tagAddress & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
                failSif1Transfer();
                return;
            }
            std::uint64_t tagLow = 0U;
            std::uint64_t tagHigh = 0U;
            if (!readQword(context, tagAddress, tagLow, tagHigh)) {
                failSif1Transfer();
                return;
            }
            ++workDone;

            const std::uint32_t header = static_cast<std::uint32_t>(tagLow);
            const std::uint32_t tagId = (header & tagIdMask) >> tagIdShift;
            const std::uint32_t tagQwc = header & tagQwcMask;
            const bool tagIrq = (header & tagIrqMask) != 0U;
            const std::uint32_t tagDataAddress =
                static_cast<std::uint32_t>(tagLow >> 32U) &
                (tagAddressMask | tagSprMask);
            std::uint32_t addressAfterTag = 0U;
            if (!advanceAddress(tagAddress, addressAfterTag)) {
                failSif1Transfer();
                return;
            }

            std::uint32_t selectedDataAddress = 0U;
            std::uint32_t selectedTagAddress = tagAddress;
            bool advanceTagToPayloadEnd = false;
            bool stopAfterPayload = false;
            switch (tagId) {
            case 0U: // REFE: external payload followed by termination.
                selectedDataAddress = tagDataAddress;
                selectedTagAddress = addressAfterTag;
                stopAfterPayload = true;
                break;
            case 1U: // CNT: inline payload; next tag follows the payload.
                selectedDataAddress = addressAfterTag;
                selectedTagAddress = addressAfterTag;
                advanceTagToPayloadEnd = true;
                break;
            case 2U: // NEXT: inline payload; then branch to ADDR.
                selectedDataAddress = addressAfterTag;
                selectedTagAddress = tagDataAddress;
                break;
            case 3U: // REF: external payload; next tag follows this tag.
                selectedDataAddress = tagDataAddress;
                selectedTagAddress = addressAfterTag;
                break;
            case 4U: // REFS: external payload with D_CTRL.STD stall control.
                selectedDataAddress = tagDataAddress;
                selectedTagAddress = addressAfterTag;
                break;
            case 7U: // END: inline payload followed by termination.
                selectedDataAddress = addressAfterTag;
                selectedTagAddress = tagAddress;
                stopAfterPayload = true;
                break;
            default:
                // The PCSX2 SIF1 source-chain helper ends on unsupported IDs
                // while retaining ADDR as MADR and the current tag as TADR.
                // This covers CALL/RET on this path without inventing an
                // address-stack implementation that SIF1 does not use here.
                selectedDataAddress = tagDataAddress;
                selectedTagAddress = tagAddress;
                stopAfterPayload = true;
                break;
            }

            if ((selectedDataAddress &
                 hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
                failSif1Transfer();
                return;
            }
            // TTE copies the source tag to the SIF1 stream before payload.
            // A full FIFO leaves the descriptor untouched for a clean retry.
            if ((sif1Chcr_ & tagTransferEnableMask) != 0U) {
                if (!writeSif1Qword(context, tagLow, tagHigh)) {
                    return;
                }
                ++workDone;
            }

            sif1Madr_ = selectedDataAddress;
            sif1Tadr_ = selectedTagAddress;
            sif1TransferRemaining_ = tagQwc;
            sif1Qwc_ = tagQwc;
            sif1Chcr_ = (sif1Chcr_ & 0x0000FFFFU) |
                (header & 0xFFFF0000U);
            sif1StopAfterPayload_ = stopAfterPayload ||
                (((sif1Chcr_ & kChcrTagInterruptMask) != 0U) && tagIrq);
            sif1ChainAdvanceTadrToMadr_ = advanceTagToPayloadEnd;
            sif1TagLoaded_ = true;
        }

        if (sif1TransferRemaining_ == 0U) {
            const bool finish = sif1StopAfterPayload_;
            if (sif1ChainAdvanceTadrToMadr_) {
                sif1Tadr_ = sif1Madr_;
            }
            sif1TagLoaded_ = false;
            sif1StopAfterPayload_ = false;
            sif1ChainAdvanceTadrToMadr_ = false;
            if (finish) {
                completeSif1Transfer();
                return;
            }
            continue;
        }
        if (workDone >= qwordBudget) {
            return;
        }

        if ((sif1Madr_ & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
            failSif1Transfer();
            return;
        }
        if (stallsAtStadr(sif1Madr_, sif1TransferRemaining_)) {
            return;
        }
        std::uint32_t nextAddress = 0U;
        if (!advanceAddress(sif1Madr_, nextAddress)) {
            failSif1Transfer();
            return;
        }

        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        if (!readQword(context, sif1Madr_, low, high)) {
            failSif1Transfer();
            return;
        }
        if (!writeSif1Qword(context, low, high)) {
            return;
        }

        sif1Madr_ = nextAddress;
        --sif1TransferRemaining_;
        sif1Qwc_ = sif1TransferRemaining_ & 0x0000FFFFU;
        ++workDone;

        if (sif1TransferRemaining_ == 0U) {
            const bool finish = sif1StopAfterPayload_;
            if (sif1ChainAdvanceTadrToMadr_) {
                sif1Tadr_ = sif1Madr_;
            }
            sif1TagLoaded_ = false;
            sif1StopAfterPayload_ = false;
            sif1ChainAdvanceTadrToMadr_ = false;
            if (finish) {
                completeSif1Transfer();
                return;
            }
        }
    }
}

void EeDmac::startSif2Transfer() noexcept {
    const std::uint32_t mode =
        (sif2Chcr_ & kChcrModeMask) >> kChcrModeShift;
    if (mode != 0U) {
        failSif2Transfer();
        return;
    }
    sif2TransferActive_ = true;
    sif2TransferRemaining_ = sif2Qwc_ == 0U
        ? kNormalTransferQwcZero : sif2Qwc_;
}

void EeDmac::failSif2Transfer() noexcept {
    status_ |= kDmacFlagBusError;
    sif2Chcr_ &= ~kChcrStartMask;
    sif2TransferActive_ = false;
    sif2TransferRemaining_ = 0U;
}

void EeDmac::completeSif2Transfer() noexcept {
    sif2Chcr_ &= ~kChcrStartMask;
    status_ |= (1U << hardware_data::ee::kEeDmaChannels[7].number);
    sif2TransferActive_ = false;
    sif2TransferRemaining_ = 0U;
}

void EeDmac::serviceSif2(
    void* context,
    ReadQwordCallback readQword,
    WriteDmaQwordCallback writeDmaQword,
    ReadSif2QwordCallback readSif2Qword,
    WriteSif2QwordCallback writeSif2Qword,
    std::size_t qwordBudget) noexcept {
    if (!sif2TransferActive_ || qwordBudget == 0U ||
        readQword == nullptr || writeDmaQword == nullptr ||
        readSif2Qword == nullptr || writeSif2Qword == nullptr) return;
    if (!isChannelTransferEnabled(7U)) return;

    const bool eeRamToSif = (sif2Chcr_ & kChcrDirectionMask) != 0U;
    const auto validAddress = [](std::uint32_t address) noexcept {
        if ((address & hardware_data::ee::kDmaQwordAlignmentMask) != 0U)
            return false;
        if ((address & kDmaScratchpadFlag) != 0U) return true;
        const std::uint32_t physical =
            address & hardware_data::ee::kDmaPhysicalAddressMask;
        return physical <=
            hardware_data::memory::kEeRamBytes - kDmaQwordBytes;
    };
    const auto advanceAddress = [](std::uint32_t base,
                                   std::uint32_t& result) noexcept {
        if ((base & hardware_data::ee::kDmaQwordAlignmentMask) != 0U)
            return false;
        constexpr std::uint32_t scratchpadOffsetMask =
            static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) - 16U;
        if ((base & kDmaScratchpadFlag) != 0U) {
            result = kDmaScratchpadFlag | ((base + 16U) & scratchpadOffsetMask);
            return true;
        }
        const std::uint64_t next = static_cast<std::uint64_t>(base) + 16U;
        if (next > kDmaAddressMask) return false;
        result = static_cast<std::uint32_t>(next);
        return true;
    };

    for (std::size_t transferred = 0U;
         transferred < qwordBudget && sif2TransferRemaining_ != 0U;
         ++transferred) {
        if (!validAddress(sif2Madr_)) {
            failSif2Transfer();
            return;
        }
        std::uint32_t nextAddress = 0U;
        if (!advanceAddress(sif2Madr_, nextAddress)) {
            failSif2Transfer();
            return;
        }

        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        if (eeRamToSif) {
            if (!readQword(context, sif2Madr_, low, high)) {
                failSif2Transfer();
                return;
            }
            // FIFO-full is backpressure: retain MADR/QWC and retry later.
            if (!writeSif2Qword(context, low, high)) return;
        } else {
            // Validate destination before dequeuing so an invalid EE address
            // never discards a source quadword from the shared FIFO.
            if (!readSif2Qword(context, low, high)) return;
            if (!writeDmaQword(context, sif2Madr_, low, high)) {
                failSif2Transfer();
                return;
            }
        }

        sif2Madr_ = nextAddress;
        --sif2TransferRemaining_;
        sif2Qwc_ = sif2TransferRemaining_ & 0x0000FFFFU;
    }
    if (sif2TransferRemaining_ == 0U) completeSif2Transfer();
}

void EeDmac::startSprFromTransfer() noexcept {
    const std::uint32_t mode =
        (sprFromChcr_ & kChcrModeMask) >> kChcrModeShift;
    // D8 is a fixed-direction normal channel: scratchpad -> main RAM.
    sprFromTransferActive_ = mode == 0U;
    sprFromTransferRemaining_ = !sprFromTransferActive_ ? 0U :
        (sprFromQwc_ == 0U ? kNormalTransferQwcZero : sprFromQwc_);
}

void EeDmac::failSprFromTransfer() noexcept {
    status_ |= kDmacFlagBusError;
    sprFromChcr_ &= ~kChcrStartMask;
    sprFromTransferActive_ = false;
    sprFromTransferRemaining_ = 0U;
}

void EeDmac::completeSprFromTransfer() noexcept {
    sprFromChcr_ &= ~kChcrStartMask;
    status_ |= (1U << hardware_data::ee::kEeDmaChannels[8].number);
    sprFromTransferActive_ = false;
    sprFromTransferRemaining_ = 0U;
}

void EeDmac::startSprToTransfer() noexcept {
    const std::uint32_t mode =
        (sprToChcr_ & kChcrModeMask) >> kChcrModeShift;
    // D9 is a fixed-direction normal channel: main RAM -> scratchpad.
    sprToTransferActive_ = mode == 0U;
    sprToTransferRemaining_ = !sprToTransferActive_ ? 0U :
        (sprToQwc_ == 0U ? kNormalTransferQwcZero : sprToQwc_);
}

void EeDmac::failSprToTransfer() noexcept {
    status_ |= kDmacFlagBusError;
    sprToChcr_ &= ~kChcrStartMask;
    sprToTransferActive_ = false;
    sprToTransferRemaining_ = 0U;
}

void EeDmac::completeSprToTransfer() noexcept {
    sprToChcr_ &= ~kChcrStartMask;
    status_ |= (1U << hardware_data::ee::kEeDmaChannels[9].number);
    sprToTransferActive_ = false;
    sprToTransferRemaining_ = 0U;
}

void EeDmac::serviceScratchpad(
    void* context,
    ReadQwordCallback readQword,
    WriteDmaQwordCallback writeDmaQword,
    std::size_t qwordBudget) noexcept {
    if ((!sprFromTransferActive_ && !sprToTransferActive_) ||
        context == nullptr || readQword == nullptr ||
        writeDmaQword == nullptr || qwordBudget == 0U) {
        return;
    }
    const bool sprFromEnabled =
        sprFromTransferActive_ && isChannelTransferEnabled(8U);
    const bool sprToEnabled =
        sprToTransferActive_ && isChannelTransferEnabled(9U);
    if (!sprFromEnabled && !sprToEnabled) {
        return;
    }

    constexpr std::uint32_t kScratchpadFlag =
        hardware_data::ee::kDmaTagFields[5].mask;
    constexpr std::uint32_t kScratchpadOffsetMask =
        static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) - 16U;
    constexpr std::uint32_t kPhysicalAddressMask =
        hardware_data::ee::kDmaPhysicalAddressMask;
    constexpr std::uint32_t kMainRamLastQword =
        static_cast<std::uint32_t>(hardware_data::memory::kEeRamBytes) - 16U;

    const auto mainRamAddressValid = [](std::uint32_t address) noexcept {
        const std::uint32_t physical = address & kPhysicalAddressMask;
        return (address & hardware_data::ee::kDmaQwordAlignmentMask) == 0U &&
               physical <= kMainRamLastQword;
    };
    const auto advanceScratchpad = [](std::uint32_t address) noexcept {
        return (address + 16U) & kScratchpadOffsetMask;
    };
    const auto advanceMainRam = [](std::uint32_t address) noexcept {
        return (address + 16U) & kDmaAddressMask;
    };

    // These channels have independent request state. The fixed service order
    // is deterministic until the global DMAC arbitration model is implemented.
    const auto transfer = [&](bool scratchpadToMain,
                              std::uint32_t& madr,
                              std::uint32_t& qwc,
                              std::uint32_t& sadr,
                              std::uint32_t& remaining,
                              bool& active) noexcept {
        for (std::size_t transferred = 0U;
             transferred < qwordBudget && active && remaining != 0U;
             ++transferred) {
            if (!mainRamAddressValid(madr)) {
                if (scratchpadToMain) failSprFromTransfer();
                else failSprToTransfer();
                return;
            }

            const std::uint32_t scratchpadAddress =
                kScratchpadFlag | (sadr & kScratchpadOffsetMask);
            const std::uint32_t sourceAddress =
                scratchpadToMain ? scratchpadAddress : madr;
            const std::uint32_t destinationAddress =
                scratchpadToMain ? madr : scratchpadAddress;

            std::uint64_t low = 0U;
            std::uint64_t high = 0U;
            if (!readQword(context, sourceAddress, low, high) ||
                !writeDmaQword(context, destinationAddress, low, high)) {
                if (scratchpadToMain) failSprFromTransfer();
                else failSprToTransfer();
                return;
            }

            madr = advanceMainRam(madr);
            sadr = advanceScratchpad(sadr);
            --remaining;
            qwc = remaining & 0x0000FFFFU;
        }

        if (active && remaining == 0U) {
            if (scratchpadToMain) completeSprFromTransfer();
            else completeSprToTransfer();
        }
    };

    if (sprFromEnabled) {
        transfer(true, sprFromMadr_, sprFromQwc_,
                 sprFromSadr_, sprFromTransferRemaining_, sprFromTransferActive_);
    }
    if (sprToEnabled) {
        transfer(false, sprToMadr_, sprToQwc_,
                 sprToSadr_, sprToTransferRemaining_, sprToTransferActive_);
    }
}

void EeDmac::startGifTransfer() noexcept {
    const std::uint32_t mode =
        (gifChcr_ & kChcrModeMask) >> kChcrModeShift;
    chainModeActive_ = mode == 1U;
    chainTagLoaded_ = false;
    chainStopAfterPayload_ = false;
    chainAdvanceTadrToMadr_ = false;
    if (chainModeActive_) {
        // Chain-mode QWC comes from each DMA tag, not the channel QWC register.
        transferRemaining_ = 0U;
        gifQwc_ = 0U;
    } else {
        transferRemaining_ = gifQwc_ == 0U
            ? kNormalTransferQwcZero
            : gifQwc_;
    }
    gifTransferActive_ = true;
}

void EeDmac::failGifTransfer() noexcept {
    status_ |= kDmacFlagBusError;
    gifChcr_ &= ~kChcrStartMask;
    gifTransferActive_ = false;
    transferRemaining_ = 0U;
    chainModeActive_ = false;
    chainTagLoaded_ = false;
    chainStopAfterPayload_ = false;
    chainAdvanceTadrToMadr_ = false;
}

void EeDmac::completeGifTransfer() noexcept {
    gifChcr_ &= ~kChcrStartMask;
    status_ |= kGifChannelInterruptMask;
    gifTransferActive_ = false;
    transferRemaining_ = 0U;
    chainModeActive_ = false;
    chainTagLoaded_ = false;
    chainStopAfterPayload_ = false;
    chainAdvanceTadrToMadr_ = false;
}

void EeDmac::service(
    void* context,
    ReadQwordCallback readQword,
    WriteGifQwordCallback writeGifQword,
    std::size_t qwordBudget) noexcept {
    if (!gifTransferActive_ || readQword == nullptr ||
        writeGifQword == nullptr || qwordBudget == 0U) {
        return;
    }
    if (!isChannelTransferEnabled(2U)) {
        return;
    }

    const std::uint32_t mode =
        (gifChcr_ & kChcrModeMask) >> kChcrModeShift;
    const bool fromEeRam = (gifChcr_ & kChcrDirectionMask) != 0U;
    if (!fromEeRam) {
        return;
    }

    const auto addAddress = [](std::uint32_t base,
                               std::uint64_t bytes,
                               std::uint32_t& result) noexcept {
        if ((base & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
            return false;
        }

        constexpr std::uint32_t kScratchpadFlag =
            hardware_data::ee::kDmaTagFields[5].mask;
        constexpr std::uint32_t kScratchpadAddressMask =
            static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) -
            kDmaQwordBytes;
        if ((base & kScratchpadFlag) != 0U) {
            // DMA SPR addresses wrap within the 16 KiB on-chip scratchpad.
            const std::uint32_t offset =
                static_cast<std::uint32_t>(base + bytes) & kScratchpadAddressMask;
            result = kScratchpadFlag | offset;
            return true;
        }

        const std::uint64_t sum = static_cast<std::uint64_t>(base) + bytes;
        if (sum > kDmaAddressMask) {
            return false;
        }
        result = static_cast<std::uint32_t>(sum);
        return true;
    };

    if (mode == 0U) {
        if (chainModeActive_) {
            chainModeActive_ = false;
            chainTagLoaded_ = false;
            chainStopAfterPayload_ = false;
            chainAdvanceTadrToMadr_ = false;
        }
        for (std::size_t transferred = 0U;
             transferred < qwordBudget && transferRemaining_ != 0U;
             ++transferred) {
            if ((gifMadr_ & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
                failGifTransfer();
                return;
            }

            std::uint64_t low = 0U;
            std::uint64_t high = 0U;
            if (!readQword(context, gifMadr_, low, high)) {
                failGifTransfer();
                return;
            }

            if (!writeGifQword(context, low, high)) {
                // Arbitration or FIFO pressure: preserve the current source QW.
                return;
            }

            std::uint32_t nextAddress = 0U;
            if (!addAddress(gifMadr_, kDmaQwordBytes, nextAddress)) {
                failGifTransfer();
                return;
            }
            gifMadr_ = nextAddress;
            --transferRemaining_;
            gifQwc_ = transferRemaining_ & 0x0000FFFFU;
        }

        if (transferRemaining_ == 0U) {
            completeGifTransfer();
        }
        return;
    }

    if (mode != 1U || !chainModeActive_) {
        // Interleave, MFIFO and undefined channel modes are not implemented.
        return;
    }

    const std::uint32_t tagQwcMask =
        hardware_data::ee::kDmaTagFields[0].mask;
    const std::uint32_t tagIdMask =
        hardware_data::ee::kDmaTagFields[2].mask;
    const std::uint32_t tagIdShift =
        hardware_data::ee::kDmaTagFields[2].shift;
    const std::uint32_t tagIrqMask =
        hardware_data::ee::kDmaTagFields[3].mask;
    const std::uint32_t tagSprMask =
        hardware_data::ee::kDmaTagFields[5].mask;
    const std::uint32_t chcrAspMask =
        hardware_data::ee::kDmaChcrFields[2].mask;
    const std::uint32_t chcrAspShift =
        hardware_data::ee::kDmaChcrFields[2].shift;
    const std::uint32_t dmacStdMask =
        hardware_data::ee::kDmacCtrlFields[4].mask;
    const std::uint32_t dmacStdShift =
        hardware_data::ee::kDmacCtrlFields[4].shift;
    const std::uint32_t gifStallDestination =
        hardware_data::ee::kDmaStallDestinationValues[2].value;

    std::size_t workDone = 0U;
    while (workDone < qwordBudget) {
        if (!chainTagLoaded_) {
            const std::uint32_t tagAddress = gifTadr_;
            if ((tagAddress & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
                failGifTransfer();
                return;
            }

            std::uint64_t tagLow = 0U;
            std::uint64_t tagHigh = 0U;
            if (!readQword(context, tagAddress, tagLow, tagHigh)) {
                failGifTransfer();
                return;
            }
            ++workDone;

            const std::uint32_t tagHeader = static_cast<std::uint32_t>(tagLow);
            const std::uint32_t tagAddressWord =
                static_cast<std::uint32_t>(tagLow >> 32U);
            const std::uint32_t tagId =
                (tagHeader & tagIdMask) >> tagIdShift;
            const std::uint32_t tagQwc = tagHeader & tagQwcMask;
            const bool tagIrq = (tagHeader & tagIrqMask) != 0U;
            std::uint32_t addressAfterTag = 0U;
            if (!addAddress(tagAddress, kDmaQwordBytes, addressAfterTag)) {
                failGifTransfer();
                return;
            }

            // DMA tag SPR is the source-selection flag. Keep it on
            // MADR so the EE bus resolves the following QWs through scratchpad.
            const std::uint32_t tagDataAddress =
                tagAddressWord & (kDmaAddressMask | tagSprMask);
            std::uint32_t selectedDataAddress = 0U;
            std::uint32_t selectedTagAddress = gifTadr_;
            std::uint32_t returnAddress = 0U;
            bool pushReturnAddress = false;
            bool popReturnAddress = false;
            bool stopForEmptyReturn = false;

            switch (tagId) {
            case 0U: // REFE: external packet, then terminate.
                selectedDataAddress = tagDataAddress;
                selectedTagAddress = addressAfterTag;
                chainStopAfterPayload_ = true;
                break;
            case 1U: // CNT: payload follows this tag; next tag follows payload.
                selectedDataAddress = addressAfterTag;
                selectedTagAddress = addressAfterTag;
                chainAdvanceTadrToMadr_ = true;
                break;
            case 2U: // NEXT: inline payload, then jump to ADDR.
                selectedDataAddress = addressAfterTag;
                selectedTagAddress = tagDataAddress;
                break;
            case 3U: // REF: external payload; continue after this tag.
                selectedDataAddress = tagDataAddress;
                selectedTagAddress = addressAfterTag;
                break;
            case 4U: { // REFS: REF with the DMAC GIF stall-address gate.
                selectedDataAddress = tagDataAddress;
                selectedTagAddress = addressAfterTag;
                const std::uint32_t stallDestination =
                    (control_ & dmacStdMask) >> dmacStdShift;
                if (stallDestination == gifStallDestination) {
                    const std::uint64_t transferEnd =
                        static_cast<std::uint64_t>(selectedDataAddress) +
                        static_cast<std::uint64_t>(tagQwc) * kDmaQwordBytes;
                    if (transferEnd > stallAddress_) {
                        // Keep TADR on the tag so a later STADR update retries it.
                        return;
                    }
                }
                break;
            }
            case 5U: { // CALL: inline payload, then branch and save its return tag.
                selectedDataAddress = addressAfterTag;
                const std::uint32_t stackDepth =
                    (gifChcr_ & chcrAspMask) >> chcrAspShift;
                if (!addAddress(
                        addressAfterTag,
                        static_cast<std::uint64_t>(tagQwc) * kDmaQwordBytes,
                        returnAddress)) {
                    failGifTransfer();
                    return;
                }
                if (stackDepth >= 2U) {
                    failGifTransfer();
                    return;
                }
                pushReturnAddress = true;
                selectedTagAddress = tagDataAddress;
                break;
            }
            case 6U: { // RET: inline payload, then resume the saved tag address.
                selectedDataAddress = addressAfterTag;
                const std::uint32_t stackDepth =
                    (gifChcr_ & chcrAspMask) >> chcrAspShift;
                if (stackDepth == 2U) {
                    selectedTagAddress = gifAsr1_;
                    gifAsr1_ = 0U;
                    popReturnAddress = true;
                } else if (stackDepth == 1U) {
                    selectedTagAddress = gifAsr0_;
                    gifAsr0_ = 0U;
                    popReturnAddress = true;
                } else {
                    selectedTagAddress = tagAddress;
                    stopForEmptyReturn = true;
                }
                break;
            }
            case 7U: // END: inline payload, then terminate without TADR increment.
                selectedDataAddress = addressAfterTag;
                selectedTagAddress = tagAddress;
                chainStopAfterPayload_ = true;
                break;
            default:
                failGifTransfer();
                return;
            }

            if ((selectedDataAddress &
                 hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
                failGifTransfer();
                return;
            }

            if (pushReturnAddress) {
                const std::uint32_t stackDepth =
                    (gifChcr_ & chcrAspMask) >> chcrAspShift;
                if (stackDepth == 0U) {
                    gifAsr0_ = returnAddress;
                } else {
                    gifAsr1_ = returnAddress;
                }
                const std::uint32_t nextDepth = stackDepth + 1U;
                gifChcr_ = (gifChcr_ & ~chcrAspMask) |
                    ((nextDepth << chcrAspShift) & chcrAspMask);
            } else if (popReturnAddress) {
                const std::uint32_t stackDepth =
                    (gifChcr_ & chcrAspMask) >> chcrAspShift;
                const std::uint32_t nextDepth = stackDepth - 1U;
                gifChcr_ = (gifChcr_ & ~chcrAspMask) |
                    ((nextDepth << chcrAspShift) & chcrAspMask);
            }

            if ((gifChcr_ & kChcrTagInterruptMask) != 0U && tagIrq) {
                chainStopAfterPayload_ = true;
            }
            if (stopForEmptyReturn) {
                chainStopAfterPayload_ = true;
            }

            gifMadr_ = selectedDataAddress;
            gifTadr_ = selectedTagAddress;
            gifChcr_ = (gifChcr_ & 0x0000FFFFU) |
                (tagHeader & 0xFFFF0000U);
            transferRemaining_ = tagQwc;
            gifQwc_ = tagQwc;
            chainTagLoaded_ = true;
        }

        if (transferRemaining_ == 0U) {
            if (chainAdvanceTadrToMadr_) {
                gifTadr_ = gifMadr_;
            }
            const bool finishChain = chainStopAfterPayload_;
            chainTagLoaded_ = false;
            chainStopAfterPayload_ = false;
            chainAdvanceTadrToMadr_ = false;
            if (finishChain) {
                completeGifTransfer();
                return;
            }
            continue;
        }

        if ((gifMadr_ & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
            failGifTransfer();
            return;
        }

        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        if (!readQword(context, gifMadr_, low, high)) {
            failGifTransfer();
            return;
        }
        if (!writeGifQword(context, low, high)) {
            // Path arbitration or FIFO pressure: retry this exact source QW.
            return;
        }

        std::uint32_t nextAddress = 0U;
        if (!addAddress(gifMadr_, kDmaQwordBytes, nextAddress)) {
            failGifTransfer();
            return;
        }
        gifMadr_ = nextAddress;
        --transferRemaining_;
        gifQwc_ = transferRemaining_ & 0x0000FFFFU;
        ++workDone;

        if (transferRemaining_ == 0U) {
            if (chainAdvanceTadrToMadr_) {
                gifTadr_ = gifMadr_;
            }
            const bool finishChain = chainStopAfterPayload_;
            chainTagLoaded_ = false;
            chainStopAfterPayload_ = false;
            chainAdvanceTadrToMadr_ = false;
            if (finishChain) {
                completeGifTransfer();
                return;
            }
        }
    }
}

void EeDmac::serviceVif1Readback(
    void* context,
    IsVif1QwordAvailableCallback isVif1QwordAvailable,
    ReadVif1QwordCallback readVif1Qword,
    WriteDmaQwordCallback writeDmaQword,
    std::size_t qwordBudget) noexcept {
    if (!vif1TransferActive_ || isVif1QwordAvailable == nullptr ||
        readVif1Qword == nullptr || writeDmaQword == nullptr ||
        qwordBudget == 0U) {
        return;
    }
    if (!isChannelTransferEnabled(1U)) {
        return;
    }

    const std::uint32_t mode =
        (vif1Chcr_ & kChcrModeMask) >> kChcrModeShift;
    const bool fromVif1ToEe =
        (vif1Chcr_ & kChcrDirectionMask) == 0U;
    if (!fromVif1ToEe || (mode != 0U && mode != 1U)) {
        return;
    }
    const bool destinationChain = mode == 1U;

    const auto addAddress = [](std::uint32_t base,
                               std::uint32_t& result) noexcept {
        if ((base & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
            return false;
        }
        constexpr std::uint32_t kScratchpadOffsetMask =
            static_cast<std::uint32_t>(hardware_data::memory::kScratchpadBytes) - 16U;
        if ((base & kDmaScratchpadFlag) != 0U) {
            const std::uint32_t offset =
                (base + kDmaQwordBytes) & kScratchpadOffsetMask;
            result = kDmaScratchpadFlag | offset;
            return true;
        }
        const std::uint64_t next =
            static_cast<std::uint64_t>(base) + kDmaQwordBytes;
        if (next > kDmaAddressMask) {
            return false;
        }
        result = static_cast<std::uint32_t>(next);
        return true;
    };

    const std::uint32_t tagQwcMask = hardware_data::ee::kDmaTagFields[0].mask;
    const std::uint32_t tagIdMask = hardware_data::ee::kDmaTagFields[2].mask;
    const std::uint32_t tagIdShift = hardware_data::ee::kDmaTagFields[2].shift;
    const std::uint32_t tagIrqMask = hardware_data::ee::kDmaTagFields[3].mask;
    const std::uint32_t tagAddressMask =
        hardware_data::ee::kDmaTagFields[4].mask;
    const std::uint32_t tagSprMask =
        hardware_data::ee::kDmaTagFields[5].mask;

    std::size_t workDone = 0U;
    while (workDone < qwordBudget && vif1TransferActive_) {
        if (destinationChain && !vif1DestinationTagLoaded_) {
            // In destination-chain mode the VIF1 peripheral supplies the
            // descriptor QW. TADR is not a source-chain tag-list pointer.
            if (!isVif1QwordAvailable(context)) {
                return;
            }

            std::uint64_t tagLow = 0U;
            std::uint64_t tagHigh = 0U;
            if (!readVif1Qword(context, tagLow, tagHigh)) {
                return;
            }
            (void)tagHigh;
            ++workDone;

            const std::uint32_t tagHeader =
                static_cast<std::uint32_t>(tagLow);
            const std::uint32_t tagId =
                (tagHeader & tagIdMask) >> tagIdShift;
            const std::uint32_t tagQwc = tagHeader & tagQwcMask;
            const bool tagIrq = (tagHeader & tagIrqMask) != 0U;

            // PS2 destination chains define CNT, CNTS and END. Source-chain
            // IDs such as NEXT/CALL/RET have no meaning in this direction.
            if (tagId != 0U && tagId != 1U && tagId != 7U) {
                failVif1Transfer();
                return;
            }

            const std::uint32_t tagAddress =
                static_cast<std::uint32_t>(tagLow >> 32U);
            vif1Madr_ = tagAddress & (tagAddressMask | tagSprMask);
            vif1TransferRemaining_ = tagQwc;
            vif1Qwc_ = tagQwc;
            vif1Chcr_ = (vif1Chcr_ & 0x0000FFFFU) |
                (tagHeader & 0xFFFF0000U);
            vif1DestinationTagLoaded_ = true;
            vif1DestinationStopAfterPayload_ =
                tagId == 7U ||
                (((vif1Chcr_ & kChcrTagInterruptMask) != 0U) && tagIrq);

            if (vif1TransferRemaining_ == 0U) {
                const bool finish = vif1DestinationStopAfterPayload_;
                vif1DestinationTagLoaded_ = false;
                vif1DestinationStopAfterPayload_ = false;
                if (finish) {
                    completeVif1Transfer();
                    return;
                }
                continue;
            }
        }

        if (!destinationChain && vif1TransferRemaining_ == 0U) {
            completeVif1Transfer();
            return;
        }

        if (destinationChain && vif1TransferRemaining_ == 0U) {
            const bool finish = vif1DestinationStopAfterPayload_;
            vif1DestinationTagLoaded_ = false;
            vif1DestinationStopAfterPayload_ = false;
            if (finish) {
                completeVif1Transfer();
                return;
            }
            continue;
        }

        // An empty peripheral FIFO stalls D1 without consuming QWC or
        // turning a not-yet-ready GS/VIF1 source into a bus error.
        if (!isVif1QwordAvailable(context)) {
            return;
        }
        if (!isValidVif1DestinationQword(vif1Madr_)) {
            // Validate before popping the payload so an invalid destination
            // does not destroy a source QW that remains in the peripheral.
            failVif1Transfer();
            return;
        }

        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        if (!readVif1Qword(context, low, high)) {
            return;
        }
        if (!writeDmaQword(context, vif1Madr_, low, high)) {
            failVif1Transfer();
            return;
        }

        std::uint32_t nextAddress = 0U;
        if (!addAddress(vif1Madr_, nextAddress)) {
            failVif1Transfer();
            return;
        }
        vif1Madr_ = nextAddress;
        --vif1TransferRemaining_;
        vif1Qwc_ = vif1TransferRemaining_ & 0x0000FFFFU;
        ++workDone;

        if (!destinationChain && vif1TransferRemaining_ == 0U) {
            completeVif1Transfer();
            return;
        }
        if (destinationChain && vif1TransferRemaining_ == 0U) {
            const bool finish = vif1DestinationStopAfterPayload_;
            vif1DestinationTagLoaded_ = false;
            vif1DestinationStopAfterPayload_ = false;
            if (finish) {
                completeVif1Transfer();
                return;
            }
        }
    }

    if (!destinationChain && vif1TransferRemaining_ == 0U) {
        completeVif1Transfer();
    }
}

} // namespace droidsx2::core::ps2
