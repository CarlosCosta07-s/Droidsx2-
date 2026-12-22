#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void testPerformanceRegisterSelectorsAndWrites() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    check(cop0.readRegister(EeCop0::PerfCnt) == 0U,
          "PCCR resets to zero and is exposed as COP0 register 25");
    check(cop0.writePerformanceRegister(0U, 0x01234567U),
          "MTC0 selector zero writes PCCR");
    check(cop0.writePerformanceRegister(2U, 0xFFFFFFFFU),
          "reserved even MTC0 selector is accepted as an ignored operation");
    check(cop0.readPerformanceRegister(0U) == 0x01234567U &&
              cop0.readPerformanceRegister(2U) == 0x01234567U,
          "even MFC0 selectors expose PCCR and reserved even writes do not change it");

    check(cop0.writePerformanceRegister(1U, 0x11223344U),
          "MTC0 selector one writes PCR0");
    check(cop0.writePerformanceRegister(3U, 0x55667788U),
          "MTC0 selector three writes PCR1");
    check(cop0.readPerformanceRegister(5U) == 0x11223344U,
          "odd selector with bit one clear reads PCR0");
    check(cop0.readPerformanceRegister(7U) == 0x55667788U,
          "odd selector with bit one set reads PCR1");
}

void testPerformanceCountersCountReferenceEventModesAndWrap() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint32_t kCte = 1U << 31U;
    constexpr std::uint32_t kKernelPcr0 = 1U << 2U;
    constexpr std::uint32_t kEvent0Shift = 5U;

    constexpr std::uint32_t supportedEvents[] = {1U, 2U, 3U, 12U, 13U, 14U, 15U};
    for (const std::uint32_t event : supportedEvents) {
        EeCop0 cop0;
        cop0.reset();
        cop0.writeRegister(EeCop0::Status, 0U); // Kernel mode, EXL=ERL=0.
        const std::uint32_t pccr =
            kCte | kKernelPcr0 | (event << kEvent0Shift);
        cop0.writePerformanceRegister(0U, pccr);
        cop0.advanceCycles(2U);
        check(cop0.readPerformanceRegister(1U) == 2U,
              "supported reference event modes count the elapsed cycles without an extra read cycle");
    }

    constexpr std::uint32_t unsupportedEvents[] = {
        0U, 4U, 5U, 6U, 7U, 8U, 9U, 10U, 11U, 16U, 17U, 31U
    };
    for (const std::uint32_t event : unsupportedEvents) {
        EeCop0 cop0;
        cop0.reset();
        cop0.writeRegister(EeCop0::Status, 0U);
        const std::uint32_t pccr =
            kCte | kKernelPcr0 | (event << kEvent0Shift);
        cop0.writePerformanceRegister(0U, pccr);
        cop0.advanceCycles(2U);
        check(cop0.readPerformanceRegister(1U) == 0U,
              "unsupported reference event modes leave PCR0 unchanged");
    }

    EeCop0 wrapping;
    wrapping.reset();
    wrapping.writeRegister(EeCop0::Status, 0U);
    wrapping.writePerformanceRegister(
        0U, kCte | kKernelPcr0 | (1U << kEvent0Shift));
    wrapping.writePerformanceRegister(1U, 0xFFFFFFFEU);
    wrapping.advanceCycles(3U);
    check(wrapping.readPerformanceRegister(1U) == 1U,
          "PCR0 wraps at 32 bits after exactly three elapsed cycles");
}

void testEeCop0BindsToLiveRuntimeState() {
    using namespace droidsx2::core::ps2;

    std::array<std::uint32_t, EeCop0::kRegisterCount> cpuRegisters{};
    std::array<std::uint32_t, 4> performanceRegisters{};
    std::uint64_t eeCycles = 100U;
    std::uint64_t lastCop0Cycle = 100U;
    std::array<std::uint64_t, 2> lastPerformanceCycles{100U, 100U};

    EeCop0 cop0;
    check(cop0.bindExternalState(
              cpuRegisters.data(), cpuRegisters.size(),
              performanceRegisters.data(), performanceRegisters.size(),
              &eeCycles, &lastCop0Cycle, lastPerformanceCycles.data()),
          "bind COP0 to the host CPU's authoritative register and cycle banks");

    check(cop0.writeRegister(EeCop0::Status, 0x12345678U),
          "write Status through the externally bound COP0");
    check(cpuRegisters[EeCop0::Status] == 0x12345678U,
          "Status writes update the host CPU register bank directly");

    check(cop0.writeRegister(EeCop0::Config, 0xFFFFFFFFU),
          "write Config through the externally bound COP0");
    check(cpuRegisters[EeCop0::Config] == 0xFFFFF47FU,
          "Config normalization is visible in the live host register bank");

    cpuRegisters[EeCop0::Status] = 0xFFFFFFFFU;
    check(cop0.readRegisterForCpu(EeCop0::Status) == 0xF0C79C1FU,
          "MFC0 Status applies the reference read mask to the shared register bank");

    cpuRegisters[EeCop0::Status] = 0U;
    cpuRegisters[EeCop0::Count] = 10U;
    eeCycles = 125U;
    check(cop0.readRegisterForCpu(EeCop0::Count) == 35U,
          "MFC0 Count uses the host EE cycle clock and the shared Count register");
    check(lastCop0Cycle == 125U,
          "MFC0 Count updates the host's lastCOP0Cycle baseline in place");

    check(cop0.writeRegister(EeCop0::Count, 0xFFFFFFFEU),
          "MTC0 Count writes the shared Count register");
    check(cpuRegisters[EeCop0::Count] == 0xFFFFFFFEU &&
              lastCop0Cycle == eeCycles,
          "MTC0 Count updates both the live register and shared timing baseline");

    check(cop0.writePerformanceRegister(0U,
              (1U << 31U) | (1U << 2U) | (1U << 5U)),
          "MTC0 PCCR updates the external performance bank");
    check(performanceRegisters[0] ==
              ((1U << 31U) | (1U << 2U) | (1U << 5U)),
          "PCCR value is stored in the host performance register bank");
    eeCycles += 8U;
    check(cop0.readPerformanceRegister(1U) == 8U,
          "MFC0 PCR0 counts from the host cycle source");
    check(performanceRegisters[1] == 8U &&
              lastPerformanceCycles[0] == eeCycles,
          "PCR0 and its last-cycle baseline update in the shared host state");

    check(!cop0.bindExternalState(
              nullptr, cpuRegisters.size(),
              performanceRegisters.data(), performanceRegisters.size(),
              &eeCycles, &lastCop0Cycle, lastPerformanceCycles.data()),
          "reject an invalid external register-bank binding");
}

void testPerformanceCountersApplyMinimumOnlyForZeroElapsedCycles() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint32_t kPccr =
        (1U << 31U) | (1U << 2U) | (1U << 5U); // CTE, K0, event 1.

    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status, 0U);
    cop0.writePerformanceRegister(0U, kPccr);

    check(cop0.readPerformanceRegister(1U) == 1U,
          "PCR0 advances by the reference minimum when no cycle elapsed");
    check(cop0.readPerformanceRegister(1U) == 2U,
          "a second same-cycle PCR0 read advances by one, not by a scheduler tick");
    cop0.advanceCycles(3U);
    check(cop0.readPerformanceRegister(1U) == 5U,
          "PCR0 adds only the three actual cycles after the two minimum updates");
}

