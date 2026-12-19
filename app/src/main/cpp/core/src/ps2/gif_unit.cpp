#include "droidsx2/core/ps2/gif_unit.hpp"

#include <algorithm>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kControlReset = hardware_data::gif::kCtrlResetMask;
constexpr std::uint32_t kControlPause = hardware_data::gif::kCtrlPauseMask;
constexpr std::uint32_t kModeMaskPath3 = hardware_data::gif::kModeMaskPath3Mask;
constexpr std::uint32_t kModeIntermittent = hardware_data::gif::kModeIntermittentMask;
constexpr std::uint8_t kGifRegisterAd = hardware_data::gs::kGifAdRegisterId;

constexpr std::uint32_t widthMask(std::uint8_t width) noexcept {
    return width == 4U ? 0xFFFFFFFFU :
           width == 2U ? 0x0000FFFFU :
           width == 1U ? 0x000000FFU : 0U;
}
} // namespace

void GifUnit::reset() noexcept {
    fifo_.fill({});
    fifoRead_ = 0U;
    fifoWrite_ = 0U;
    fifoCount_ = 0U;

    control_ = 0U;
    mode_ = 0U;
    tag0_ = 0U;
    tag1_ = 0U;
    tag2_ = 0U;
    tag3_ = 0U;
    path3Count_ = 0U;
    path3Tag_ = 0U;

    path2Format_ = Path2Format::Idle;
    registerDescriptors_ = 0U;
    loopsRemaining_ = 0U;
    valuesRemaining_ = 0U;
    qwordsRemaining_ = 0U;
    registerCount_ = 0U;
    registerIndex_ = 0U;
    tagEndOfPacket_ = false;
    path2Active_ = false;
    path3Active_ = false;
    activePath_ = PathOwner::None;
    fifoPath_ = PathOwner::None;

    busDirectionToEe_ = false;
    operationHeld_ = false;

    processedQwords_ = 0U;
    adWriteCount_ = 0U;
    lastAdValue_ = 0U;
    lastAdRegister_ = 0xFFU;
}

std::uint32_t GifUnit::statusRegister() const noexcept {
    const auto& fields = hardware_data::gif::kStatusFields;
    std::uint32_t value = 0U;
    if ((mode_ & kModeMaskPath3) != 0U) value |= fields[0].mask;
    if ((mode_ & kModeIntermittent) != 0U) value |= fields[2].mask;
    if (paused()) value |= fields[3].mask;
    if (fifoCount_ != 0U) value |= fields[6].mask;
    if (operationHeld_) value |= fields[8].mask;
    const PathOwner selectedPath =
        activePath_ != PathOwner::None ? activePath_ : fifoPath_;
    if (selectedPath != PathOwner::None) {
        value |= static_cast<std::uint32_t>(selectedPath) << fields[9].shift;
    }
    if (busDirectionToEe_) value |= fields[10].mask;
    value |= (static_cast<std::uint32_t>(fifoCount_) << fields[11].shift) &
             fields[11].mask;
    return value;
}

std::uint32_t GifUnit::registerValue(std::uint32_t registerOffset) const noexcept {
    switch (registerOffset) {
    case kRegisterControl: return control_;
    case kRegisterMode: return mode_;
    case kRegisterStatus: return statusRegister();
    case kRegisterTag0: return tag0_;
    case kRegisterTag1: return tag1_;
    case kRegisterTag2: return tag2_;
    case kRegisterTag3: return tag3_;
    case kRegisterCount:
        return (loopsRemaining_ & 0x7FFFU) |
               ((static_cast<std::uint32_t>(registerIndex_) & 0x0FU) << 16U);
    case kRegisterPath3Count: return path3Count_;
    case kRegisterPath3Tag: return path3Tag_;
    default: return 0U;
    }
}

