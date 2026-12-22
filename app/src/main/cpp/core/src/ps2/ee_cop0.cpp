#include "droidsx2/core/ps2/ee_cop0.hpp"

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kEntryLoGlobal = 1U;
constexpr std::uint32_t kEntryHiAsidMask = 0xFFU;
constexpr std::uint32_t kEntryHiReadMask = 0xFFFFE0FFU;
constexpr std::uint32_t kEntryLo0ReadMask = ~0xFC000001U;
constexpr std::uint32_t kEntryLo1ReadMask = ~0x7C000001U;
constexpr std::uint32_t kConfigReadOnlyMask = 0x00000FC0U;
constexpr std::uint32_t kConfigFixedBits = 0x00000440U;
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
constexpr std::uint32_t kPerformanceCounterEnable = 1U << 31U;
constexpr std::uint32_t kPerformanceCounter0ModeShift = 2U;
constexpr std::uint32_t kPerformanceCounter1ModeShift = 12U;
constexpr std::uint32_t kPerformanceCounter0EventShift = 5U;
constexpr std::uint32_t kPerformanceCounter1EventShift = 15U;
constexpr std::uint32_t kPerformanceEventMask = 0x1FU;
constexpr std::uint32_t kPerformanceReadOnlySelectorMask = 0x3EU;

bool performanceEventCountsCycles(std::uint32_t event) noexcept {
    return event == 1U || event == 2U || event == 3U ||
           (event >= 12U && event <= 15U);
}
}

bool EeCop0::bindExternalState(
    std::uint32_t* registers,
    std::size_t registerCount,
    std::uint32_t* performanceRegisters,
    std::size_t performanceRegisterCount,
    std::uint64_t* eeCycles,
    std::uint64_t* lastCop0Cycle,
    std::uint64_t* lastPerformanceCycles) noexcept {
    if (registers == nullptr || registerCount < kRegisterCount ||
        performanceRegisters == nullptr || performanceRegisterCount < 3U ||
        eeCycles == nullptr || lastCop0Cycle == nullptr ||
        lastPerformanceCycles == nullptr) {
        return false;
    }

    registers_ = registers;
    performanceRegisters_ = performanceRegisters;
    eeCycles_ = eeCycles;
    lastCop0Cycle_ = lastCop0Cycle;
    lastPerformanceCycle_ = lastPerformanceCycles;
    return true;
}

void EeCop0::updatePerformanceCountersForScheduler() noexcept {
    updatePerformanceCounters();
}

void EeCop0::reset() noexcept {
    for (std::uint32_t index = 0U; index < kRegisterCount; ++index) {
        registers_[index] = 0U;
    }
    *eeCycles_ = 0U;
    *lastCop0Cycle_ = 0U;
    performanceRegisters_[0] = 0U;
    performanceRegisters_[1] = 0U;
    performanceRegisters_[2] = 0U;
    lastPerformanceCycle_[0] = 0U;
    lastPerformanceCycle_[1] = 0U;
    registers_[Status] = 0x70400004U;
    registers_[Config] = 0x00000440U;
    registers_[Prid] = kEeProcessorId;
    tlb_.reset();
}

std::uint32_t EeCop0::readRegister(std::uint8_t index) const noexcept {
    if (index >= kRegisterCount) {
        return 0U;
    }
    if (index == PerfCnt) {
        return performanceRegisters_[0];
    }
    return registers_[index];
}

void EeCop0::updateCount(bool forceMinimumOneCycle) noexcept {
    std::uint64_t elapsed = *eeCycles_ - *lastCop0Cycle_;
    if (elapsed == 0U && forceMinimumOneCycle) {
        // The Android/PCSX2 reference advances Count by at least one on MFC0,
        // even when two reads occur within the same published CPU cycle.
        elapsed = 1U;
    }
    registers_[Count] += static_cast<std::uint32_t>(elapsed);
    *lastCop0Cycle_ = *eeCycles_;
}