void testPerformanceCountersCloseIntervalsBeforeExceptionLevelChanges() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint32_t kCte = 1U << 31U;
    constexpr std::uint32_t kKernelPcr0 = 1U << 2U;
    constexpr std::uint32_t kExlPcr0 = 1U << 1U;
    constexpr std::uint32_t kEvent1 = 1U << 5U;

    EeCop0 normal;
    normal.reset();
    normal.writeRegister(EeCop0::Status, 0U);
    normal.writePerformanceRegister(0U, kCte | kKernelPcr0 | kEvent1);
    normal.advanceCycles(5U);
    const EeExceptionResult entered = normal.enterException(
        EeExceptionCode::Syscall, 0x80001000U, false);
    check(entered.entered, "normal EE exception changes the exception level");
    normal.advanceCycles(1U); // Account for the exception-entry instruction step.
    check(normal.readPerformanceRegister(1U) == 6U,
          "K0 remains enabled during EXL and the exception-entry cycle is counted");

    EeCop0 exceptionLevel;
    exceptionLevel.reset();
    exceptionLevel.writeRegister(EeCop0::Status, EeCop0::kStatusExl);
    exceptionLevel.writePerformanceRegister(0U, kCte | kExlPcr0 | kEvent1);
    exceptionLevel.advanceCycles(4U);
    const EeEretResult returned = exceptionLevel.returnFromException();
    check(returned.returned && !returned.returnedFromErrorLevel,
          "ERET leaves EXL after closing the counter interval");
    check(exceptionLevel.readPerformanceRegister(1U) == 4U,
          "cycles in EXL are counted before ERET changes the privilege gate");

    EeCop0 errorLevel;
    errorLevel.reset();
    errorLevel.writeRegister(EeCop0::Status, 0U);
    errorLevel.writePerformanceRegister(0U, kCte | kKernelPcr0 | kEvent1);
    errorLevel.advanceCycles(6U);
    const EeExceptionResult errorEntered = errorLevel.enterErrorLevelException(
        EeErrorExceptionCode::PerformanceCounter, 0x80002000U, false);
    check(errorEntered.entered, "performance error entry changes the counter to ERL");
    check(errorLevel.readPerformanceRegister(1U) == 6U,
          "cycles before ERL entry are counted using the pre-error Kernel mode");
}

void testStatusWriteClosesPerformanceIntervalBeforeModeChanges() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint32_t kCte = 1U << 31U;
    constexpr std::uint32_t kKernelPcr0 = 1U << 2U;
    constexpr std::uint32_t kEventCycles = 1U << 5U;
    constexpr std::uint32_t kUserMode = 2U << 3U;

    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status, 0U);
    cop0.writePerformanceRegister(0U, kCte | kKernelPcr0 | kEventCycles);
    cop0.advanceCycles(7U);

    check(cop0.writeRegister(EeCop0::Status, kUserMode),
          "MTC0 Status accepts a write after closing the previous counter interval");
    cop0.advanceCycles(5U);
    check(cop0.readPerformanceRegister(1U) == 7U,
          "Status write counts prior Kernel cycles but does not count later User cycles");
    check(cop0.readRegister(EeCop0::Status) == kUserMode,
          "the shared Status register contains the newly written privilege mode");
}

void testPerformanceCountersHonorKsuExlAndErl() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint32_t kCte = 1U << 31U;
    constexpr std::uint32_t kEvent0 = 1U << 5U;

    EeCop0 user;
    user.reset();
    user.writeRegister(EeCop0::Status, 2U << 3U); // User mode.
    user.writePerformanceRegister(0U, kCte | (1U << 4U) | kEvent0);
    user.advanceCycles(4U);
    check(user.readPerformanceRegister(1U) == 4U,
          "PCCR U0 counts the four elapsed User-mode cycles");

    EeCop0 wrongMode;
    wrongMode.reset();
    wrongMode.writeRegister(EeCop0::Status, 2U << 3U);
    wrongMode.writePerformanceRegister(0U, kCte | (1U << 2U) | kEvent0);
    wrongMode.advanceCycles(4U);
    check(wrongMode.readPerformanceRegister(1U) == 0U,
          "PCCR K0 does not count while the EE is in User mode");

    EeCop0 errorLevel;
    errorLevel.reset(); // Reset Status has ERL set.
    errorLevel.writePerformanceRegister(0U, kCte | (1U << 2U) | kEvent0);
    errorLevel.advanceCycles(4U);
    check(errorLevel.readPerformanceRegister(1U) == 0U,
          "performance counters remain disabled while Status.ERL is set");

    EeCop0 exl;
    exl.reset();
    exl.writeRegister(EeCop0::Status, EeCop0::kStatusExl);
    exl.writePerformanceRegister(0U, kCte | (1U << 1U) | kEvent0);
    exl.advanceCycles(4U);
    check(exl.readPerformanceRegister(1U) == 4U,
          "PCCR EXL0 counts the four elapsed exception-level cycles");
}

void testConfigWritePreservesFixedHardwareFields() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    check(cop0.readRegister(EeCop0::Config) == 0x00000440U,
          "Config reset exposes the fixed hardware bit pattern");
    check(cop0.writeRegister(EeCop0::Config, 0xFFFFFFFFU),
          "MTC0 Config accepts a write");
    check(cop0.readRegister(EeCop0::Config) == 0xFFFFF47FU,
          "MTC0 Config masks read-only bits and restores the fixed 0x440 pattern");

    constexpr std::uint32_t arbitraryValue = 0xA5A55AA5U;
    const std::uint32_t expected =
        (arbitraryValue & ~0x00000FC0U) | 0x00000440U;
    check(cop0.writeRegister(EeCop0::Config, arbitraryValue),
          "MTC0 Config accepts a second arbitrary value");
    check(cop0.readRegister(EeCop0::Config) == expected,
          "Config preserves writable bits from an arbitrary MTC0 value");
    check((cop0.readRegister(EeCop0::Config) & 0x00000FC0U) == 0x00000440U,
          "Config always reports the hardware-fixed bits in positions 6..11");
}

void testCacheModeNormalization() {
    using namespace droidsx2::core::ps2;
    EeTlb tlb;
    EeTlbEntry ordinary{};
    ordinary.entryHi = 0x04000001U;
    ordinary.entryLo0 = (0x1U << 6U) | 0x6U; // Reserved C=0.
    ordinary.entryLo1 = (0x2U << 6U) | (1U << 3U) | 0x6U; // Reserved C=1.
    check(tlb.writeIndexed(4U, ordinary), "write entry with reserved cache modes");

    EeTlbEntry stored{};
    check(tlb.readIndexed(4U, stored), "read normalized TLB entry");
    check(((stored.entryLo0 >> 3U) & 0x7U) == 2U &&
              ((stored.entryLo1 >> 3U) & 0x7U) == 2U,
          "reserved cache modes fall back to uncached");

    EeTlbEntry scratch{};
    scratch.entryHi = 0x70000002U;
    scratch.entryLo0 = 1U << 31U;
    check(tlb.writeIndexed(5U, scratch), "write scratchpad entry for cache normalization");
    check(tlb.readIndexed(5U, stored), "read normalized scratchpad entry");
    check(((stored.entryLo0 >> 3U) & 0x7U) == 3U &&
              ((stored.entryLo1 >> 3U) & 0x7U) == 3U,
          "scratchpad entries use cached mode in both halves");
}

