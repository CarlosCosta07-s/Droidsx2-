#pragma once

#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

/** MIPS/R5900 exception codes stored in Cause.ExcCode (before the << 2 shift). */
enum class EeExceptionCode : std::uint8_t {
    Interrupt = 0,
    TlbModified = 1,
    TlbLoad = 2,
    TlbStore = 3,
    AddressLoad = 4,
    AddressStore = 5,
    InstructionBus = 6,
    DataBus = 7,
    Syscall = 8,
    Breakpoint = 9,
    ReservedInstruction = 10,
    CoprocessorUnusable = 11,
    Overflow = 12,
    Trap = 13,
    FloatingPoint = 15,
    Watch = 23
};

/** R5900 level-2 error causes stored in Cause.ErrorCode. */
enum class EeErrorExceptionCode : std::uint8_t {
    Reset = 0,
    NonMaskableInterrupt = 1,
    PerformanceCounter = 2,
    Debug = 3
};

struct EeExceptionResult final {
    bool entered = false;
    bool nested = false;
    bool blockedByErrorLevel = false;
    std::uint32_t vectorAddress = 0;
};

struct EeEretResult final {
    bool returned = false;
    bool returnedFromErrorLevel = false;
    std::uint32_t targetAddress = 0;
};

/**
 * R5900 COP0 register bank, TLB-management operations and the first
 * architecturally documented exception/ERET transitions.
 *
 * Count/Compare timing and the two EE performance counters use the provisional
 * EE cycle source; complete privilege/cache behavior remains outside this component.
 */
class EeCop0 final {
public:
    static constexpr std::uint32_t kRegisterCount = 32;
    static constexpr std::uint32_t kTlbIndexMask = 0x3FU;
    static constexpr std::uint32_t kIndexProbeFailure = 0x80000000U;
    static constexpr std::uint32_t kPageMaskRegisterMask = 0x01FFE000U;

    static constexpr std::uint32_t kStatusExl = 1U << 1U;
    static constexpr std::uint32_t kStatusErl = 1U << 2U;
    static constexpr std::uint32_t kStatusBev = 1U << 22U;
    static constexpr std::uint32_t kStatusDev = 1U << 23U;
    static constexpr std::uint32_t kStatusCoprocessor2Usable = 1U << 30U;
    static constexpr std::uint32_t kStatusInterruptEnable = 1U << 0U;
    static constexpr std::uint32_t kStatusTimerInterruptEnable = 1U << 15U;
    static constexpr std::uint32_t kCauseTimerInterrupt = 1U << 15U;
    static constexpr std::uint32_t kTimerCompareWindowCycles = 1000U;
    static constexpr std::uint32_t kStatusIntcEnable = 1U << 10U;
    static constexpr std::uint32_t kStatusDmacEnable = 1U << 11U;
    static constexpr std::uint32_t kStatusExtendedInterruptEnable = 1U << 16U;
    static constexpr std::uint32_t kHardwareInterruptMask =
        kStatusIntcEnable | kStatusDmacEnable;
    static constexpr std::uint32_t kCauseBranchDelay2 = 1U << 30U;
    static constexpr std::uint32_t kCauseBranchDelay = 1U << 31U;
    static constexpr std::uint32_t kCauseErrorCodeMask = 0x00070000U;
    static constexpr std::uint32_t kCauseCoprocessorMask = 3U << 28U;
    static constexpr std::uint32_t kEeProcessorId = 0x00002E20U;

    enum Register : std::uint8_t {
        Index = 0,
        Random = 1,
        EntryLo0 = 2,
        EntryLo1 = 3,
        Context = 4,
        PageMask = 5,
        Wired = 6,
        BadVAddr = 8,
        Count = 9,
        EntryHi = 10,
        Compare = 11,
        Status = 12,
        Cause = 13,
        Epc = 14,
        Prid = 15,
        Config = 16,
        PerfCnt = 25,
        ErrorEpc = 30
    };

    EeCop0() = default;
    EeCop0(const EeCop0&) = delete;
    EeCop0& operator=(const EeCop0&) = delete;

    /**
     * Bind the component to the live CPU register/cycle storage.
     *
     * This is the migration seam used by the Android gameplay runtime: the
     * caller supplies its single authoritative COP0/performance/cycle banks.
     * The default constructor still owns storage for isolated native tests.
     */
    bool bindExternalState(
        std::uint32_t* registers,
        std::size_t registerCount,
        std::uint32_t* performanceRegisters,
        std::size_t performanceRegisterCount,
        std::uint64_t* eeCycles,
        std::uint64_t* lastCop0Cycle,
        std::uint64_t* lastPerformanceCycles) noexcept;