bool GifUnit::readRegister(
    std::uint32_t offset,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if ((width != 1U && width != 2U && width != 4U) ||
        offset >= 0x100U) {
        return false;
    }

    const std::uint32_t base = offset & ~0x0FU;
    const std::uint32_t lane = offset & 0x03U;
    if ((offset & 0x0CU) != 0U || lane + width > 4U) {
        return false;
    }

    const std::uint32_t raw = registerValue(base);
    const std::uint32_t shifted = raw >> (lane * 8U);
    value = static_cast<std::uint64_t>(shifted & widthMask(width));
    return true;
}

bool GifUnit::mergeRegisterWrite(
    std::uint32_t registerOffset,
    std::uint8_t lane,
    std::uint8_t width,
    std::uint32_t value) noexcept {
    const std::uint32_t mask = widthMask(width) << (lane * 8U);
    const std::uint32_t shifted = value << (lane * 8U);
    switch (registerOffset) {
    case kRegisterControl: {
        const std::uint32_t merged = (control_ & ~mask) | (shifted & mask);
        if ((merged & kControlReset) != 0U) {
            reset();
        } else {
            control_ = merged & kControlPause;
        }
        return true;
    }
    case kRegisterMode: {
        const std::uint32_t merged = (mode_ & ~mask) | (shifted & mask);
        mode_ = merged & (kModeMaskPath3 | kModeIntermittent);
        return true;
    }
    case kRegisterTag0: tag0_ = (tag0_ & ~mask) | (shifted & mask); return true;
    case kRegisterTag1: tag1_ = (tag1_ & ~mask) | (shifted & mask); return true;
    case kRegisterTag2: tag2_ = (tag2_ & ~mask) | (shifted & mask); return true;
    case kRegisterTag3: tag3_ = (tag3_ & ~mask) | (shifted & mask); return true;
    case kRegisterCount: return true; // Hardware-maintained counter.
    case kRegisterPath3Count: path3Count_ = (path3Count_ & ~mask) | (shifted & mask); return true;
    case kRegisterPath3Tag: path3Tag_ = (path3Tag_ & ~mask) | (shifted & mask); return true;
    default: return false;
    }
}

bool GifUnit::writeRegister(
    std::uint32_t offset,
    std::uint8_t width,
    std::uint64_t value,
    void* callbackContext,
    AdWriteCallback callback,
    ImageWriteCallback imageCallback) noexcept {
    if ((width != 1U && width != 2U && width != 4U) ||
        offset >= 0x100U) {
        return false;
    }

    const std::uint32_t base = offset & ~0x0FU;
    const std::uint32_t lane = offset & 0x03U;
    if ((offset & 0x0CU) != 0U || lane + width > 4U) {
        return false;
    }

    const std::uint32_t previousControl = control_;
    if (!mergeRegisterWrite(base, static_cast<std::uint8_t>(lane),
                            width, static_cast<std::uint32_t>(value))) {
        return false;
    }

    if (base == kRegisterControl &&
        (previousControl & kControlPause) != 0U && !paused()) {
        drainFifo(callbackContext, callback, imageCallback);
    }
    return true;
}

bool GifUnit::writePath2Qword(
    std::uint64_t low,
    std::uint64_t high,
    void* callbackContext,
    AdWriteCallback callback,
    ImageWriteCallback imageCallback) noexcept {
    return writePathQword(
        PathOwner::Path2, low, high, callbackContext, callback, imageCallback);
}

bool GifUnit::writePath3Qword(
    std::uint64_t low,
    std::uint64_t high,
    void* callbackContext,
    AdWriteCallback callback,
    ImageWriteCallback imageCallback) noexcept {
    return writePathQword(
        PathOwner::Path3, low, high, callbackContext, callback, imageCallback);
}