void testRuntimeTlbCacheModeNormalizationIsSideEffectFree() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry ordinary{};
    ordinary.pageMask = 0xFFFFFFFFU; // Validation remains the map layer's responsibility.
    ordinary.entryHi = 0x12345678U;
    ordinary.entryLo0 = (0x12U << 6U) | 0x6U; // Reserved C=0.
    ordinary.entryLo1 = (0x34U << 6U) | (1U << 3U) | 0x6U; // Reserved C=1.
    const EeTlbEntry normalized = EeTlb::normalizeCacheModes(ordinary);
    check(normalized.pageMask == ordinary.pageMask &&
              normalized.entryHi == ordinary.entryHi,
          "cache-mode normalization leaves PageMask and EntryHi untouched");
    check((normalized.entryLo0 & ~(0x7U << 3U)) ==
              (ordinary.entryLo0 & ~(0x7U << 3U)) &&
              (normalized.entryLo1 & ~(0x7U << 3U)) ==
              (ordinary.entryLo1 & ~(0x7U << 3U)),
          "cache-mode normalization changes no EntryLo bits outside C");
    check(((normalized.entryLo0 >> 3U) & 0x7U) == 2U &&
              ((normalized.entryLo1 >> 3U) & 0x7U) == 2U,
          "reserved ordinary cache modes default to uncached");

    for (const std::uint32_t mode : {2U, 3U, 7U}) {
        EeTlbEntry valid{};
        valid.entryLo0 = (mode << 3U) | (0x12U << 6U);
        valid.entryLo1 = (mode << 3U) | (0x34U << 6U);
        const auto preserved = EeTlb::normalizeCacheModes(valid);
        check(preserved.entryLo0 == valid.entryLo0 &&
                  preserved.entryLo1 == valid.entryLo1,
              "normalizer preserves every architecturally accepted cache mode");
    }

    EeTlbEntry scratch{};
    scratch.entryHi = 0x70003C00U; // Alignment remains the host mapping layer's concern.
    scratch.entryLo0 = (1U << 31U) | 0x6U;
    scratch.entryLo1 = (1U << 3U) | 0x6U;
    const auto scratchNormalized = EeTlb::normalizeCacheModes(scratch);
    check(scratchNormalized.entryHi == scratch.entryHi,
          "scratchpad normalization does not rewrite the requested virtual address");
    check(((scratchNormalized.entryLo0 >> 3U) & 0x7U) == 3U &&
              ((scratchNormalized.entryLo1 >> 3U) & 0x7U) == 3U,
          "scratchpad TLB entries force both cache modes to cached");
}

void testPrepareTlbWriteEntryUsesLiveRegistersAndNormalizesModes() {
    using namespace droidsx2::core::ps2;

    std::array<std::uint32_t, EeCop0::kRegisterCount> cpuRegisters{};
    std::array<std::uint32_t, 4> performanceRegisters{};
    std::uint64_t eeCycles = 0U;
    std::uint64_t lastCop0Cycle = 0U;
    std::array<std::uint64_t, 2> lastPerformanceCycles{};

    EeCop0 cop0;
    check(cop0.bindExternalState(
              cpuRegisters.data(), cpuRegisters.size(),
              performanceRegisters.data(), performanceRegisters.size(),
              &eeCycles, &lastCop0Cycle, lastPerformanceCycles.data()),
          "bind TLB write snapshot to the host's authoritative COP0 registers");

    cpuRegisters[EeCop0::PageMask] = 0xA5A56000U;
    cpuRegisters[EeCop0::EntryHi] = 0x00407A2AU;
    cpuRegisters[EeCop0::EntryLo0] = (0x00123U << 6U) | (1U << 3U) | 0x6U;
    cpuRegisters[EeCop0::EntryLo1] = (0x00456U << 6U) | (1U << 3U) | 0x6U;

    const EeTlbEntry ordinary = cop0.prepareTlbWriteEntry();
    check(ordinary.pageMask == cpuRegisters[EeCop0::PageMask] &&
              ordinary.entryHi == cpuRegisters[EeCop0::EntryHi],
          "TLB write snapshot preserves raw PageMask and EntryHi values");
    constexpr std::uint32_t cacheModeMask = 0x7U << 3U;
    check((ordinary.entryLo0 & ~cacheModeMask) ==
              (cpuRegisters[EeCop0::EntryLo0] & ~cacheModeMask) &&
              ((ordinary.entryLo0 >> 3U) & 0x7U) == 2U,
          "ordinary reserved EntryLo0 cache mode is normalized while other bits stay unchanged");
    check((ordinary.entryLo1 & ~cacheModeMask) ==
              (cpuRegisters[EeCop0::EntryLo1] & ~cacheModeMask) &&
              ((ordinary.entryLo1 >> 3U) & 0x7U) == 2U,
          "ordinary reserved EntryLo1 cache mode is normalized while other bits stay unchanged");

    cpuRegisters[EeCop0::EntryLo0] |= (1U << 31U);
    cpuRegisters[EeCop0::EntryLo0] &= ~(0x7U << 3U);
    cpuRegisters[EeCop0::EntryLo1] &= ~(0x7U << 3U);
    const EeTlbEntry scratch = cop0.prepareTlbWriteEntry();
    check(((scratch.entryLo0 >> 3U) & 0x7U) == 3U &&
              ((scratch.entryLo1 >> 3U) & 0x7U) == 3U,
          "scratchpad snapshot forces both cache modes to cached");
    check(scratch.entryHi == cpuRegisters[EeCop0::EntryHi] &&
              scratch.pageMask == cpuRegisters[EeCop0::PageMask],
          "scratchpad preparation keeps the other live TLB fields unchanged");
}

void testCop0TlbWriteIndexSelection() {
    using namespace droidsx2::core::ps2;

    EeCop0 cop0;
    cop0.reset();
    std::uint32_t index = 0xFFFFFFFFU;

    cop0.writeRegister(EeCop0::Index, 0xC000002FU);
    check(cop0.selectTlbWriteIndex(false, index) && index == 47U,
          "TLBWI selection masks high Index bits and accepts slot 47");

    cop0.writeRegister(EeCop0::Index, 0x80000030U);
    check(!cop0.selectTlbWriteIndex(false, index) && index == 48U,
          "TLBWI selection rejects slot 48");

    cop0.writeRegister(EeCop0::Random, 0xFFFFFF2FU);
    check(cop0.selectTlbWriteIndex(true, index) && index == 47U,
          "TLBWR selection reads Random and accepts slot 47");

    cop0.writeRegister(EeCop0::Random, 0x12340030U);
    check(!cop0.selectTlbWriteIndex(true, index) && index == 48U,
          "TLBWR selection rejects slot 48");
}

void testCop0PrepareTlbWriteCombinesIndexAndNormalizedEntry() {
    using namespace droidsx2::core::ps2;

    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Index, 0xC000002FU);
    cop0.writeRegister(EeCop0::Random, 0xFFFFFF2FU);
    cop0.writeRegister(EeCop0::PageMask, 0xA5A56000U);
    cop0.writeRegister(EeCop0::EntryHi, 0x00407A2AU);
    cop0.writeRegister(EeCop0::EntryLo0, (0x00123U << 6U) | (1U << 3U) | 0x6U);
    cop0.writeRegister(EeCop0::EntryLo1, (0x00456U << 6U) | (1U << 3U) | 0x6U);

    std::uint32_t index = 0xFFFFFFFFU;
    EeTlbEntry entry{};
    check(cop0.prepareTlbWrite(false, index, entry) && index == 47U,
          "combined TLBWI preparation selects masked Index slot 47");
    check(entry.pageMask == 0xA5A56000U &&
              entry.entryHi == 0x00407A2AU,
          "combined TLBWI preparation snapshots PageMask and EntryHi");
    check(((entry.entryLo0 >> 3U) & 0x7U) == 2U &&
              ((entry.entryLo1 >> 3U) & 0x7U) == 2U,
          "combined TLBWI preparation normalizes both cache modes");

    check(cop0.prepareTlbWrite(true, index, entry) && index == 47U,
          "combined TLBWR preparation selects masked Random slot 47");
    check(entry.pageMask == 0xA5A56000U &&
              entry.entryHi == 0x00407A2AU,
          "combined TLBWR preparation returns the same live entry snapshot");

    cop0.writeRegister(EeCop0::Index, 0x80000030U);
    check(!cop0.prepareTlbWrite(false, index, entry) && index == 48U,
          "combined TLBWI preparation rejects Index slot 48");
    check(entry.pageMask == 0U && entry.entryHi == 0U &&
              entry.entryLo0 == 0U && entry.entryLo1 == 0U,
          "failed combined preparation clears the entry output");

    cop0.writeRegister(EeCop0::Random, 0x12340030U);
    check(!cop0.prepareTlbWrite(true, index, entry) && index == 48U,
          "combined TLBWR preparation rejects Random slot 48");
}