void EeCop0::updatePerformanceCounters() noexcept {
    const std::uint32_t status = registers_[Status];
    if ((status & kStatusErl) != 0U ||
        (performanceRegisters_[0] & kPerformanceCounterEnable) == 0U) {
        lastPerformanceCycle_[0] = *eeCycles_;
        lastPerformanceCycle_[1] = *eeCycles_;
        return;
    }

    // PCCR enables each counter independently for EXL and the current KSU
    // privilege mode. KSU is encoded as Kernel=0, Supervisor=1, User=2.
    const std::uint32_t ksu = (status >> 3U) & 0x3U;
    const bool exl = (status & kStatusExl) != 0U;
    const std::uint32_t counter0ModeMask =
        (1U << (ksu + kPerformanceCounter0ModeShift)) |
        (exl ? (1U << 1U) : 0U);
    const std::uint32_t counter1ModeMask =
        (1U << (ksu + kPerformanceCounter1ModeShift)) |
        (exl ? (1U << 11U) : 0U);

    const std::uint32_t event0 =
        (performanceRegisters_[0] >> kPerformanceCounter0EventShift) &
        kPerformanceEventMask;
    const std::uint32_t event1 =
        (performanceRegisters_[0] >> kPerformanceCounter1EventShift) &
        kPerformanceEventMask;

    if ((performanceRegisters_[0] & counter0ModeMask) != 0U &&
        performanceEventCountsCycles(event0)) {
        std::uint32_t elapsed =
            static_cast<std::uint32_t>(*eeCycles_ - lastPerformanceCycle_[0]);
        // The reference guarantees a non-zero increment on an MFC0/MTC0
        // update even when no scheduler cycle has elapsed.
        if (elapsed == 0U) {
            elapsed = 1U;
        }
        performanceRegisters_[1] += elapsed;
    }

    if ((performanceRegisters_[0] & counter1ModeMask) != 0U &&
        performanceEventCountsCycles(event1)) {
        std::uint32_t elapsed =
            static_cast<std::uint32_t>(*eeCycles_ - lastPerformanceCycle_[1]);
        if (elapsed == 0U) {
            elapsed = 1U;
        }
        performanceRegisters_[2] += elapsed;
    }

    lastPerformanceCycle_[0] = *eeCycles_;
    lastPerformanceCycle_[1] = *eeCycles_;
}

std::uint32_t EeCop0::readPerformanceRegister(std::uint8_t selector) noexcept {
    if (selector >= 32U) {
        return 0U;
    }

    // An even selector reads PCCR. Bit 1 and the remaining selector bits are
    // ignored by the reference for this read path.
    if ((selector & 1U) == 0U) {
        return performanceRegisters_[0];
    }

    updatePerformanceCounters();
    return (selector & 2U) == 0U ? performanceRegisters_[1]
                                : performanceRegisters_[2];
}

bool EeCop0::writePerformanceRegister(
    std::uint8_t selector, std::uint32_t value) noexcept {
    if (selector >= 32U) {
        return false;
    }

    if ((selector & 1U) == 0U) {
        // Only selector zero writes PCCR. Other even selectors are ignored.
        if ((selector & kPerformanceReadOnlySelectorMask) != 0U) {
            return true;
        }
        updatePerformanceCounters();
        performanceRegisters_[0] = value;
        return true;
    }

    if ((selector & 2U) == 0U) {
        performanceRegisters_[1] = value;
        lastPerformanceCycle_[0] = *eeCycles_;
    } else {
        performanceRegisters_[2] = value;
        lastPerformanceCycle_[1] = *eeCycles_;
    }
    return true;
}

std::uint32_t EeCop0::readRegisterForCpu(std::uint8_t index) noexcept {
    if (index == Count) {
        updateCount(true);
    }
    std::uint32_t value = readRegister(index);
    if (index == Status) {
        value &= 0xF0C79C1FU;
    }
    return value;
}

