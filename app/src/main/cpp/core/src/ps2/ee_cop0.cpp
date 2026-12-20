#include "droidsx2/core/ps2/ee_cop0.hpp"

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kEntryLoGlobal = 1U;
constexpr std::uint32_t kEntryHiAsidMask = 0xFFU;
constexpr std::uint32_t kEntryHiReadMask = 0xFFFFE0FFU;
constexpr std::uint32_t kEntryLo0ReadMask = ~0xFC000001U;
constexpr std::uint32_t kEntryLo1ReadMask = ~0x7C000001U;
constexpr std::uint32_t kWiredMask = 0x3FU;
constexpr std::uint32_t kLastTlbIndex = EeTlb::kEntryCount - 1U;
constexpr std::uint32_t kCauseExceptionCodeMask = 0x0000007CU;
constexpr std::uint32_t kCauseBranchDelayMask = EeCop0::kCauseBranchDelay;
constexpr std::uint32_t kContextBadVpnMask = 0xFF80000FU;
constexpr std::uint32_t kContextBadVpnValueMask = 0x007FFFF0U;
constexpr std::uint32_t kEntryHiVpn2Mask = 0xFFFFE000U;
constexpr std::uint32_t kEntryHiAsidAndLowMask = 0x00001FFFU;
constexpr std::uint32_t kGeneralExceptionOffset = 0x180U;
constexpr std::uint32_t kInterruptExceptionOffset = 0x200U;
constexpr std::uint32_t kTlbRefillOffset = 0x000U;
constexpr std::uint32_t kNormalExceptionBase = 0x80000000U;
constexpr std::uint32_t kBootstrapExceptionBase = 0xBFC00200U;
}

void EeCop0::reset() noexcept {
    registers_.fill(0U);
    registers_[Random] = kLastTlbIndex;
    registers_[Wired] = 0U;
    registers_[Status] = 0x70400004U;
    registers_[Config] = 0x00000440U;
    registers_[Prid] = kEeProcessorId;
    tlb_.reset();
}

std::uint32_t EeCop0::readRegister(std::uint8_t index) const noexcept {
    if (index >= kRegisterCount) {
        return 0U;
    }
    return registers_[index];
}

bool EeCop0::writeRegister(std::uint8_t index, std::uint32_t value) noexcept {
    if (index >= kRegisterCount || index == Random || index == Prid) {
        return false;
    }

    switch (index) {
    case Index:
        registers_[Index] = (value & kTlbIndexMask) | (value & kIndexProbeFailure);
        return true;
    case Wired: {
        const std::uint32_t wired = value & kWiredMask;
        registers_[Wired] = wired > kLastTlbIndex ? kLastTlbIndex : wired;
        registers_[Random] = kLastTlbIndex;
        return true;
    }
    case PageMask:
        registers_[PageMask] = value & kPageMaskRegisterMask;
        return true;
    default:
        registers_[index] = value;
        return true;
    }
}

bool EeCop0::tlbRead() noexcept {
    const std::uint32_t index = registers_[Index] & kTlbIndexMask;
    if (index >= EeTlb::kEntryCount) {
        return false;
    }

    EeTlbEntry entry{};
    if (!tlb_.readIndexed(index, entry)) {
        return false;
    }

    const std::uint32_t pageMask = entry.pageMask & kPageMaskRegisterMask;
    const std::uint32_t global =
        ((entry.entryLo0 & kEntryLoGlobal) != 0U &&
         (entry.entryLo1 & kEntryLoGlobal) != 0U) ? kEntryLoGlobal : 0U;

    registers_[PageMask] = pageMask;
    registers_[EntryHi] = entry.entryHi & kEntryHiReadMask & ~pageMask;
    registers_[EntryLo0] = (entry.entryLo0 & kEntryLo0ReadMask) | global;
    registers_[EntryLo1] = (entry.entryLo1 & kEntryLo1ReadMask) | global;
    return true;
}

bool EeCop0::tlbWriteIndexed() noexcept {
    const std::uint32_t index = registers_[Index] & kTlbIndexMask;
    if (index >= EeTlb::kEntryCount) {
        return false;
    }

    EeTlbEntry entry{};
    entry.pageMask = registers_[PageMask] & kPageMaskRegisterMask;
    entry.entryHi = registers_[EntryHi];
    entry.entryLo0 = registers_[EntryLo0];
    entry.entryLo1 = registers_[EntryLo1];
    return tlb_.writeIndexed(index, entry);
}