void testCop0TlbInstructions() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();
    check(cop0.readRegister(EeCop0::Random) == 0U,
          "pinned cpuReset zeroes Random instead of seeding a hardware range");
    check(cop0.readRegister(EeCop0::Status) == 0x70400004U, "EE Status reset value");
    check(cop0.readRegister(EeCop0::Config) == 0x00000440U, "EE Config reset value");

    check(cop0.writeRegister(EeCop0::Wired, 0x1234000CU),
          "MTC0 Wired follows the reference generic register write");
    check(cop0.readRegister(EeCop0::Wired) == 0x1234000CU,
          "MTC0 Wired preserves the raw register value");
    check(cop0.readRegister(EeCop0::Random) == 0U,
          "MTC0 Wired does not rewrite Random in the pinned reference");
    check(cop0.writeRegister(EeCop0::Random, 40U),
          "MTC0 Random follows the reference generic register write");
    check(cop0.readRegister(EeCop0::Random) == 40U,
          "MTC0 Random exposes its written value to MFC0");
    cop0.advanceCycles(64U);
    check(cop0.readRegister(EeCop0::Random) == 40U,
          "the pinned reference does not decrement Random during cycle advancement");

    check(cop0.writeRegister(EeCop0::Prid, 0x12345678U),
          "MTC0 PRid follows the reference generic register write");
    check(cop0.readRegister(EeCop0::Prid) == 0x12345678U,
          "generic MTC0 PRid write is visible to MFC0");
    check(cop0.writeRegister(EeCop0::Prid, EeCop0::kEeProcessorId),
          "restore reference processor ID for the remainder of the test");

    check(cop0.writeRegister(EeCop0::Index, 0xC0000006U),
          "write Index with implementation-defined high bits");
    check(cop0.readRegister(EeCop0::Index) == 0xC0000006U,
          "MTC0 Index preserves all bits before TLB operations");
    check(cop0.writeRegister(EeCop0::PageMask, 0x80006000U),
          "write PageMask with reserved high bits");
    check(cop0.readRegister(EeCop0::PageMask) == 0x80006000U,
          "MTC0 PageMask preserves reserved bits in the CP0 register bank");

    check(cop0.readRegister(EeCop0::Index) == 0xC0000006U,
          "TLBWI receives the raw Index register and selects its low six bits");
    check(cop0.writeRegister(EeCop0::PageMask, 0x00006000U), "write PageMask register");
    check(cop0.writeRegister(EeCop0::EntryHi, 0x0040002AU), "write EntryHi register");
    check(cop0.writeRegister(EeCop0::EntryLo0, (0x10U << 6U) | (3U << 3U) | 0x6U),
          "write EntryLo0 register");
    check(cop0.writeRegister(EeCop0::EntryLo1, (0x11U << 6U) | (3U << 3U) | 0x6U),
          "write EntryLo1 register");
    check(cop0.tlbWriteIndexed(), "TLBWI writes selected entry");

    cop0.writeRegister(EeCop0::EntryHi, 0x00400099U);
    cop0.tlbProbe();
    check(cop0.readRegister(EeCop0::Index) == EeCop0::kIndexProbeFailure,
          "TLBP sets failure flag for mismatched ASID");
    cop0.writeRegister(EeCop0::EntryHi, 0x0040002AU);
    cop0.tlbProbe();
    check(cop0.readRegister(EeCop0::Index) == 6U, "TLBP returns matching entry index");

    cop0.writeRegister(EeCop0::Index, 6U);
    check(cop0.tlbRead(), "TLBR reads selected entry");
    check(cop0.readRegister(EeCop0::PageMask) == 0x00006000U, "TLBR restores PageMask");
    check(cop0.readRegister(EeCop0::EntryHi) == 0x0040002AU, "TLBR restores VPN2 and ASID");
    check(cop0.translate(0x00401234U, EeTlbAccess::Read).succeeded(),
          "COP0 TLB translation uses current EntryHi ASID");

    cop0.writeRegister(EeCop0::EntryHi, 0x0080002AU);
    cop0.writeRegister(EeCop0::EntryLo0, (0x20U << 6U) | 0x7U);
    cop0.writeRegister(EeCop0::EntryLo1, (0x21U << 6U) | 0x7U);
    cop0.advanceCycles(7U);
    check(cop0.readRegister(EeCop0::Random) == 40U,
          "cycle advancement preserves the raw Random value written by MTC0");
    check(cop0.tlbWriteRandom(), "TLBWR writes the reference-selected Random entry");
    cop0.tlbProbe();
    check(cop0.readRegister(EeCop0::Index) == 40U,
          "TLBWR writes the index currently exposed by Random");

    cop0.writeRegister(EeCop0::Index, 48U);
    check(!cop0.tlbRead(), "TLBR rejects index outside the 48-entry bank");
    check(!cop0.tlbWriteIndexed(), "TLBWI rejects index outside the 48-entry bank");

    cop0.reset();
    check(cop0.readRegister(EeCop0::Random) == 0U &&
              cop0.readRegister(EeCop0::Wired) == 0U &&
              cop0.readRegister(EeCop0::Status) == 0x70400004U &&
              cop0.readRegister(EeCop0::Config) == 0x00000440U &&
              cop0.readRegister(EeCop0::Prid) == EeCop0::kEeProcessorId,
          "COP0 reset reproduces the pinned reference's zeroed Random and EE defaults");
    check(cop0.tlb().probe(0x00400000U, 0x2AU) == EeTlb::kProbeFailure,
          "COP0 reset clears the attached TLB");
}

void testCop0TlbrAndTlbpUseLiveRuntimeTlbSnapshot() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    std::array<EeTlbEntry, EeTlb::kEntryCount> runtimeEntries{};
    runtimeEntries[17] = {
        0x00006000U,
        0x0040002AU,
        (0x10U << 6U) | (3U << 3U) | 0x6U,
        (0x11U << 6U) | (3U << 3U) | 0x6U
    };

    check(cop0.writeRegister(EeCop0::Index, 17U),
          "select a slot from the runtime-owned TLB array");
    check(cop0.tlbRead(runtimeEntries[17]),
          "TLBR reads the supplied live runtime entry");
    check(cop0.readRegister(EeCop0::PageMask) == 0x00006000U,
          "live TLBR copies PageMask into the shared COP0 bank");
    check(cop0.readRegister(EeCop0::EntryHi) == 0x0040002AU,
          "live TLBR copies masked EntryHi and ASID");
    check(cop0.readRegister(EeCop0::EntryLo0) == runtimeEntries[17].entryLo0 &&
              cop0.readRegister(EeCop0::EntryLo1) == runtimeEntries[17].entryLo1,
          "live TLBR copies both EntryLo words without manufacturing global bits");

    check(cop0.writeRegister(EeCop0::EntryHi, 0x00407A2AU),
          "set a virtual page and ASID inside the live variable-sized page pair");
    cop0.tlbProbe(runtimeEntries.data(), runtimeEntries.size());
    check(cop0.readRegister(EeCop0::Index) == 17U,
          "live TLBP finds an entry that exists only in the supplied runtime snapshot");

    check(cop0.writeRegister(EeCop0::EntryHi, 0x00407A99U),
          "change the ASID to a non-matching value");
    cop0.tlbProbe(runtimeEntries.data(), runtimeEntries.size());
    check(cop0.readRegister(EeCop0::Index) == EeCop0::kIndexProbeFailure,
          "live TLBP respects ASID when neither EntryLo pair is global");

    check(cop0.tlb().probe(0x00400000U, 0x2AU) == EeTlb::kProbeFailure,
          "live TLBR/TLBP do not populate or depend on a second private TLB bank");
}