void EeCop0::advanceCycles(std::uint64_t cycles) noexcept {
    if (cycles == 0U) {
        return;
    }
    *eeCycles_ += cycles;

    const std::uint32_t status = registers_[Status];

    // The reference advances Count in its EE event test independently of IE,
    // EIE, EXL and ERL. Those bits gate interrupt acceptance, not the timer's
    // clock. IM7 controls whether a Compare match asserts the timer request.
    updateCount(false);
    if ((status & kStatusTimerInterruptEnable) == 0U) {
        return;
    }

    const std::uint32_t count = registers_[Count];
    const std::uint32_t compare = registers_[Compare];
    // Keep the observed reference window for its timer poll. The general EE
    // cycle model is still provisional (one cycle per interpreter step).
    if (count >= compare &&
        count < compare + kTimerCompareWindowCycles) {
        registers_[Cause] |= kCauseTimerInterrupt;
    }
}

bool EeCop0::writeRegister(std::uint8_t index, std::uint32_t value) noexcept {
    if (index >= kRegisterCount) {
        return false;
    }

    switch (index) {
    case Count:
        registers_[Count] = value;
        *lastCop0Cycle_ = *eeCycles_;
        return true;
    case Status:
        // Close the current interval using the old privilege/EXL state before
        // changing the mode gates that control PCCR.
        updatePerformanceCounters();
        registers_[Status] = value;
        return true;
    case PerfCnt:
        return writePerformanceRegister(0U, value);
    case Config:
        // Match the R5900 hardware contract: bits 6..11 are read-only,
        // with the fixed hardware pattern 0x440.
        registers_[Config] = (value & ~kConfigReadOnlyMask) | kConfigFixedBits;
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

    return tlbRead(entry);
}

bool EeCop0::tlbRead(const EeTlbEntry& entry) noexcept {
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

bool EeCop0::selectTlbWriteIndex(bool useRandom,
                                     std::uint32_t& index) const noexcept {
    const std::uint8_t registerIndex = useRandom ? Random : Index;
    index = registers_[registerIndex] & kTlbIndexMask;
    return index < EeTlb::kEntryCount;
}

EeTlbEntry EeCop0::prepareTlbWriteEntry() const noexcept {
    EeTlbEntry entry{};
    entry.pageMask = registers_[PageMask];
    entry.entryHi = registers_[EntryHi];
    entry.entryLo0 = registers_[EntryLo0];
    entry.entryLo1 = registers_[EntryLo1];
    return EeTlb::normalizeCacheModes(entry);
}

bool EeCop0::prepareTlbWrite(bool useRandom,
                             std::uint32_t& index,
                             EeTlbEntry& entry) const noexcept {
    entry = {};
    if (!selectTlbWriteIndex(useRandom, index)) {
        return false;
    }

    entry = prepareTlbWriteEntry();
    return true;
}

bool EeCop0::tlbWriteIndexed() noexcept {
    std::uint32_t index = 0U;
    if (!selectTlbWriteIndex(false, index)) {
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
    std::uint32_t index = 0U;
    if (!selectTlbWriteIndex(true, index)) {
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

void EeCop0::tlbProbe(const EeTlbEntry* liveEntries,
                      std::size_t entryCount) noexcept {
    const std::uint32_t entryHi = registers_[EntryHi];
    const std::uint32_t virtualAddress = entryHi & kEntryHiVpn2Mask;
    const auto asid = static_cast<std::uint8_t>(entryHi & kEntryHiAsidMask);
    const std::uint32_t index =
        tlb_.probe(liveEntries, entryCount, virtualAddress, asid);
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

    updatePerformanceCounters();
    const bool nested = (status & kStatusExl) != 0U;
    // The pinned R5900 exception path replaces Cause with the new
    // exception code. Pending IP bits from a previous event are not carried
    // across an unrelated exception entry.
    // The pinned reference assigns only code & 0xffff to Cause. It does
    // not report the coprocessor number in Cause.CE for this exception.
    (void)coprocessorNumber;
    std::uint32_t cause = exceptionCode << 2U;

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

    updatePerformanceCounters();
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
    updatePerformanceCounters();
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

bool EeCop0::externalInterruptsEnabledForStatus(
    std::uint32_t status,
    std::uint32_t interruptMask) noexcept {
    const bool interruptTypeEnabled = (status & interruptMask) != 0U;
    const bool globalInterruptsEnabled =
        (status & (kStatusInterruptEnable | kStatusExtendedInterruptEnable)) ==
        (kStatusInterruptEnable | kStatusExtendedInterruptEnable);
    const bool exceptionLevelAllowsInterrupts =
        (status & (kStatusExl | kStatusErl)) == 0U;

    return interruptTypeEnabled &&
           globalInterruptsEnabled &&
           exceptionLevelAllowsInterrupts;
}

bool EeCop0::hardwareInterruptsEnabled(
    std::uint32_t pendingMask) const noexcept {
    const std::uint32_t status = registers_[Status];

    // The pinned reference runs its EE timer event directly from the event
    // test: IM7 gates the timer, but global IE/EIE do not gate cpuException.
    // EXL permits a nested timer exception; ERL routes the timer through the
    // reference's reset/NMI entry path.
    const bool timerPending =
        (status & kStatusTimerInterruptEnable) != 0U &&
        (registers_[Cause] & kCauseTimerInterrupt) != 0U;
    if (timerPending) {
        return true;
    }

    return externalInterruptsEnabledForStatus(
        status, pendingMask & kHardwareInterruptMask);
}

EeExceptionResult EeCop0::enterHardwareInterrupt(
    std::uint32_t pendingMask,
    std::uint32_t currentPc,
    bool inBranchDelaySlot) noexcept {
    const std::uint32_t status = registers_[Status];
    const bool deviceInterruptsEnabled =
        (status & (kStatusInterruptEnable | kStatusExtendedInterruptEnable)) ==
            (kStatusInterruptEnable | kStatusExtendedInterruptEnable) &&
        (status & (kStatusExl | kStatusErl)) == 0U;
    const std::uint32_t deviceMask = deviceInterruptsEnabled
        ? (status & pendingMask & kHardwareInterruptMask)
        : 0U;
    const bool timerPending =
        (status & kStatusTimerInterruptEnable) != 0U &&
        (registers_[Cause] & kCauseTimerInterrupt) != 0U;

    if (timerPending && (status & kStatusErl) != 0U) {
        // cpuException(0x808000, ...) sees Error Level 2 and classifies this
        // code as Reset/NMI in the pinned reference. It replaces Cause and
        // jumps to the fixed bootstrap reset vector without changing ERL/EPC.
        registers_[Cause] = kCauseTimerInterrupt;
        return {true, false, false, 0xBFC00000U};
    }

    if (deviceMask == 0U && !timerPending) {
        return {false, false, false, currentPc};
    }

    EeExceptionResult result{false, false, false, currentPc};
    if (deviceMask != 0U) {
        // The reference handles INTC/DMAC first. cpuException(mask, ...)
        // replaces Cause with only the active device interrupt lines.
        result = enterException(
            EeExceptionCode::Interrupt, currentPc, inBranchDelaySlot);
        if (!result.entered) {
            return result;
        }
        const std::uint32_t branchDelay =
            registers_[Cause] & kCauseBranchDelayMask;
        registers_[Cause] = branchDelay | deviceMask;
    }

    if (timerPending) {
        // _cpuTestTIMR runs after the INTC/DMAC event test. When both fire,
        // the timer enters a second, nested exception and becomes the final
        // Cause.IP line, matching the pinned scheduler's observable order.
        result = enterException(
            EeExceptionCode::Interrupt, currentPc,
            deviceMask == 0U ? inBranchDelaySlot : false);
        if (!result.entered) {
            return result;
        }
        const std::uint32_t branchDelay =
            registers_[Cause] & kCauseBranchDelayMask;
        registers_[Cause] = branchDelay | kCauseTimerInterrupt;
    }

    return result;
}

EeTlbResult EeCop0::translate(std::uint32_t virtualAddress, EeTlbAccess access) const noexcept {
    const auto asid = static_cast<std::uint8_t>(registers_[EntryHi] & kEntryHiAsidMask);
    return tlb_.translate(virtualAddress, asid, access);
}

} // namespace droidsx2::core::ps2
