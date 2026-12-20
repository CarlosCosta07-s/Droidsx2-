#include "droidsx2/core/ps2/iop_sif.hpp"

namespace droidsx2::core::ps2 {


std::size_t IopSif::WordFifo::write(const std::uint32_t* words,
                                    std::size_t count) noexcept {
    if (words == nullptr || count == 0U) return 0U;
    const std::size_t transferCount = count < free() ? count : free();
    for (std::size_t i = 0U; i < transferCount; ++i) {
        words_[writePosition_] = words[i];
        ++writePosition_;
        if (writePosition_ == kFifoWordCapacity) writePosition_ = 0U;
    }
    size_ += transferCount;
    return transferCount;
}

std::size_t IopSif::WordFifo::read(std::uint32_t* words,
                                   std::size_t count) noexcept {
    if (words == nullptr || count == 0U) return 0U;
    const std::size_t transferCount = count < size_ ? count : size_;
    for (std::size_t i = 0U; i < transferCount; ++i) {
        words[i] = words_[readPosition_];
        ++readPosition_;
        if (readPosition_ == kFifoWordCapacity) readPosition_ = 0U;
    }
    size_ -= transferCount;
    return transferCount;
}

void IopSif::WordFifo::reset() noexcept {
    readPosition_ = 0U;
    writePosition_ = 0U;
    size_ = 0U;
}

std::size_t IopSif::pushSif0FromIop(const std::uint32_t* words,
                                    std::size_t count) noexcept {
    if (words == nullptr || count == 0U) return 0U;
    const std::size_t written = sif0Fifo_.write(words, count);
    for (std::size_t i = 0U; i < written; ++i) {
        sif0PendingQuadword_[sif0PendingWordCount_++] = words[i];
        if (sif0PendingWordCount_ == 4U) {
            sif0LastCompleteQuadword_ = sif0PendingQuadword_;
            sif0PendingWordCount_ = 0U;
            sif0HasCompleteQuadword_ = true;
        }
    }
    return written;
}

std::size_t IopSif::popSif0ForEe(std::uint32_t* words,
                                 std::size_t count) noexcept {
    return sif0Fifo_.read(words, count);
}

std::size_t IopSif::pushSif1FromEe(const std::uint32_t* words,
                                   std::size_t count) noexcept {
    return sif1Fifo_.write(words, count);
}

std::size_t IopSif::popSif1ForIop(std::uint32_t* words,
                                  std::size_t count) noexcept {
    return sif1Fifo_.read(words, count);
}

std::size_t IopSif::pushSif2FromIop(const std::uint32_t* words,
                                    std::size_t count) noexcept {
    return sif2Fifo_.write(words, count);
}
std::size_t IopSif::popSif2ForEe(std::uint32_t* words,
                                 std::size_t count) noexcept {
    return sif2Fifo_.read(words, count);
}
std::size_t IopSif::pushSif2FromEe(const std::uint32_t* words,
                                   std::size_t count) noexcept {
    return sif2Fifo_.write(words, count);
}
std::size_t IopSif::popSif2ForIop(std::uint32_t* words,
                                  std::size_t count) noexcept {
    return sif2Fifo_.read(words, count);
}
std::size_t IopSif::sif0WordsAvailable() const noexcept {
    return sif0Fifo_.available();
}

std::size_t IopSif::sif0WordsFree() const noexcept {
    return sif0Fifo_.free();
}
std::size_t IopSif::sif0PaddingWordsNeeded() const noexcept {
    return sif0PendingWordCount_ == 0U ? 0U : 4U - sif0PendingWordCount_;
}
bool IopSif::appendSif0PaddingFromLastQuadword(std::size_t missingWords) noexcept {
    if (missingWords == 0U) return true;
    if (missingWords > 3U || !sif0HasCompleteQuadword_ ||
        missingWords != sif0PaddingWordsNeeded() ||
        sif0Fifo_.free() < missingWords) return false;
    for (std::size_t i = 0U; i < missingWords; ++i) {
        const std::uint32_t word = sif0LastCompleteQuadword_[4U - missingWords + i];
        if (sif0Fifo_.write(&word, 1U) != 1U) return false;
        sif0PendingQuadword_[sif0PendingWordCount_++] = word;
    }
    if (sif0PendingWordCount_ == 4U) {
        sif0LastCompleteQuadword_ = sif0PendingQuadword_;
        sif0PendingWordCount_ = 0U;
        sif0HasCompleteQuadword_ = true;
    }
    return true;
}

std::size_t IopSif::sif1WordsAvailable() const noexcept {
    return sif1Fifo_.available();
}

std::size_t IopSif::sif1WordsFree() const noexcept {
    return sif1Fifo_.free();
}
std::size_t IopSif::sif2WordsAvailable() const noexcept {
    return sif2Fifo_.available();
}
std::size_t IopSif::sif2WordsFree() const noexcept {
    return sif2Fifo_.free();
}

void IopSif::setControlBits(std::uint32_t mask) noexcept {
    control_ |= mask & kControlStoredMask;
}

void IopSif::clearControlBits(std::uint32_t mask) noexcept {
    control_ &= ~(mask & kControlStoredMask);
}

void IopSif::reset() noexcept {
    sif0Fifo_.reset();
    sif1Fifo_.reset();
    sif2Fifo_.reset();
    sif0LastCompleteQuadword_.fill(0U);
    sif0PendingQuadword_.fill(0U);
    sif0PendingWordCount_ = 0U;
    sif0HasCompleteQuadword_ = false;
    mscom_ = 0U;
    smcom_ = 0U;
    msflag_ = 0U;
    smflag_ = 0U;
    control_ = 0U;
    bd6_ = 0U;
}

bool IopSif::decode(std::uint32_t address, std::uint32_t base,
                    std::uint8_t width, Register& reg) noexcept {
    if (width != 4U || address < base) return false;
    const std::uint32_t offset = address - base;
    switch (offset) {
    case kMscomOffset: reg = Register::Mscom; return true;
    case kSmcomOffset: reg = Register::Smcom; return true;
    case kMsflagOffset: reg = Register::Msflag; return true;
    case kSmflagOffset: reg = Register::Smflag; return true;
    case kControlOffset: reg = Register::Control; return true;
    case kBd6Offset: reg = Register::Bd6; return true;
    default: return false;
    }
}

std::uint32_t IopSif::read(Register reg) const noexcept {
    switch (reg) {
    case Register::Mscom: return mscom_;
    case Register::Smcom: return smcom_;
    case Register::Msflag: return msflag_;
    case Register::Smflag: return smflag_;
    case Register::Control: return control_;
    case Register::Bd6: return bd6_;
    }
    return 0U;
}

bool IopSif::readEeRegister(std::uint32_t physicalAddress,
                            std::uint8_t width,
                            std::uint64_t& value) const noexcept {
    Register reg{};
    if (!decode(physicalAddress, kEeRegisterBase, width, reg)) return false;
    value = read(reg);
    if (reg == Register::Control) {
        value = (control_ | kControlReadbackOnesMask |
                 kControlMsClockMask);
    }
    return true;
}

bool IopSif::writeEeRegister(std::uint32_t physicalAddress,
                             std::uint8_t width,
                             std::uint64_t value) noexcept {
    Register reg{};
    if (!decode(physicalAddress, kEeRegisterBase, width, reg)) return false;
    const std::uint32_t word = static_cast<std::uint32_t>(value);
    switch (reg) {
    case Register::Mscom:
        mscom_ = word;
        return true;
    case Register::Smcom:
        return false; // SMCOM is the IOP-owned communication mailbox.
    case Register::Msflag:
        msflag_ |= word; // EE raises bits; IOP acknowledges them.
        return true;
    case Register::Smflag:
        smflag_ &= ~word; // EE acknowledges bits raised by the IOP.
        return true;
    case Register::Control:
        control_ = word & kControlStoredMask;
        return true;
    case Register::Bd6:
        bd6_ = word; // Opaque state only; no inferred side effects.
        return true;
    }
    return false;
}

bool IopSif::readIopRegister(std::uint32_t physicalAddress,
                             std::uint8_t width,
                             std::uint64_t& value) const noexcept {
    Register reg{};
    if (!decode(physicalAddress, kIopRegisterBase, width, reg)) return false;
    value = read(reg);
    if (reg == Register::Control) {
        value = (control_ & ~kControlMsClockMask) |
                kControlReadbackOnesMask;
    }
    return true;
}

bool IopSif::writeIopRegister(std::uint32_t physicalAddress,
                              std::uint8_t width,
                              std::uint64_t value) noexcept {
    Register reg{};
    if (!decode(physicalAddress, kIopRegisterBase, width, reg)) return false;
    const std::uint32_t word = static_cast<std::uint32_t>(value);
    switch (reg) {
    case Register::Mscom:
        return false; // MSCOM is the EE-owned communication mailbox.
    case Register::Smcom:
        smcom_ = word;
        return true;
    case Register::Msflag:
        msflag_ &= ~word; // IOP acknowledges bits raised by the EE.
        return true;
    case Register::Smflag:
        smflag_ |= word; // IOP raises bits for the EE.
        return true;
    case Register::Control:
        control_ = word & kControlStoredMask;
        return true;
    case Register::Bd6:
        bd6_ = word; // Opaque state only; no inferred side effects.
        return true;
    }
    return false;
}

} // namespace droidsx2::core::ps2