void testTlbRefillExceptionAndEret() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    constexpr std::uint32_t asid = 0x5AU;
    constexpr std::uint32_t faultAddress = 0x00405678U;
    constexpr std::uint32_t currentPc = 0x80001000U;
    cop0.writeRegister(EeCop0::Status, cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    cop0.writeRegister(EeCop0::EntryHi, asid);

    const auto entered = cop0.enterException(
        EeExceptionCode::TlbLoad, currentPc, false, true, faultAddress);
    check(entered.entered && !entered.nested && !entered.blockedByErrorLevel,
          "TLB refill exception enters level 0/1 exception state");
    check(entered.vectorAddress == 0xBFC00200U,
          "BEV selects bootstrap TLB refill vector");
    check(cop0.readRegister(EeCop0::Epc) == currentPc,
          "exception records the faulting instruction PC");
    check(cop0.readRegister(EeCop0::BadVAddr) == faultAddress,
          "TLB exception records BadVAddr");
    check(cop0.readRegister(EeCop0::EntryHi) == ((faultAddress & 0xFFFFE000U) | asid),
          "TLB exception updates VPN2 while preserving ASID");
    const std::uint32_t expectedContext = (faultAddress >> 9U) & 0x007FFFF0U;
    check(cop0.readRegister(EeCop0::Context) == expectedContext,
          "TLB exception updates Context.BadVPN2");
    check(((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 2U,
          "Cause.ExcCode identifies TLBL");
    check((cop0.readRegister(EeCop0::Status) & EeCop0::kStatusExl) != 0U,
          "exception sets Status.EXL");

    const auto returned = cop0.returnFromException();
    check(returned.returned && !returned.returnedFromErrorLevel &&
              returned.targetAddress == currentPc,
          "ERET returns to EPC");
    check((cop0.readRegister(EeCop0::Status) & EeCop0::kStatusExl) == 0U,
          "ERET clears EXL");
}

void testGeneralVectorBranchDelayAndNestedException() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status, 0U); // Kernel mode, BEV=0, EXL=0, ERL=0.
    constexpr std::uint32_t staleCauseRequests =
        (1U << 8U) | (1U << 9U) | EeCop0::kCauseTimerInterrupt;
    cop0.writeRegister(EeCop0::Cause, staleCauseRequests);

    constexpr std::uint32_t branchPc = 0x80002004U;
    const auto branchException = cop0.enterException(
        EeExceptionCode::Syscall, branchPc, true);
    check(branchException.entered && branchException.vectorAddress == 0x80000180U,
          "ordinary exception selects normal general vector");
    check(cop0.readRegister(EeCop0::Epc) == branchPc - 4U,
          "branch-delay exception records branch instruction address");
    check((cop0.readRegister(EeCop0::Cause) & EeCop0::kCauseBranchDelay) != 0U,
          "branch-delay exception sets Cause.BD");
    check((cop0.readRegister(EeCop0::Cause) & 0xFFFFU) ==
              (static_cast<std::uint32_t>(EeExceptionCode::Syscall) << 2U),
          "ordinary exception replaces pending IP bits with its own Cause code");

    const auto nested = cop0.enterException(
        EeExceptionCode::TlbStore, 0x80003000U, false, true, 0x01002000U);
    check(nested.entered && nested.nested && nested.vectorAddress == 0x80000180U,
          "exception while EXL is set vectors to general exception entry");
    check(cop0.readRegister(EeCop0::Epc) == branchPc - 4U,
          "nested exception preserves the original EPC");
    check((cop0.readRegister(EeCop0::Cause) & EeCop0::kCauseBranchDelay) == 0U,
          "nested exception does not replace EPC branch-delay state");
    check((cop0.readRegister(EeCop0::Cause) & 0xFFFFU) ==
              (static_cast<std::uint32_t>(EeExceptionCode::TlbStore) << 2U),
          "nested exception replaces the prior Cause code and pending IP flags");

    const auto returned = cop0.returnFromException();
    check(returned.returned && returned.targetAddress == branchPc - 4U,
          "ERET after nested exception returns to original EPC");
}

void testExtendedInterruptEnableUsesLiveBoundStatus() {
    using namespace droidsx2::core::ps2;

    std::array<std::uint32_t, EeCop0::kRegisterCount> cpuRegisters{};
    std::array<std::uint32_t, 4> performanceRegisters{};
    std::uint64_t eeCycles = 12U;
    std::uint64_t lastCop0Cycle = 12U;
    std::array<std::uint64_t, 2> lastPerformanceCycles{12U, 12U};

    EeCop0 cop0;
    check(cop0.bindExternalState(
              cpuRegisters.data(), cpuRegisters.size(),
              performanceRegisters.data(), performanceRegisters.size(),
              &eeCycles, &lastCop0Cycle, lastPerformanceCycles.data()),
          "bind EI/DI to the authoritative Android CPU register bank");

    cpuRegisters[EeCop0::Status] = 0x00000018U;
    check(!cop0.setExtendedInterruptEnable(true),
          "bound EI remains blocked for unprivileged user mode");
    check((cpuRegisters[EeCop0::Status] & (1U << 16U)) == 0U,
          "blocked bound EI does not change the live Status.EIE bit");

    cpuRegisters[EeCop0::Status] = 0x00020018U;
    check(cop0.setExtendedInterruptEnable(true),
          "bound EI accepts the live EDI privilege bit");
    check((cpuRegisters[EeCop0::Status] & (1U << 16U)) != 0U,
          "bound EI writes Status.EIE directly into the live CPU bank");

    check(cop0.setExtendedInterruptEnable(false),
          "bound DI accepts the same privileged live status");
    check((cpuRegisters[EeCop0::Status] & (1U << 16U)) == 0U,
          "bound DI clears Status.EIE in the live CPU bank");
}

void testExtendedInterruptEnablePrivilege() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    cop0.writeRegister(EeCop0::Status, 0x00000018U); // User KSU, EDI/EXL/ERL clear.
    check(!cop0.setExtendedInterruptEnable(true),
          "EI is blocked in user mode when EDI, EXL and ERL are clear");
    check((cop0.readRegister(EeCop0::Status) & (1U << 16U)) == 0U,
          "blocked EI leaves Status.EIE unchanged");

    cop0.writeRegister(EeCop0::Status, 0x00020018U); // User mode with EDI set.
    check(cop0.setExtendedInterruptEnable(true),
          "EDI permits EI in user mode");
    check((cop0.readRegister(EeCop0::Status) & (1U << 16U)) != 0U,
          "EI sets Status.EIE");
    check(cop0.setExtendedInterruptEnable(false),
          "EDI permits DI in user mode");
    check((cop0.readRegister(EeCop0::Status) & (1U << 16U)) == 0U,
          "DI clears Status.EIE");

    cop0.writeRegister(EeCop0::Status, EeCop0::kStatusExl);
    check(cop0.setExtendedInterruptEnable(true),
          "EXL permits EI independent of KSU");
}
 
