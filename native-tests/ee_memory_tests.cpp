#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"
#include "droidsx2/core/ps2/ee_tlb.hpp"
#include "droidsx2/core/ps2/ps2_system.hpp"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using droidsx2::core::ps2::EeMemory;

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void testRamAliasesAndWidths() {
    EeMemory memory;
    std::uint32_t readBack = 0;
    check(memory.write32(0x00100000U, 0x78563412U), "write to physical EE RAM");
    check(memory.read32(0x00100000U, readBack) && readBack == 0x78563412U,
          "little-endian 32-bit RAM read/write");
    check(memory.read32(0x80100000U, readBack) && readBack == 0x78563412U,
          "cached alias resolves to the same RAM");
    check(memory.read32(0xA0100000U, readBack) && readBack == 0x78563412U,
          "uncached alias resolves to the same RAM");

    std::uint64_t wide = 0;
    check(memory.write64(0x00100008U, 0x0123456789ABCDEFULL), "64-bit RAM write");
    check(memory.read64(0x00100008U, wide) && wide == 0x0123456789ABCDEFULL,
          "64-bit RAM read");

    check(memory.write32(0x00100013U, 0xA1B2C3D4U),
          "unaligned 32-bit RAM write remains supported by the memory layer");
    check(memory.read32(0x00100013U, readBack) && readBack == 0xA1B2C3D4U,
          "unaligned 32-bit RAM read preserves little-endian value");
    std::uint16_t half = 0U;
    check(memory.write16(0x00100017U, 0xCDEFU) &&
              memory.read16(0x00100017U, half) && half == 0xCDEFU,
          "unaligned 16-bit memory access preserves little-endian value");
    check(memory.write64(0x0010001BU, 0xFEDCBA9876543210ULL) &&
              memory.read64(0x0010001BU, wide) &&
              wide == 0xFEDCBA9876543210ULL,
          "unaligned 64-bit memory access preserves little-endian value");
}

void testCodePageGenerations() {
    EeMemory memory;
    constexpr std::uint32_t page0 = 0x00100000U;
    constexpr std::uint32_t page1 = page0 + static_cast<std::uint32_t>(EeMemory::kCodePageSize);

    std::uint64_t initial0 = 99U;
    std::uint64_t initial1 = 99U;
    check(memory.getCodePageVersion(page0, initial0) && initial0 == 0U,
          "new RAM page starts with generation zero");
    check(memory.getCodePageVersion(page1, initial1) && initial1 == 0U,
          "adjacent RAM page starts with generation zero");

    check(memory.write8(page0 + 4U, 0xAAU), "write code byte into first tracked page");
    std::uint64_t changed0 = 0U;
    std::uint64_t unchanged1 = 0U;
    check(memory.getCodePageVersion(0x80100004U, changed0) && changed0 == initial0 + 1U,
          "cached alias observes the same page generation after a RAM write");
    check(memory.getCodePageVersion(page1, unchanged1) && unchanged1 == initial1,
          "writing one page does not invalidate an adjacent page");

    check(memory.write64(page0 + static_cast<std::uint32_t>(EeMemory::kCodePageSize) - 4U,
                         0x0123456789ABCDEFULL),
          "unaligned 64-bit store can cross a code-page boundary");
    std::uint64_t crossed0 = 0U;
    std::uint64_t crossed1 = 0U;
    check(memory.getCodePageVersion(page0, crossed0) && crossed0 == changed0 + 1U,
          "cross-page store increments the first page generation once");
    check(memory.getCodePageVersion(page1, crossed1) && crossed1 == unchanged1 + 1U,
          "cross-page store increments the second page generation once");

    memory.reset();
    std::uint64_t reset0 = 0U;
    std::uint64_t reset1 = 0U;
    check(memory.getCodePageVersion(page0, reset0) && reset0 == crossed0 + 1U &&
              memory.getCodePageVersion(page1, reset1) && reset1 == crossed1 + 1U,
          "RAM reset invalidates code pages that were previously translated");

    check(memory.write8(EeMemory::kScratchpadBase + 8U, 0x55U),
          "scratchpad write is accepted");
    std::uint64_t scratchVersion = 0U;
    check(memory.getCodePageVersion(EeMemory::kScratchpadBase, scratchVersion) &&
              scratchVersion == 2U,
          "scratchpad reset and subsequent write advance its independent page generation");
}