bool GifUnit::writePathQword(
    PathOwner path,
    std::uint64_t low,
    std::uint64_t high,
    void* callbackContext,
    AdWriteCallback callback,
    ImageWriteCallback imageCallback) noexcept {
    if (busDirectionToEe_ || fifoCount_ >= kFifoCapacityQwords ||
        (activePath_ != PathOwner::None && activePath_ != path) ||
        (fifoPath_ != PathOwner::None && fifoPath_ != path)) {
        return false;
    }

    if (fifoPath_ == PathOwner::None) {
        fifoPath_ = path;
    }
    fifo_[fifoWrite_] = Qword{low, high};
    fifoWrite_ = (fifoWrite_ + 1U) % kFifoCapacityQwords;
    ++fifoCount_;
    drainFifo(callbackContext, callback, imageCallback);
    return true;
}

void GifUnit::setBusDirectionToEe(bool enabled) noexcept {
    busDirectionToEe_ = enabled;
    operationHeld_ = enabled;
}

void GifUnit::drainFifo(
    void* callbackContext,
    AdWriteCallback callback,
    ImageWriteCallback imageCallback) noexcept {
    if (paused() || busDirectionToEe_) {
        return;
    }

    while (fifoCount_ != 0U) {
        if (activePath_ == PathOwner::None) {
            activePath_ = fifoPath_;
        }
        const Qword qword = fifo_[fifoRead_];
        fifo_[fifoRead_] = {};
        fifoRead_ = (fifoRead_ + 1U) % kFifoCapacityQwords;
        --fifoCount_;
        consumeQword(qword, callbackContext, callback, imageCallback);
    }
    if (fifoCount_ == 0U && activePath_ == PathOwner::None) {
        fifoPath_ = PathOwner::None;
    }
}

void GifUnit::beginTag(const Qword& qword) noexcept {
    tag0_ = static_cast<std::uint32_t>(qword.low);
    tag1_ = static_cast<std::uint32_t>(qword.low >> 32U);
    tag2_ = static_cast<std::uint32_t>(qword.high);
    tag3_ = static_cast<std::uint32_t>(qword.high >> 32U);

    const std::uint32_t nloop = static_cast<std::uint32_t>(
        (qword.low >> hardware_data::gif::kTagNloopShift) &
        hardware_data::gif::kTagNloopMask);
    tagEndOfPacket_ = ((qword.low >> hardware_data::gif::kTagEopShift) & 1U) != 0U;
    const std::uint32_t format = static_cast<std::uint32_t>(
        (qword.low >> hardware_data::gif::kTagFormatShift) &
        hardware_data::gif::kTagFormatMask);
    const std::uint32_t nregField = static_cast<std::uint32_t>(
        (qword.low >> hardware_data::gif::kTagNregShift) &
        hardware_data::gif::kTagNregMask);

    registerCount_ = static_cast<std::uint8_t>(nregField == 0U ? 16U : nregField);
    registerDescriptors_ = qword.high;
    registerIndex_ = 0U;
    loopsRemaining_ = nloop;
    valuesRemaining_ = nloop * static_cast<std::uint32_t>(registerCount_);
    qwordsRemaining_ = 0U;

    switch (format) {
    case 0U:
        path2Format_ = Path2Format::Packed;
        qwordsRemaining_ = valuesRemaining_;
        break;
    case 1U:
        path2Format_ = Path2Format::RegList;
        qwordsRemaining_ = (valuesRemaining_ + 1U) / 2U;
        break;
    case 2U:
    case 3U:
        path2Format_ = Path2Format::Image;
        qwordsRemaining_ = nloop;
        valuesRemaining_ = 0U;
        break;
    default:
        path2Format_ = Path2Format::Idle;
        break;
    }

    path2Active_ = activePath_ == PathOwner::Path2;
    path3Active_ = activePath_ == PathOwner::Path3;
    if (qwordsRemaining_ == 0U) {
        finishTag();
    }
}