void testLevelTwoExceptionVectorsAndReturnPriority() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    constexpr std::uint32_t levelOneEpc = 0x80001234U;
    constexpr std::uint32_t performancePc = 0x80005000U;
    cop0.writeRegister(EeCop0::Status, EeCop0::kStatusExl);
    cop0.writeRegister(EeCop0::Epc, levelOneEpc);

    const auto performance = cop0.enterErrorLevelException(
        EeErrorExceptionCode::PerformanceCounter, performancePc, false);
    check(performance.entered && !performance.blockedByErrorLevel &&
              performance.vectorAddress == 0x80000080U,
          "performance counter enters the normal level-2 vector when DEV is clear");
    check(cop0.readRegister(EeCop0::ErrorEpc) == performancePc,
          "level-2 exception records the interrupted PC in ErrorEPC");
    check((cop0.readRegister(EeCop0::Status) &
              (EeCop0::kStatusExl | EeCop0::kStatusErl)) ==
              (EeCop0::kStatusExl | EeCop0::kStatusErl),
          "level-2 entry sets ERL without destroying an existing EXL state");
    check(((cop0.readRegister(EeCop0::Cause) &
              EeCop0::kCauseErrorCodeMask) >> 16U) == 2U,
          "performance counter writes Cause.ErrorCode");

    const auto errorReturn = cop0.returnFromException();
    check(errorReturn.returned && errorReturn.returnedFromErrorLevel &&
              errorReturn.targetAddress == performancePc,
          "first ERET returns through ErrorEPC when ERL and EXL are both set");
    check((cop0.readRegister(EeCop0::Status) & EeCop0::kStatusErl) == 0U &&
              (cop0.readRegister(EeCop0::Status) & EeCop0::kStatusExl) != 0U,
          "first ERET clears ERL but preserves the earlier EXL state");

    const auto normalReturn = cop0.returnFromException();
    check(normalReturn.returned && !normalReturn.returnedFromErrorLevel &&
              normalReturn.targetAddress == levelOneEpc,
          "second ERET returns through EPC after ERL has been cleared");
    check((cop0.readRegister(EeCop0::Status) & EeCop0::kStatusExl) == 0U,
          "second ERET clears the preserved EXL state");

    cop0.writeRegister(EeCop0::Status, EeCop0::kStatusDev);
    cop0.writeRegister(EeCop0::Cause, EeCop0::kCauseBranchDelay);
    constexpr std::uint32_t branchPc = 0x80006004U;
    const auto debug = cop0.enterErrorLevelException(
        EeErrorExceptionCode::Debug, branchPc, true);
    check(debug.entered && debug.vectorAddress == 0xBFC00300U,
          "DEV selects the bootstrap debug exception vector");
    check(cop0.readRegister(EeCop0::ErrorEpc) == branchPc - 4U,
          "level-2 branch-delay entry records the branch address in ErrorEPC");
    check((cop0.readRegister(EeCop0::Cause) &
              EeCop0::kCauseBranchDelay2) != 0U,
          "level-2 branch-delay entry sets Cause.BD2");
    check((cop0.readRegister(EeCop0::Cause) &
              EeCop0::kCauseBranchDelay) != 0U,
          "level-2 entry preserves the independent level-1 Cause.BD bit");
    check(((cop0.readRegister(EeCop0::Cause) &
              EeCop0::kCauseErrorCodeMask) >> 16U) == 3U,
          "debug entry records the level-2 debug error code");

    const auto debugReturn = cop0.returnFromException();
    check(debugReturn.returned && debugReturn.targetAddress == branchPc - 4U,
          "ERET from a level-2 branch delay returns to the branch instruction");

    const auto nmi = cop0.enterErrorLevelException(
        EeErrorExceptionCode::NonMaskableInterrupt, 0x80007000U, false);
    check(nmi.entered && nmi.vectorAddress == 0xBFC00000U,
          "NMI uses the fixed reset vector regardless of DEV");
    const std::uint32_t savedErrorEpc = cop0.readRegister(EeCop0::ErrorEpc);
    const auto nested = cop0.enterErrorLevelException(
        EeErrorExceptionCode::Debug, 0x80008000U, false);
    check(!nested.entered && nested.blockedByErrorLevel &&
              cop0.readRegister(EeCop0::ErrorEpc) == savedErrorEpc,
          "a second level-2 event cannot overwrite an active ErrorEPC");
}

void testEretErrorLevelAndBlockedEntry() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    constexpr std::uint32_t errorPc = 0xBFC00100U;
    cop0.writeRegister(EeCop0::ErrorEpc, errorPc);
    const auto blocked = cop0.enterException(
        EeExceptionCode::AddressLoad, 0x80004000U, false, true, 0x00000003U);
    check(!blocked.entered && blocked.blockedByErrorLevel,
          "ordinary exception path does not overwrite active ERL state");
    check(cop0.readRegister(EeCop0::BadVAddr) == 0x00000003U,
          "address context is captured before reporting the ERL limitation");

    const auto returned = cop0.returnFromException();
    check(returned.returned && returned.returnedFromErrorLevel &&
              returned.targetAddress == errorPc,
          "ERET with ERL set returns through ErrorEPC");
    check((cop0.readRegister(EeCop0::Status) & EeCop0::kStatusErl) == 0U,
          "ERET from error level clears ERL");
}
} // namespace


void testCountRegisterCycleAccountingAndWraparound() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    cop0.advanceCycles(10U);
    check(cop0.readRegisterForCpu(EeCop0::Count) == 11U,
          "MFC0 Count includes event-updated cycles and its minimum read increment");
    check(cop0.readRegisterForCpu(EeCop0::Count) == 12U,
          "MFC0 Count advances by at least one when read again in the same cycle");

    check(cop0.writeRegister(EeCop0::Count, 0xFFFFFFFEU),
          "MTC0 Count writes the 32-bit count and resets its cycle baseline");
    cop0.advanceCycles(3U);
    check(cop0.readRegisterForCpu(EeCop0::Count) == 2U,
          "Count wraps naturally before the reference minimum read increment");
}

void testExternalInterruptGateMatchesRuntimeStatusRules() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint32_t kIntcMask = 1U << 10U;
    constexpr std::uint32_t kDmacMask = 1U << 11U;
    constexpr std::uint32_t kGlobalEnable =
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable;

    check(!EeCop0::externalInterruptsEnabledForStatus(
              kGlobalEnable | kIntcMask, 0U),
          "external interrupt gate rejects an empty pending mask");
    check(!EeCop0::externalInterruptsEnabledForStatus(
              kGlobalEnable | kIntcMask, kDmacMask),
          "INTC source mask does not enable a DMAC-only request");
    check(EeCop0::externalInterruptsEnabledForStatus(
              kGlobalEnable | kIntcMask, kIntcMask),
          "INTC request passes when its source mask and both global enables are set");
    check(EeCop0::externalInterruptsEnabledForStatus(
              kGlobalEnable | kDmacMask, kDmacMask),
          "DMAC request passes when its source mask and both global enables are set");
    check(!EeCop0::externalInterruptsEnabledForStatus(
              EeCop0::kStatusExtendedInterruptEnable | kIntcMask, kIntcMask),
          "external interrupt gate rejects IE-disabled state");
    check(!EeCop0::externalInterruptsEnabledForStatus(
              EeCop0::kStatusInterruptEnable | kIntcMask, kIntcMask),
          "external interrupt gate rejects EIE-disabled state");
    check(!EeCop0::externalInterruptsEnabledForStatus(
              kGlobalEnable | EeCop0::kStatusExl | kIntcMask, kIntcMask),
          "external interrupt gate rejects EXL state");
    check(!EeCop0::externalInterruptsEnabledForStatus(
              kGlobalEnable | EeCop0::kStatusErl | kIntcMask, kIntcMask),
          "external interrupt gate rejects ERL state");
    check(!EeCop0::externalInterruptsEnabledForStatus(
              kGlobalEnable | kIntcMask, kDmacMask | (1U << 20U)),
          "unrelated status bits cannot enable an interrupt source");
}