void testScratchpad() {
    EeMemory memory;
    std::uint16_t readBack = 0;
    check(memory.write16(EeMemory::kScratchpadBase + 0x20U, 0xCAFEU), "scratchpad write");
    check(memory.read16(EeMemory::kScratchpadBase + 0x20U, readBack) && readBack == 0xCAFEU,
          "scratchpad read");
}

void testRegionEndBoundsAndAddressWrap() {
    EeMemory memory;
    std::uint8_t byte = 0U;
    std::uint16_t half = 0U;
    std::uint32_t word = 0U;

    const auto ramLast = static_cast<std::uint32_t>(EeMemory::kMainRamSize - 1U);
    check(memory.write8(ramLast, 0xA5U) &&
              memory.read8(0x81FFFFFFU, byte) && byte == 0xA5U,
          "last byte of EE RAM remains accessible through the cached alias");
    check(!memory.read16(ramLast, half),
          "halfword access crossing the physical RAM end is rejected");
    check(!memory.write32(0x81FFFFFEU, 0x12345678U),
          "word access crossing the cached RAM alias end is rejected");
    std::uint64_t doubleword = 0U;
    check(!memory.read64(0xA1FFFFFCU, doubleword),
          "wide access crossing the uncached RAM alias end is rejected");

    const auto scratchLast = EeMemory::kScratchpadBase +
        static_cast<std::uint32_t>(EeMemory::kScratchpadSize - 1U);
    check(memory.write8(scratchLast, 0x5AU) &&
              memory.read8(scratchLast, byte) && byte == 0x5AU,
          "last byte of scratchpad remains accessible");
    check(!memory.read16(scratchLast, half),
          "scratchpad access cannot spill into the next address region");

    std::vector<std::uint8_t> bios(EeMemory::kBiosSize, 0U);
    bios.back() = 0xC3U;
    check(memory.loadBiosBytes(bios.data(), bios.size()),
          "load BIOS fixture for upper-window boundary tests");
    const auto biosLast = EeMemory::kBiosBase +
        static_cast<std::uint32_t>(EeMemory::kBiosSize - 1U);
    check(memory.read8(biosLast, byte) && byte == 0xC3U,
          "last byte of physical BIOS remains accessible");
    check(memory.read8(EeMemory::kBiosCachedBase +
                       static_cast<std::uint32_t>(EeMemory::kBiosSize - 1U), byte) &&
              byte == 0xC3U,
          "last byte of cached BIOS alias remains accessible");
    check(memory.read8(EeMemory::kBiosUncachedBase +
                       static_cast<std::uint32_t>(EeMemory::kBiosSize - 1U), byte) &&
              byte == 0xC3U,
          "last byte of uncached BIOS alias remains accessible");
    check(!memory.read32(EeMemory::kBiosUncachedBase +
                         static_cast<std::uint32_t>(EeMemory::kBiosSize - 2U), word),
          "word access crossing uncached BIOS end is rejected");

    check(!memory.read32(0xFFFFFFFCU, word),
          "address-space wraparound cannot alias into a valid memory region");
}

void testBiosReadOnlyAliases() {
    EeMemory memory;
    std::vector<std::uint8_t> bios(EeMemory::kBiosSize, 0U);
    bios[0] = 0x12U;
    bios[1] = 0x34U;
    bios[2] = 0x56U;
    bios[3] = 0x78U;
    std::string error;
    check(memory.loadBiosBytes(bios.data(), bios.size(), &error), "load a 4 MiB test BIOS");
    check(memory.hasBios(), "BIOS availability state");

    std::uint32_t value = 0;
    check(memory.read32(EeMemory::kBiosBase, value) && value == 0x78563412U,
          "physical BIOS window");
    check(memory.read32(EeMemory::kBiosCachedBase, value) && value == 0x78563412U,
          "cached BIOS alias");
    check(memory.read32(EeMemory::kBiosUncachedBase, value) && value == 0x78563412U,
          "uncached BIOS alias");
    check(!memory.write32(EeMemory::kBiosBase, 0U), "BIOS ROM must reject writes");

    check(!memory.loadBiosBytes(bios.data(), EeMemory::kBiosSize - 1U, &error),
          "reject an undersized BIOS image");
}