bool EeCop0::tlbWriteRandom() noexcept {
    const std::uint32_t index = registers_[Random] & kTlbIndexMask;
    if (index >= EeTlb::kEntryCount) {
        return false;
    }

    EeTlbEntry entry{};
    entry.pageMask = registers_[PageMask] & kPageMaskRegisterMask;
    entry.entryHi = registers_[EntryHi];
    entry.entryLo0 = registers_[EntryLo0];
    entry.entryLo1 = registers_[EntryLo1];
    return tlb_.writeIndexed(index, entry);
}

void EeCop0::tlbProbe() noexcept {
    const std::uint32_t entryHi = registers_[EntryHi];
    const std::uint32_t virtualAddress = entryHi & kEntryHiVpn2Mask;
    const auto asid = static_cast<std::uint8_t>(entryHi & kEntryHiAsidMask);
    const std::uint32_t index = tlb_.probe(virtualAddress, asid);
    registers_[Index] = index == EeTlb::kProbeFailure ?
        kIndexProbeFailure : index;
}

bool EeCop0::setExtendedInterruptEnable(bool enable) noexcept {
    constexpr std::uint32_t kStatusEdi = 1U << 17U;
    constexpr std::uint32_t kStatusEie = 1U << 16U;
    constexpr std::uint32_t kStatusKsuMask = 0x18U;

    const std::uint32_t status = registers_[Status];
    const bool privileged = (status & kStatusEdi) != 0U ||
                            (status & (kStatusExl | kStatusErl)) != 0U ||
                            (status & kStatusKsuMask) == 0U;
    if (!privileged) {
        return false;
    }

    if (enable) {
        registers_[Status] |= kStatusEie;
    } else {
        registers_[Status] &= ~kStatusEie;
    }
    return true;
}

void EeCop0::advanceRandom() noexcept {
    const std::uint32_t wired = registers_[Wired] & kWiredMask;
    const std::uint32_t random = registers_[Random] & kTlbIndexMask;
    registers_[Random] = (random <= wired || random > kLastTlbIndex) ?
        kLastTlbIndex : random - 1U;
}

EeExceptionResult EeCop0::enterException(
    EeExceptionCode code,
    std::uint32_t currentPc,
    bool inBranchDelaySlot,
    bool hasBadAddress,
    std::uint32_t badAddress,
    std::uint8_t coprocessorNumber) noexcept {
    const auto exceptionCode = static_cast<std::uint32_t>(code) & 0x1FU;
    const std::uint32_t status = registers_[Status];

    if (hasBadAddress) {
        registers_[BadVAddr] = badAddress;
        registers_[Context] =
            (registers_[Context] & kContextBadVpnMask) |
            ((badAddress >> 9U) & kContextBadVpnValueMask);
        registers_[EntryHi] =
            (badAddress & kEntryHiVpn2Mask) |
            (registers_[EntryHi] & kEntryHiAsidAndLowMask);
    }

    // Reset/NMI/debug error-level entry has a separate R5900 path. Do not
    // pretend that an ordinary level-0/1 exception can replace that state.
    if ((status & kStatusErl) != 0U) {
        return {false, false, true, currentPc};
    }

    const bool nested = (status & kStatusExl) != 0U;
    std::uint32_t cause = registers_[Cause];
    cause &= ~(kCauseExceptionCodeMask | kCauseBranchDelayMask);
    cause |= exceptionCode << 2U;
    if (code == EeExceptionCode::CoprocessorUnusable) {
        cause &= ~kCauseCoprocessorMask;
        cause |= (static_cast<std::uint32_t>(coprocessorNumber) & 0x3U) << 28U;
    }

    if (!nested) {
        registers_[Epc] = inBranchDelaySlot ? currentPc - 4U : currentPc;
        if (inBranchDelaySlot) {
            cause |= kCauseBranchDelayMask;
        }
        registers_[Status] |= kStatusExl;
    }

    registers_[Cause] = cause;

    // The refill vector is used for TLB load/store misses only when the CPU
    // was not already in EXL. TLB modification and nested exceptions use the
    // general exception vector.
    const bool refill = !nested &&
        (code == EeExceptionCode::TlbLoad || code == EeExceptionCode::TlbStore);
    const std::uint32_t offset = nested ? kGeneralExceptionOffset :
        (refill ? kTlbRefillOffset :
         (code == EeExceptionCode::Interrupt ? kInterruptExceptionOffset :
                                               kGeneralExceptionOffset));
    const std::uint32_t base = (status & kStatusBev) != 0U ?
        kBootstrapExceptionBase : kNormalExceptionBase;
    const std::uint32_t vector = base + offset;

    return {true, nested, false, vector};
}