void testHardwareInterruptCauseTracksCurrentDeviceLines() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();
    constexpr std::uint32_t kEnabledStatus =
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable |
        EeCop0::kStatusIntcEnable |
        EeCop0::kStatusDmacEnable;
    constexpr std::uint32_t kSoftwareInterrupts = (1U << 8U) | (1U << 9U);
    cop0.writeRegister(EeCop0::Status, kEnabledStatus);
    cop0.writeRegister(EeCop0::Cause, kSoftwareInterrupts);

    const EeExceptionResult intc = cop0.enterHardwareInterrupt(
        EeCop0::kStatusIntcEnable, 0x80002000U, false);
    check(intc.entered, "INTC line enters an EE hardware interrupt");
    check((cop0.readRegister(EeCop0::Cause) & EeCop0::kHardwareInterruptMask) ==
              EeCop0::kStatusIntcEnable,
          "Cause records the currently asserted INTC line only");
    check((cop0.readRegister(EeCop0::Cause) & kSoftwareInterrupts) == 0U,
          "hardware exception entry replaces stale software Cause.IP requests");

    const EeEretResult returned = cop0.returnFromException();
    check(returned.returned && !returned.returnedFromErrorLevel,
          "ERET returns before the next independent device interrupt");

    const EeExceptionResult dmac = cop0.enterHardwareInterrupt(
        EeCop0::kStatusDmacEnable, 0x80003000U, false);
    check(dmac.entered, "DMAC line enters an EE hardware interrupt");
    check((cop0.readRegister(EeCop0::Cause) & EeCop0::kHardwareInterruptMask) ==
              EeCop0::kStatusDmacEnable,
          "a later DMAC interrupt replaces the stale INTC Cause.IP line");
    check((cop0.readRegister(EeCop0::Cause) & kSoftwareInterrupts) == 0U,
          "the new device exception does not carry previous software IP bits");
}

void testDeviceAndTimerInterruptsFollowReferenceEventOrder() {
    using namespace droidsx2::core::ps2;

    EeCop0 simultaneous;
    simultaneous.reset();
    simultaneous.writeRegister(EeCop0::Status,
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable |
        EeCop0::kStatusIntcEnable |
        EeCop0::kStatusTimerInterruptEnable);
    simultaneous.writeRegister(EeCop0::Cause, EeCop0::kCauseTimerInterrupt);

    constexpr std::uint32_t currentPc = 0x80005000U;
    const EeExceptionResult result = simultaneous.enterHardwareInterrupt(
        EeCop0::kStatusIntcEnable, currentPc, false);
    check(result.entered && result.nested &&
              result.vectorAddress == 0x80000180U,
          "simultaneous INTC and timer events enter device first, then nested timer");
    check(simultaneous.readRegister(EeCop0::Epc) == currentPc,
          "nested timer event preserves the EPC captured by the earlier INTC exception");
    check((simultaneous.readRegister(EeCop0::Cause) & 0xFFFFU) ==
              EeCop0::kCauseTimerInterrupt,
          "timer event replaces the earlier INTC Cause line in scheduler order");

    EeCop0 timerOnly;
    timerOnly.reset();
    timerOnly.writeRegister(EeCop0::Status, EeCop0::kStatusTimerInterruptEnable);
    timerOnly.writeRegister(EeCop0::Cause, EeCop0::kCauseTimerInterrupt);
    check(timerOnly.hardwareInterruptsEnabled(EeCop0::kStatusIntcEnable),
          "timer event is visible while device global interrupt masks are disabled");
    const EeExceptionResult timer = timerOnly.enterHardwareInterrupt(
        EeCop0::kStatusIntcEnable, currentPc, false);
    check(timer.entered && !timer.nested &&
              timer.vectorAddress == 0x80000200U,
          "masked INTC is ignored while the enabled timer enters by itself");
    check((timerOnly.readRegister(EeCop0::Cause) & 0xFFFFU) ==
              EeCop0::kCauseTimerInterrupt,
          "timer-only entry records IP7 without a masked INTC line");

    EeCop0 errorLevelTimer;
    errorLevelTimer.reset();
    errorLevelTimer.writeRegister(EeCop0::Status,
        EeCop0::kStatusErl | EeCop0::kStatusTimerInterruptEnable);
    errorLevelTimer.writeRegister(EeCop0::Cause,
        EeCop0::kCauseTimerInterrupt | (1U << 8U) | (1U << 9U));
    check(errorLevelTimer.hardwareInterruptsEnabled(0U),
          "pending IM7 timer remains observable while ERL is active");
    const EeExceptionResult resetRequest = errorLevelTimer.enterHardwareInterrupt(
        0U, currentPc, true);
    check(resetRequest.entered && !resetRequest.nested &&
              resetRequest.vectorAddress == 0xBFC00000U,
          "timer event in ERL follows the reference reset/NMI vector");
    check(errorLevelTimer.readRegister(EeCop0::Cause) ==
              EeCop0::kCauseTimerInterrupt,
          "ERL timer reset path replaces Cause with the timer event code");
    check((errorLevelTimer.readRegister(EeCop0::Status) & EeCop0::kStatusErl) != 0U &&
              errorLevelTimer.readRegister(EeCop0::ErrorEpc) == 0U,
          "ERL timer reset path preserves ERL and does not synthesize ErrorEPC");
}

void testCompareTimerRaisesEeInterruptAtTheReferenceWindow() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();
    constexpr std::uint32_t kTimerEnabledStatus =
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable |
        EeCop0::kStatusTimerInterruptEnable;
    cop0.writeRegister(EeCop0::Status, kTimerEnabledStatus);
    cop0.writeRegister(EeCop0::Compare, 3U);

    cop0.advanceCycles(2U);
    check(cop0.readRegister(EeCop0::Count) == 2U &&
              (cop0.readRegister(EeCop0::Cause) &
                   EeCop0::kCauseTimerInterrupt) == 0U,
          "Count advances without an early Compare interrupt");

    cop0.advanceCycles(1U);
    check(cop0.readRegister(EeCop0::Count) == 3U &&
              (cop0.readRegister(EeCop0::Cause) &
                   EeCop0::kCauseTimerInterrupt) != 0U,
          "Compare match raises the EE IP7 timer request");
    check(cop0.hardwareInterruptsEnabled(0U),
          "an enabled Count/Compare request is visible without INTC or DMAC");

    constexpr std::uint32_t branchPc = 0x80001004U;
    const EeExceptionResult interrupt =
        cop0.enterHardwareInterrupt(0U, branchPc, true);
    check(interrupt.entered && interrupt.vectorAddress == 0x80000200U,
          "timer request enters the normal interrupt vector");
    check(cop0.readRegister(EeCop0::Epc) == branchPc - 4U &&
              (cop0.readRegister(EeCop0::Cause) &
                   EeCop0::kCauseBranchDelay) != 0U,
          "timer interrupt preserves branch-delay EPC semantics");
    check((cop0.readRegister(EeCop0::Cause) &
               EeCop0::kCauseTimerInterrupt) != 0U,
          "timer IP7 remains visible in Cause after exception entry");
}