void testSystemLifecycle() {
    const std::string path = "/tmp/droidsx2-test-bios.bin";
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        std::vector<std::uint8_t> data(EeMemory::kBiosSize, 0x00U);
        const std::uint32_t program[] = {
            0x2401002AU, // ADDIU r1,r0,42
            0x24220001U, // ADDIU r2,r1,1
            0x14220001U, // BNE r1,r2,+1
            0x24030007U, // delay slot: ADDIU r3,r0,7
            0x34040055U, // ORI r4,r0,0x55
            0x0000000DU  // BREAK
        };
        for (std::size_t instruction = 0;
             instruction < sizeof(program) / sizeof(program[0]); ++instruction) {
            const std::uint32_t word = program[instruction];
            for (std::size_t byte = 0; byte < 4U; ++byte) {
                data[instruction * 4U + byte] =
                    static_cast<std::uint8_t>((word >> (byte * 8U)) & 0xFFU);
            }
        }
        output.write(reinterpret_cast<const char*>(data.data()),
                     static_cast<std::streamsize>(data.size()));
        check(output.good(), "create temporary BIOS fixture");
    }

    droidsx2::core::ps2::Ps2System system;
    std::string error;
    check(system.initialize(path, &error), "system initializes from a BIOS image");
    check(system.isInitialized(), "system enters the BIOS-loaded state");
    check(system.state() == droidsx2::core::ps2::SystemState::BiosLoaded,
          "system reports BIOS-loaded state");
    check(system.memory() != nullptr && system.cop0() != nullptr &&
              system.memoryBus() != nullptr && system.iopInterpreter() != nullptr &&
              system.interpreter() != nullptr,
          "system owns memory, COP0, EE bus, IOP interpreter and EE interpreter");
    check(system.iopInterpreter()->state().pc == 0xBFC00000U,
          "system creates the IOP interpreter at its boot ROM vector");
    check(system.interpreter()->state().pc == 0xBFC00000U,
          "system initializes the EE program counter at the reset vector");
    check(system.cop0()->readRegister(droidsx2::core::ps2::EeCop0::Random) == 0U,
          "system initializes the EE COP0 register bank with the reference zeroed Random");
    std::uint32_t resetOpcode = 0;
    const auto resetFetch = system.memoryBus()->fetch32(0xBFC00000U, resetOpcode);
    check(resetFetch.succeeded() && resetOpcode == 0x2401002AU,
          "system memory bus fetches the first BIOS instruction");

    const auto boundedRun = system.runInstructions(5U);
    check(boundedRun.reason == droidsx2::core::ps2::EeRunStopReason::InstructionLimitReached &&
              boundedRun.executedInstructions == 5U &&
              boundedRun.startPc == 0xBFC00000U &&
              boundedRun.endPc == 0xBFC00014U,
          "bounded runner executes a small BIOS program and stops at its instruction limit");
    check(system.interpreter()->state().gpr[1].low == 42U &&
              system.interpreter()->state().gpr[2].low == 43U &&
              system.interpreter()->state().gpr[3].low == 7U &&
              system.interpreter()->state().gpr[4].low == 0x55U,
          "bounded runner preserves arithmetic results and executes the branch delay slot");
    check(boundedRun.recentTraceCount == 5U &&
              boundedRun.recentTrace[0].pc == 0xBFC00000U &&
              boundedRun.recentTrace[4].pc == 0xBFC00010U &&
              boundedRun.recentTrace[4].instruction == 0x34040055U,
          "bounded runner records recent instructions in execution order");

    droidsx2::core::ps2::EeBlockProfile resetBlock{};
    check(system.blockProfiler().getProfile(0xBFC00000U, resetBlock) &&
              resetBlock.executionCount == 1U &&
              resetBlock.totalInstructionCount == 4U &&
              resetBlock.lastEndPc == 0xBFC00010U,
          "EE runner closes the initial BIOS block after its branch delay slot");

    // Timer clocking carries the fractional EE:IOP ratio across runner batches.
    auto& iopBus = system.memoryBus()->iopBus();
    check(iopBus.write32(droidsx2::core::ps2::IopTimers::kTimerBases[0], 0U) &&
              iopBus.write32(droidsx2::core::ps2::IopTimers::kTimerBases[0] +
                                 droidsx2::core::ps2::IopTimers::kModeOffset, 0U),
          "system test initializes IOP timer 0 before clock integration check");

    // Run more than the trace capacity through the zero-filled test ROM.
    system.interpreter()->stateForTesting().pc = 0xBFC00020U;
    const auto wrappedRun = system.runInstructions(20U);
    check(wrappedRun.reason == droidsx2::core::ps2::EeRunStopReason::InstructionLimitReached &&
              wrappedRun.recentTraceCount == droidsx2::core::ps2::EeRunResult::kRecentTraceCapacity &&
              wrappedRun.recentTrace[0].pc == 0xBFC00030U &&
              wrappedRun.recentTrace[15].pc == 0xBFC0006CU,
          "recent instruction trace wraps and retains the latest sixteen in chronological order");
    std::uint32_t iopTimerCount = 0U;
    check(wrappedRun.iopCyclesAdvanced == 3U &&
              iopBus.read32(droidsx2::core::ps2::IopTimers::kTimerBases[0],
                            iopTimerCount) &&
              iopTimerCount == 3U,
          "IOP timer receives three cycles from 25 EE cycles across two runner batches");

    check(wrappedRun.iopInstructionsExecuted == 3U &&
              wrappedRun.iopExceptions == 0U &&
              wrappedRun.iopStartPc == 0xBFC00000U &&
              wrappedRun.iopEndPc == 0xBFC0000CU &&
              system.iopInterpreter()->state().branchPending &&
              system.iopInterpreter()->state().branchTarget == 0xBFC00010U,
          "R3000A retires one instruction per delivered IOP clock in the shared BIOS");

    // The timer event must become visible before the IOP CPU samples IRQ at
    // the same clock boundary, preventing an extra instruction from retiring.
    constexpr std::uint32_t iopAddiuR5Seven =
        (0x09U << 26U) | (5U << 16U) | 7U;
    check(iopBus.write32(0U, iopAddiuR5Seven),
          "write a synthetic IOP instruction for synchronized IRQ testing");
    check(iopBus.write32(droidsx2::core::ps2::IopTimers::kTimerBases[0], 0U) &&
              iopBus.write32(droidsx2::core::ps2::IopTimers::kTimerBases[0] +
                                 droidsx2::core::ps2::IopTimers::kTargetOffset, 1U) &&
              iopBus.write32(droidsx2::core::ps2::IopTimers::kTimerBases[0] +
                                 droidsx2::core::ps2::IopTimers::kModeOffset,
                             1U << 4U),
          "configure IOP timer 0 to raise a compare interrupt on its next tick");
    check(iopBus.write32(droidsx2::core::ps2::IopInterruptController::kMaskAddress,
                         1U << 4U) &&
              iopBus.write8(droidsx2::core::ps2::IopInterruptController::kControlAddress,
                            1U),
          "enable timer 0 at the IOP interrupt controller");
    auto& iopState = system.iopInterpreter()->stateForTesting();
    iopState.pc = 0x80000000U;
    iopState.branchPending = false;
    iopState.delayedLoadPending = false;
    iopState.cop0[12] = (1U << 10U) | 1U; // IE + hardware interrupt 2 mask.
    iopState.gpr[5] = 0U;
    const auto iopInterruptRun = system.runInstructions(8U);
    check(iopInterruptRun.iopCyclesAdvanced == 1U &&
              iopInterruptRun.iopInstructionsExecuted == 0U &&
              iopInterruptRun.iopExceptions == 1U &&
              iopInterruptRun.lastIopStep.status ==
                  droidsx2::core::ps2::IopStepStatus::Exception &&
              iopInterruptRun.lastIopStep.exceptionCode ==
                  droidsx2::core::ps2::IopExceptionCode::Interrupt &&
              iopInterruptRun.iopEndPc == 0x80000080U &&
              system.iopInterpreter()->state().gpr[5] == 0U,
          "IOP timer IRQ is sampled before the next R3000A instruction retires");

    const auto invalidZero = system.runInstructions(0U);
    check(invalidZero.reason == droidsx2::core::ps2::EeRunStopReason::InvalidInstructionLimit,
          "bounded runner rejects a zero instruction limit");
    const auto invalidLarge = system.runInstructions(
        droidsx2::core::ps2::Ps2System::kMaximumInstructionsPerCall + 1U);
    check(invalidLarge.reason == droidsx2::core::ps2::EeRunStopReason::InvalidInstructionLimit,
          "bounded runner rejects a request above its hard safety cap");

    system.cop0()->writeRegister(
        droidsx2::core::ps2::EeCop0::Status,
        system.cop0()->readRegister(droidsx2::core::ps2::EeCop0::Status) &
            ~droidsx2::core::ps2::EeCop0::kStatusErl);
    system.interpreter()->stateForTesting().pc = 0xBFC00014U;
    const auto exceptionRun = system.runInstructions(1U);
    check(exceptionRun.reason == droidsx2::core::ps2::EeRunStopReason::Exception &&
              exceptionRun.lastStep.exception.entered &&
              exceptionRun.endPc == 0xBFC00380U,
          "bounded runner stops at BREAK and reports the bootstrap exception vector");
    check(exceptionRun.recentTraceCount == 1U &&
              exceptionRun.recentTrace[0].pc == 0xBFC00014U &&
              exceptionRun.recentTrace[0].status ==
                  droidsx2::core::ps2::EeStepStatus::Exception,
          "exception trace includes the faulting instruction and its address");
    check((system.cop0()->readRegister(droidsx2::core::ps2::EeCop0::Cause) >> 2U & 0x1FU) == 9U,
          "bounded runner leaves the correct Breakpoint exception code in COP0");

    system.shutdown();
    check(!system.isInitialized(), "system leaves the initialized state on shutdown");
    check(!system.hasBios(), "shutdown releases the loaded BIOS image");
    check(system.memory() == nullptr && system.cop0() == nullptr &&
              system.memoryBus() == nullptr && system.iopInterpreter() == nullptr &&
              system.interpreter() == nullptr,
          "shutdown releases both CPU interpreters before their shared memory resources");
    std::remove(path.c_str());
}

