#include "droidsx2/core/ps2/ee_dmac.hpp"

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kChcrModeShift =
    hardware_data::ee::kDmaChcrFields[1].shift;
constexpr std::uint32_t kDmacFlagBusError =
    hardware_data::ee::kDmacStatusFields[3].mask;
constexpr std::uint32_t kDmacInterruptFlagMask =
    hardware_data::ee::kDmacStatusFields[0].mask;
constexpr std::uint32_t kDmacInterruptMaskShift =
    hardware_data::ee::kDmacStatusFields[4].shift;
constexpr std::uint32_t kDmaAddressMask =
    hardware_data::ee::kDmaTagFields[4].mask &
    ~hardware_data::ee::kDmaQwordAlignmentMask;
constexpr std::uint32_t kDmaQwordBytes =
    hardware_data::ee::kDmaQwordBytes;
constexpr std::uint32_t kNormalTransferQwcZero =
    hardware_data::ee::kDmacNormalZeroQwcTransferCount;
} // namespace

void EeDmac::reset() noexcept {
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
    if (address >= kGifChcr && address <= kGifAsr1) {
        if (gifTransferActive_ && address != kGifChcr) {
            return true;
        }
        switch (address) {
        case kGifChcr:
            if (gifTransferActive_) {
                // The active channel does not accept a new parameter block.
                if ((value & kChcrStartMask) == 0U) {
                    gifChcr_ = value;
                    gifTransferActive_ = false;
                    transferRemaining_ = 0U;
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

void EeDmac::startGifTransfer() noexcept {
    transferRemaining_ = gifQwc_ == 0U ? kNormalTransferQwcZero : gifQwc_;
    gifTransferActive_ = true;
}

void EeDmac::failGifTransfer() noexcept {
    status_ |= kDmacFlagBusError;
    gifChcr_ &= ~kChcrStartMask;
    gifTransferActive_ = false;
    transferRemaining_ = 0U;
}

void EeDmac::completeGifTransfer() noexcept {
    gifChcr_ &= ~kChcrStartMask;
    status_ |= kGifChannelInterruptMask;
    gifTransferActive_ = false;
    transferRemaining_ = 0U;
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
    if ((control_ & kDmaEnableMask) == 0U ||
        (enableRead_ & kMasterDisableMask) != 0U) {
        return;
    }

    const std::uint32_t mode =
        (gifChcr_ & kChcrModeMask) >> kChcrModeShift;
    const bool fromEeRam = (gifChcr_ & kChcrDirectionMask) != 0U;
    if (mode != 0U || !fromEeRam) {
        // Chained and reverse-direction transfers are handled by later stages.
        return;
    }

    for (std::size_t transferred = 0U;
         transferred < qwordBudget && transferRemaining_ != 0U;
         ++transferred) {
        if ((gifMadr_ & 0x0FU) != 0U) {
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
            // Path arbitration or GIF FIFO pressure: leave the QW in EE RAM
            // and retry it on the next service opportunity.
            return;
        }

        gifMadr_ += kDmaQwordBytes;
        --transferRemaining_;
        gifQwc_ = transferRemaining_ & 0x0000FFFFU;
    }

    if (transferRemaining_ == 0U) {
        completeGifTransfer();
    }
}

} // namespace droidsx2::core::ps2