void testCountAndCompareAdvanceWhileGlobalInterruptsAreMasked() {
    using namespace droidsx2::core::ps2;

    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status, EeCop0::kStatusTimerInterruptEnable);
    cop0.writeRegister(EeCop0::Compare, 3U);

    cop0.advanceCycles(2U);
    check(cop0.readRegister(EeCop0::Count) == 2U,
          "EE Count advances while global IE/EIE interrupt acceptance is disabled");
    check((cop0.readRegister(EeCop0::Cause) &
               EeCop0::kCauseTimerInterrupt) == 0U,
          "timer request remains clear before the Compare value");

    cop0.advanceCycles(1U);
    check(cop0.readRegister(EeCop0::Count) == 3U,
          "EE Count reaches Compare without global interrupt enable bits");
    check((cop0.readRegister(EeCop0::Cause) &
               EeCop0::kCauseTimerInterrupt) != 0U,
          "IM7 asserts the timer request even while global IE/EIE are masked");
    check(cop0.hardwareInterruptsEnabled(0U),
          "the pinned timer event enters its interrupt path even while IE/EIE are disabled");

    cop0.writeRegister(EeCop0::Status,
        EeCop0::kStatusTimerInterruptEnable |
        EeCop0::kStatusExl);
    check(cop0.hardwareInterruptsEnabled(0U),
          "a pending timer interrupt can enter the reference's nested EXL path");
    const EeExceptionResult nestedTimer =
        cop0.enterHardwareInterrupt(0U, 0x80004000U, false);
    check(nestedTimer.entered && nestedTimer.nested &&
              nestedTimer.vectorAddress == 0x80000180U,
          "timer event while EXL is set uses the general nested exception vector");

    EeCop0 exceptionLevel;
    exceptionLevel.reset();
    exceptionLevel.writeRegister(EeCop0::Status,
        EeCop0::kStatusExl | EeCop0::kStatusErl);
    exceptionLevel.advanceCycles(5U);
    check(exceptionLevel.readRegister(EeCop0::Count) == 5U,
          "EE Count continues advancing while EXL and ERL are set");
}

void testSchedulerTimerPollUsesTheHostCycleAndRegisterBanks() {
    using namespace droidsx2::core::ps2;
    std::array<std::uint32_t, EeCop0::kRegisterCount> registers{};
    std::array<std::uint32_t, 4> performanceRegisters{};
    std::uint64_t eeCycles = 200U;
    std::uint64_t lastCop0Cycle = 100U;
    std::array<std::uint64_t, 2> lastPerformanceCycles{200U, 200U};

    EeCop0 cop0;
    check(cop0.bindExternalState(
              registers.data(), registers.size(),
              performanceRegisters.data(), performanceRegisters.size(),
              &eeCycles, &lastCop0Cycle, lastPerformanceCycles.data()),
          "bind scheduler timer polling to the host's single COP0 state");

    registers[EeCop0::Status] = EeCop0::kStatusTimerInterruptEnable;
    registers[EeCop0::Count] = 10U;
    registers[EeCop0::Compare] = 15U;
    check(cop0.updateTimerAndShouldInterrupt(),
          "scheduler timer poll reports a Compare match in the active window");
    check(registers[EeCop0::Count] == 110U && lastCop0Cycle == 200U,
          "scheduler timer poll advances Count from the authoritative host cycle baseline");
    check(registers[EeCop0::Cause] == 0U,
          "scheduler timer predicate does not dispatch or synthesize an exception");

    registers[EeCop0::Status] = 0U;
    registers[EeCop0::Count] = 2U;
    registers[EeCop0::Compare] = 1U;
    eeCycles = 250U;
    check(!cop0.updateTimerAndShouldInterrupt(),
          "scheduler timer poll respects IM7 when deciding whether to raise");
    check(registers[EeCop0::Count] == 52U && lastCop0Cycle == 250U,
          "Count still advances when IM7 is disabled");

    registers[EeCop0::Status] = EeCop0::kStatusTimerInterruptEnable;
    registers[EeCop0::Count] = 0U;
    registers[EeCop0::Compare] = 10U;
    eeCycles = 1'260U;
    check(!cop0.updateTimerAndShouldInterrupt(),
          "scheduler timer poll preserves the exclusive Compare plus 1000 boundary");
    check(registers[EeCop0::Count] == 1'010U && lastCop0Cycle == 1'260U,
          "expired Compare polling still synchronizes the host Count baseline");
}

void testCompareTimerHonorsMaskAndReferencePollingWindow() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();
    constexpr std::uint32_t kTimerGateWithoutMask =
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable;
    cop0.writeRegister(EeCop0::Status, kTimerGateWithoutMask);
    cop0.writeRegister(EeCop0::Compare, 2U);
    cop0.advanceCycles(2U);
    check((cop0.readRegister(EeCop0::Cause) &
               EeCop0::kCauseTimerInterrupt) == 0U,
          "Compare does not request a timer interrupt when Status.IM7 is clear");

    cop0.writeRegister(EeCop0::Status,
        kTimerGateWithoutMask | EeCop0::kStatusTimerInterruptEnable);
    cop0.advanceCycles(1U);
    check((cop0.readRegister(EeCop0::Cause) &
               EeCop0::kCauseTimerInterrupt) != 0U,
          "enabling IM7 within the reference polling window exposes the pending compare");

    EeCop0 expired;
    expired.reset();
    expired.writeRegister(EeCop0::Status,
        kTimerGateWithoutMask | EeCop0::kStatusTimerInterruptEnable);
    expired.writeRegister(EeCop0::Compare, 2U);
    expired.advanceCycles(1002U);
    check((expired.readRegister(EeCop0::Cause) &
               EeCop0::kCauseTimerInterrupt) == 0U,
          "the reference timer poll window does not raise after Compare plus 1000 cycles");
}

int main() {
    testEeCop0BindsToLiveRuntimeState();
    testPerformanceCountersApplyMinimumOnlyForZeroElapsedCycles();
    testPerformanceCountersCloseIntervalsBeforeExceptionLevelChanges();
    testStatusWriteClosesPerformanceIntervalBeforeModeChanges();
    testHardwareInterruptCauseTracksCurrentDeviceLines();
    testDeviceAndTimerInterruptsFollowReferenceEventOrder();
    testPerformanceRegisterSelectorsAndWrites();
    testPerformanceCountersCountReferenceEventModesAndWrap();
    testExternalInterruptGateMatchesRuntimeStatusRules();
    testPerformanceCountersHonorKsuExlAndErl();
    testConfigWritePreservesFixedHardwareFields();
    testCountRegisterCycleAccountingAndWraparound();
    testCompareTimerRaisesEeInterruptAtTheReferenceWindow();
    testCountAndCompareAdvanceWhileGlobalInterruptsAreMasked();
    testCompareTimerHonorsMaskAndReferencePollingWindow();
    testSchedulerTimerPollUsesTheHostCycleAndRegisterBanks();
    testCacheModeNormalization();
    testRuntimeTlbCacheModeNormalizationIsSideEffectFree();
    testCop0TlbWriteIndexSelection();
    testPrepareTlbWriteEntryUsesLiveRegistersAndNormalizesModes();
    testCop0PrepareTlbWriteCombinesIndexAndNormalizedEntry();
    testCop0TlbInstructions();
    testCop0TlbrAndTlbpUseLiveRuntimeTlbSnapshot();
    testTlbRefillExceptionAndEret();
    testGeneralVectorBranchDelayAndNestedException();
    testExtendedInterruptEnablePrivilege();
    testExtendedInterruptEnableUsesLiveBoundStatus();
    testLevelTwoExceptionVectorsAndReturnPriority();
    testEretErrorLevelAndBlockedEntry();

    if (failures != 0) {
        std::cerr << failures << " COP0 test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 COP0 tests passed.\n";
    return 0;
}