void testTlbBasicTranslationAndAsid() {
    droidsx2::core::ps2::EeTlb tlb;
    droidsx2::core::ps2::EeTlbEntry entry{};
    entry.entryHi = 0x00400025U; // VPN2 0x00400000, ASID 0x25.
    entry.entryLo0 = (0x2U << 6U) | (3U << 3U) | 0x6U; // PFN 2, cached, valid/dirty, ASID-specific.
    entry.entryLo1 = (0x5U << 6U) | (3U << 3U) | 0x6U; // PFN 5, valid/dirty.
    check(tlb.writeIndexed(7U, entry), "write a 4 KiB TLB entry");
    check(tlb.probe(0x00400038U, 0x25U) == 7U, "TLBP finds matching ASID");
    check(tlb.probe(0x00400038U, 0x26U) == droidsx2::core::ps2::EeTlb::kProbeFailure,
          "TLBP rejects a mismatched ASID when entry is not global");

    const auto even = tlb.translate(0x00400038U, 0x25U,
                                    droidsx2::core::ps2::EeTlbAccess::Read);
    check(even.succeeded() && even.physicalAddress == 0x00002038U,
          "even TLB page translates PFN and page offset");
    check(even.cacheMode == 3U && even.index == 7U,
          "translation reports cache mode and entry index");

    const auto odd = tlb.translate(0x00401028U, 0x25U,
                                   droidsx2::core::ps2::EeTlbAccess::Execute);
    check(odd.succeeded() && odd.physicalAddress == 0x00005028U,
          "odd TLB page uses EntryLo1");
    check(tlb.translate(0x00400000U, 0x26U,
                        droidsx2::core::ps2::EeTlbAccess::Read).fault ==
              droidsx2::core::ps2::EeTlbFault::Miss,
          "translation reports an ASID miss");
}