EeExceptionResult EeCop0::enterErrorLevelException(
    EeErrorExceptionCode code,
    std::uint32_t currentPc,
    bool inBranchDelaySlot) noexcept {
    const std::uint32_t status = registers_[Status];
    if ((status & kStatusErl) != 0U) {
        return {false, false, true, currentPc};
    }

    constexpr std::uint32_t kErrorCodeShift = 16U;
    constexpr std::uint32_t kResetNmiVector = 0xBFC00000U;
    constexpr std::uint32_t kErrorNormalBase = 0x80000000U;
    constexpr std::uint32_t kErrorBootstrapBase = 0xBFC00200U;
    constexpr std::uint32_t kPerformanceCounterOffset = 0x80U;
    constexpr std::uint32_t kDebugOffset = 0x100U;

    std::uint32_t vector = kResetNmiVector;
    switch (code) {
    case EeErrorExceptionCode::Reset:
    case EeErrorExceptionCode::NonMaskableInterrupt:
        // Reset and NMI always use the fixed bootstrap reset entry.
        break;
    case EeErrorExceptionCode::PerformanceCounter:
        vector = ((status & kStatusDev) != 0U
                      ? kErrorBootstrapBase
                      : kErrorNormalBase) +
                 kPerformanceCounterOffset;
        break;
    case EeErrorExceptionCode::Debug:
        vector = ((status & kStatusDev) != 0U
                      ? kErrorBootstrapBase
                      : kErrorNormalBase) +
                 kDebugOffset;
        break;
    default:
        return {false, false, false, currentPc};
    }

    std::uint32_t cause = registers_[Cause];
    cause &= ~(kCauseErrorCodeMask | kCauseBranchDelay2);
    cause |= (static_cast<std::uint32_t>(code) << kErrorCodeShift) &
             kCauseErrorCodeMask;
    if (inBranchDelaySlot) {
        cause |= kCauseBranchDelay2;
    }

    registers_[Cause] = cause;
    registers_[ErrorEpc] = inBranchDelaySlot ? currentPc - 4U : currentPc;
    registers_[Status] |= kStatusErl;

    return {true, false, false, vector};
}

EeEretResult EeCop0::returnFromException() noexcept {
    std::uint32_t status = registers_[Status];
    if ((status & kStatusErl) != 0U) {
        status &= ~kStatusErl;
        registers_[Status] = status;
        return {true, true, registers_[ErrorEpc]};
    }

    status &= ~kStatusExl;
    registers_[Status] = status;
    return {true, false, registers_[Epc]};
}

bool EeCop0::hardwareInterruptsEnabled(
    std::uint32_t pendingMask) const noexcept {
    const std::uint32_t status = registers_[Status];
    if ((status & (kStatusInterruptEnable | kStatusExtendedInterruptEnable)) !=
            (kStatusInterruptEnable | kStatusExtendedInterruptEnable) ||
        (status & (kStatusExl | kStatusErl)) != 0U) {
        return false;
    }
    return (status & pendingMask & kHardwareInterruptMask) != 0U;
}

EeExceptionResult EeCop0::enterHardwareInterrupt(
    std::uint32_t pendingMask,
    std::uint32_t currentPc,
    bool inBranchDelaySlot) noexcept {
    const std::uint32_t causeMask = pendingMask & kHardwareInterruptMask;
    if (causeMask == 0U) {
        return {false, false, false, currentPc};
    }

    // INTC and DMAC are distinct EE interrupt inputs. The selected source
    // appears in Cause.IP while ExcCode remains the architectural interrupt
    // exception code (zero).
    registers_[Cause] = causeMask;
    return enterException(
        EeExceptionCode::Interrupt, currentPc, inBranchDelaySlot);
}

EeTlbResult EeCop0::translate(std::uint32_t virtualAddress, EeTlbAccess access) const noexcept {
    const auto asid = static_cast<std::uint8_t>(registers_[EntryHi] & kEntryHiAsidMask);
    return tlb_.translate(virtualAddress, asid, access);
}

} // namespace droidsx2::core::ps2