    void reset() noexcept;
    std::uint32_t readRegister(std::uint8_t index) const noexcept;
    /** CPU MFC0 read; Count is materialized using the current EE cycle baseline. */
    std::uint32_t readRegisterForCpu(std::uint8_t index) noexcept;
    /** MFC0 rd=25 selectors: 0/2 -> PCCR, 1/5 -> PCR0, 3/7 -> PCR1. */
    std::uint32_t readPerformanceRegister(std::uint8_t selector) noexcept;
    /** MTC0 rd=25 selectors, including the reference's ignored PCCR aliases. */
    bool writePerformanceRegister(std::uint8_t selector, std::uint32_t value) noexcept;
    bool writeRegister(std::uint8_t index, std::uint32_t value) noexcept;
    /** Updates performance counters at the host EE event-test boundary. */
    void updatePerformanceCountersForScheduler() noexcept;
    /**
     * Materializes Count from the host cycle baseline and evaluates the
     * reference IM7/Compare polling window without dispatching the exception.
     */
    bool updateTimerAndShouldInterrupt() noexcept;
    /** Advances the provisional EE clock and evaluates the reference Count/Compare timer rule. */
    void advanceCycles(std::uint64_t cycles) noexcept;

    bool tlbRead() noexcept;
    bool tlbRead(const EeTlbEntry& liveEntry) noexcept;
    bool tlbWriteIndexed() noexcept;
    bool selectTlbWriteIndex(bool useRandom, std::uint32_t& index) const noexcept;
    EeTlbEntry prepareTlbWriteEntry() const noexcept;
    /** Atomically prepares the destination index and normalized live entry for TLBWI/TLBWR. */
    bool prepareTlbWrite(bool useRandom,
                         std::uint32_t& index,
                         EeTlbEntry& entry) const noexcept;
    bool tlbWriteRandom() noexcept;
    void tlbProbe() noexcept;
    void tlbProbe(const EeTlbEntry* liveEntries, std::size_t entryCount) noexcept;
    bool setExtendedInterruptEnable(bool enable) noexcept;

    EeExceptionResult enterException(
        EeExceptionCode code,
        std::uint32_t currentPc,
        bool inBranchDelaySlot,
        bool hasBadAddress = false,
        std::uint32_t badAddress = 0U,
        std::uint8_t coprocessorNumber = 0U) noexcept;

    /** Enters the R5900 level-2 path, preserving level-1 EPC/BD state. */
    EeExceptionResult enterErrorLevelException(
        EeErrorExceptionCode code,
        std::uint32_t currentPc,
        bool inBranchDelaySlot) noexcept;

    EeEretResult returnFromException() noexcept;

    /** Mirrors the pinned runtime's pure CPU-level INTC/DMAC gate. */
    static bool externalInterruptsEnabledForStatus(
        std::uint32_t status,
        std::uint32_t interruptMask) noexcept;
    bool hardwareInterruptsEnabled(std::uint32_t pendingMask) const noexcept;
    EeExceptionResult enterHardwareInterrupt(
        std::uint32_t pendingMask,
        std::uint32_t currentPc,
        bool inBranchDelaySlot) noexcept;

    EeTlbResult translate(std::uint32_t virtualAddress, EeTlbAccess access) const noexcept;
    const EeTlb& tlb() const noexcept { return tlb_; }

private:
    void updateCount(bool forceMinimumOneCycle) noexcept;
    void updatePerformanceCounters() noexcept;

    std::array<std::uint32_t, kRegisterCount> ownedRegisters_{};
    std::uint32_t* registers_ = ownedRegisters_.data();

    // PCCR/PCR0/PCR1 occupy the first three words of the host PERF bank.
    // The fourth word is reserved by the upstream CPU structure.
    std::array<std::uint32_t, 3> ownedPerformanceRegisters_{};
    std::uint32_t* performanceRegisters_ = ownedPerformanceRegisters_.data();

    std::uint64_t ownedEeCycles_ = 0U;
    std::uint64_t* eeCycles_ = &ownedEeCycles_;
    std::uint64_t ownedLastCop0Cycle_ = 0U;
    std::uint64_t* lastCop0Cycle_ = &ownedLastCop0Cycle_;
    std::array<std::uint64_t, 2> ownedLastPerformanceCycle_{};
    std::uint64_t* lastPerformanceCycle_ = ownedLastPerformanceCycle_.data();
    EeTlb tlb_{};
};

} // namespace droidsx2::core::ps2