void GifUnit::finishTag() noexcept {
    path2Format_ = Path2Format::Idle;
    valuesRemaining_ = 0U;
    qwordsRemaining_ = 0U;
    registerIndex_ = 0U;
    loopsRemaining_ = 0U;
    if (tagEndOfPacket_) {
        path2Active_ = false;
        path3Active_ = false;
        activePath_ = PathOwner::None;
    } else {
        path2Active_ = activePath_ == PathOwner::Path2;
        path3Active_ = activePath_ == PathOwner::Path3;
    }
}

void GifUnit::consumePackedQword(
    const Qword& qword,
    void* callbackContext,
    AdWriteCallback callback) noexcept {
    const std::uint8_t descriptor = static_cast<std::uint8_t>(
        (registerDescriptors_ >> (static_cast<std::uint32_t>(registerIndex_) * 4U)) & 0x0FU);

    if (descriptor == kGifRegisterAd) {
        const std::uint8_t gsRegister = static_cast<std::uint8_t>(qword.high & 0xFFU);
        lastAdRegister_ = gsRegister;
        lastAdValue_ = qword.low;
        ++adWriteCount_;
        if (callback != nullptr) {
            callback(callbackContext, gsRegister, qword.low);
        }
    }

    if (valuesRemaining_ != 0U) {
        --valuesRemaining_;
    }
    ++registerIndex_;
    if (registerIndex_ >= registerCount_) {
        registerIndex_ = 0U;
        if (loopsRemaining_ != 0U) {
            --loopsRemaining_;
        }
    }
    if (qwordsRemaining_ != 0U) {
        --qwordsRemaining_;
    }
    if (qwordsRemaining_ == 0U) {
        finishTag();
    }
}

void GifUnit::consumeRegListQword(
    const Qword& qword,
    void* callbackContext,
    AdWriteCallback callback) noexcept {
    const std::uint64_t values[2] = {qword.low, qword.high};
    for (std::uint8_t half = 0U; half < 2U && valuesRemaining_ != 0U; ++half) {
        const std::uint8_t descriptor = static_cast<std::uint8_t>(
            (registerDescriptors_ >>
             (static_cast<std::uint32_t>(registerIndex_) * 4U)) & 0x0FU);

        // REGLIST sends one 64-bit value directly to its selected GS register.
        // A+D is a PACKED-only 128-bit descriptor; reserved and NOP slots
        // consume their position without issuing a register write.
        if (descriptor < hardware_data::gif::kDescriptorAd &&
            descriptor != hardware_data::gif::kDescriptorReserved &&
            callback != nullptr) {
            callback(callbackContext, descriptor, values[half]);
        }

        ++registerIndex_;
        --valuesRemaining_;
        if (registerIndex_ >= registerCount_) {
            registerIndex_ = 0U;
            if (loopsRemaining_ != 0U) {
                --loopsRemaining_;
            }
        }
    }

    if (qwordsRemaining_ != 0U) {
        --qwordsRemaining_;
    }
    if (qwordsRemaining_ == 0U) {
        finishTag();
    }
}

void GifUnit::consumeQword(
    const Qword& qword,
    void* callbackContext,
    AdWriteCallback callback,
    ImageWriteCallback imageCallback) noexcept {
    ++processedQwords_;
    if (path2Format_ == Path2Format::Idle) {
        beginTag(qword);
        return;
    }

    switch (path2Format_) {
    case Path2Format::Packed:
        consumePackedQword(qword, callbackContext, callback);
        break;
    case Path2Format::RegList:
        consumeRegListQword(qword, callbackContext, callback);
        break;
    case Path2Format::Image:
        if (imageCallback != nullptr) {
            imageCallback(callbackContext, qword.low, qword.high);
        }
        if (qwordsRemaining_ != 0U) {
            --qwordsRemaining_;
        }
        if (qwordsRemaining_ == 0U) {
            finishTag();
        }
        break;
    case Path2Format::Idle:
        beginTag(qword);
        break;
    }
}

} // namespace droidsx2::core::ps2