void testTlbVariablePageAndPermissions() {
    droidsx2::core::ps2::EeTlb tlb;
    droidsx2::core::ps2::EeTlbEntry entry{};
    entry.pageMask = 0x00006000U; // PageMask.Mask = 0x3 => 16 KiB pages.
    entry.entryHi = 0x00800009U;
    entry.entryLo0 = (0x4U << 6U) | 0x2U; // valid, clean, uncached.
    entry.entryLo1 = (0x8U << 6U) | 0x2U;
    check(tlb.writeIndexed(1U, entry), "accept a supported variable page mask");

    const auto even = tlb.translate(0x00801234U, 0x09U,
                                    droidsx2::core::ps2::EeTlbAccess::Read);
    check(even.succeeded() && even.physicalAddress == 0x00005234U,
          "variable-sized even page translates correctly");
    const auto odd = tlb.translate(0x00805234U, 0x09U,
                                   droidsx2::core::ps2::EeTlbAccess::Read);
    check(odd.succeeded() && odd.physicalAddress == 0x00009234U,
          "variable-sized odd page translates correctly");
    check(tlb.translate(0x00801234U, 0x09U,
                        droidsx2::core::ps2::EeTlbAccess::Write).fault ==
              droidsx2::core::ps2::EeTlbFault::Modified,
          "write to a clean TLB page reports a modified fault");
    check(!tlb.writeIndexed(2U, {0x00004000U, 0U, 0U, 0U}),
          "reject a non-contiguous PageMask encoding");
}

void testTlbGlobalInvalidAndScratchpad() {
    droidsx2::core::ps2::EeTlb tlb;
    droidsx2::core::ps2::EeTlbEntry global{};
    global.entryHi = 0x01000011U;
    global.entryLo0 = (0x10U << 6U) | 0x3U; // global + valid, clean.
    global.entryLo1 = (0x11U << 6U) | 0x3U;
    check(tlb.writeIndexed(0U, global), "write a global TLB entry");
    check(tlb.probe(0x01000040U, 0x99U) == 0U,
          "global match ignores the ASID only when both halves are global");

    droidsx2::core::ps2::EeTlbEntry invalid{};
    invalid.entryHi = 0x02000011U;
    invalid.entryLo0 = 0U;
    invalid.entryLo1 = 0x20U << 6U;
    check(tlb.writeIndexed(2U, invalid), "write an invalid TLB page entry");
    check(tlb.translate(0x02000000U, 0x11U,
                        droidsx2::core::ps2::EeTlbAccess::Read).fault ==
              droidsx2::core::ps2::EeTlbFault::Invalid,
          "invalid TLB page reports an invalid fault");

    droidsx2::core::ps2::EeTlbEntry scratch{};
    scratch.entryHi = 0x70000000U | 0x33U;
    scratch.entryLo0 = 1U << 31U; // SPR mapping.
    check(tlb.writeIndexed(3U, scratch), "write an aligned scratchpad TLB entry");
    const auto translated = tlb.translate(0x70003FF0U, 0x33U,
                                          droidsx2::core::ps2::EeTlbAccess::Write);
    check(translated.succeeded() && translated.scratchpad &&
              translated.physicalAddress == 0x70003FF0U,
          "scratchpad entry maps the full 16 KiB scratchpad window");
}

void testTlbReadWriteAndReset() {
    droidsx2::core::ps2::EeTlb tlb;
    droidsx2::core::ps2::EeTlbEntry source{};
    source.entryHi = 0x03000042U;
    source.entryLo0 = 0x11BU; // Supported C=3 cache mode for raw register round-trip.
    check(tlb.writeIndexed(47U, source), "write the final TLB entry");
    droidsx2::core::ps2::EeTlbEntry result{};
    check(tlb.readIndexed(47U, result) && result.entryHi == source.entryHi &&
              result.entryLo0 == source.entryLo0,
          "TLBR returns stored architectural registers");
    check(!tlb.writeIndexed(48U, source), "reject TLB index outside 48 entries");
    check(!tlb.readIndexed(48U, result), "reject TLBR index outside 48 entries");
    tlb.reset();
    check(tlb.probe(0x03000000U, 0x42U) == droidsx2::core::ps2::EeTlb::kProbeFailure,
          "TLB reset clears all entries");
}

void testUnmappedAndReset() {
    EeMemory memory;
    std::uint8_t byte = 0;
    check(!memory.read8(0x10000000U, byte), "MMIO is not exposed as ordinary RAM");
    check(!memory.write8(0x10000000U, 0xFFU), "unimplemented MMIO writes fail explicitly");

    check(memory.write8(0x00100000U, 0xA5U), "RAM setup before reset");
    check(memory.write8(EeMemory::kScratchpadBase, 0x5AU), "scratchpad setup before reset");
    memory.reset();
    check(memory.read8(0x00100000U, byte) && byte == 0U, "reset clears EE RAM");
    check(memory.read8(EeMemory::kScratchpadBase, byte) && byte == 0U,
          "reset clears scratchpad");
}
} // namespace

int main() {
    testRamAliasesAndWidths();
    testCodePageGenerations();
    testScratchpad();
    testRegionEndBoundsAndAddressWrap();
    testBiosReadOnlyAliases();
    testSystemLifecycle();
    testTlbBasicTranslationAndAsid();
    testTlbVariablePageAndPermissions();
    testTlbGlobalInvalidAndScratchpad();
    testTlbReadWriteAndReset();
    testUnmappedAndReset();

    if (failures != 0) {
        std::cerr << failures << " native test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE memory tests passed.\n";
    return 0;
}
