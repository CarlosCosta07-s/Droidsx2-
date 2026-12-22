#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_interpreter.hpp"
#include "droidsx2/core/ps2/ee_intc.hpp"
#include "droidsx2/core/ps2/ee_dmac.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"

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

void testRawIntcAndDmacPendingCausePredicates() {
    using namespace droidsx2::core::ps2;

    check(EeIntc::hasPendingCpuInterruptCause(0x00000004U, 0x00000004U),
          "raw INTC gate accepts a status bit selected by INTC_MASK");
    check(!EeIntc::hasPendingCpuInterruptCause(0x00000004U, 0x00000002U),
          "raw INTC gate rejects a status bit excluded by INTC_MASK");
    check(EeIntc::hasPendingCpuInterruptCause(0x00100000U, 0x00100000U),
          "raw INTC gate preserves the pinned runtime's full-width bitwise contract");

    check(EeDmac::hasPendingCpuInterruptCause(0x00000008U, 0x00000008U),
          "raw DMAC gate accepts a status bit selected by the upper mask half");
    check(!EeDmac::hasPendingCpuInterruptCause(0x00000008U, 0x00000004U),
          "raw DMAC gate rejects a masked channel cause");
    check(EeDmac::hasPendingCpuInterruptCause(
              EeDmac::kBusErrorInterruptMask, 0U),
          "DMAC bus-error cause is pending independently of channel masks");
    check(!EeDmac::hasPendingCpuInterruptCause(0U, 0U),
          "raw DMAC gate rejects an empty status and mask");
}

void testIntcRegistersAndMasking() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    bus.raiseIntcInterrupt(2U);
    std::uint32_t value = 0U;
    check(bus.read32(0xB000F000U, value).succeeded() && value == (1U << 2U),
          "INTC_STAT latches source 2 independently of its mask");
    check(bus.pendingCpuInterruptMask() == 0U,
          "a pending but masked INTC source does not assert the CPU line");

    check(bus.write32(0xB000F010U, 1U << 2U).succeeded(),
          "INTC_MASK accepts a 32-bit toggle write");
    check(bus.read32(0xB000F010U, value).succeeded() && value == (1U << 2U),
          "INTC_MASK toggles the selected source on");
    check(bus.pendingCpuInterruptMask() == EeCop0::kStatusIntcEnable,
          "an unmasked INTC source asserts the distinct INTC CPU input");

    check(bus.write32(0xB000F010U, 1U << 2U).succeeded() &&
              bus.pendingCpuInterruptMask() == 0U,
          "a second INTC_MASK write toggles the source off");

    check(bus.write32(0xB000F010U, 1U << 2U).succeeded(),
          "re-enable source 2 before clearing its status");
    check(bus.write32(0xB000F000U, 1U << 2U).succeeded(),
          "INTC_STAT clears a latched source with write-one-to-clear");
    check(bus.read32(0xB000F000U, value).succeeded() && value == 0U &&
              bus.pendingCpuInterruptMask() == 0U,
          "cleared INTC_STAT no longer asserts the CPU input");

    bus.raiseIntcInterrupt(14U);
    check(bus.write8(0xB000F011U, 0x40U).succeeded(),
          "byte write to INTC_MASK selects source 14 through lane one");
    check(bus.pendingCpuInterruptMask() == EeCop0::kStatusIntcEnable,
          "subword INTC_MASK write updates the corresponding source bit");
    check(bus.write8(0xB000F001U, 0x40U).succeeded() &&
              bus.pendingCpuInterruptMask() == 0U,
          "subword INTC_STAT write clears source 14 through write-one-to-clear");
}

void testTimerEventsFeedIntc() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t timer0Count = 0xB0000000U;
    constexpr std::uint32_t timer0Mode = 0xB0000010U;
    constexpr std::uint32_t timer0Target = 0xB0000020U;
    check(bus.write32(timer0Target, 2U).succeeded() &&
              bus.write32(timer0Mode, 0x180U).succeeded(),
          "Timer 0 is configured to count and latch target interrupts");
    bus.advanceCycles(4U);
    check((bus.intcUnit().status() & (1U << 9U)) != 0U,
          "Timer 0 target event raises INTC source 9");

    check(bus.write32(0xB000F010U, 1U << 9U).succeeded(),
          "unmask Timer 0 in INTC_MASK");
    check(bus.pendingCpuInterruptMask() == EeCop0::kStatusIntcEnable,
          "unmasked Timer 0 event asserts the INTC CPU input");

    check(bus.write32(0xB000F000U, 1U << 9U).succeeded(),
          "acknowledge Timer 0 at the INTC while its local mode flag remains set");
    bus.advanceCycles(4U);
    check((bus.intcUnit().status() & (1U << 9U)) == 0U &&
              (bus.timers().mode(0U) & (1U << 10U)) != 0U,
          "a latched TargetReached mode flag does not re-raise INTC every cycle batch");

    check(bus.write32(timer0Mode, 0x580U).succeeded() &&
              bus.write32(timer0Count, 0U).succeeded() &&
              bus.write32(timer0Target, 2U).succeeded(),
          "clear the local target flag and re-arm the root counter");
    bus.advanceCycles(4U);
    check((bus.intcUnit().status() & (1U << 9U)) != 0U,
          "a new TargetReached transition raises Timer 0 again after re-arming");
}

void testAllTimerOverflowSourcesReachTheirMatchingIntcBits() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t kKseg1Base = 0xA0000000U;
    constexpr std::uint32_t kIntcStatus = 0xB000F000U;
    constexpr std::uint32_t kIntcMask = 0xB000F010U;

    for (std::uint8_t timer = 0U; timer < 4U; ++timer) {
        const std::uint32_t timerBase = kKseg1Base |
            (EeTimers::kCounterBase +
             static_cast<std::uint32_t>(timer) * EeTimers::kCounterStride);
        const std::uint32_t counter = timerBase;
        const std::uint32_t mode = timerBase + 0x10U;
        const std::uint32_t source = 9U + timer;
        const std::uint32_t sourceMask = 1U << source;

        check(bus.write32(counter, 0xFFFFU).succeeded() &&
                  bus.write32(mode, 0x280U).succeeded(),
              "configure a root counter for overflow IRQ");
        bus.advanceCycles(2U);
        check((bus.intcUnit().status() & sourceMask) != 0U,
              "each root counter overflow raises its own INTC source");

        check(bus.write32(kIntcMask, sourceMask).succeeded() &&
                  bus.pendingCpuInterruptMask() == EeCop0::kStatusIntcEnable,
              "each root counter source can independently assert the INTC line");
        check(bus.write32(kIntcStatus, sourceMask).succeeded() &&
                  bus.pendingCpuInterruptMask() == 0U,
              "each root counter source can be independently acknowledged");

        check(bus.write32(mode, 0xA80U).succeeded(),
              "clear the local OverflowReached flag before the next test");
        check((bus.timers().mode(timer) & (1U << 11U)) == 0U,
              "the local overflow flag acknowledges independently of INTC");
    }
}

void testDmacInterruptIsSeparateAndGated() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00002000U;
    check(memory.write64(source, 0U) && memory.write64(source + 8U, 0U),
          "seed one GIF DMA source qword");
    check(bus.write32(0xB000E000U, 1U).succeeded(),
          "enable DMAC before the interrupt test");
    check(bus.write32(0xB000E010U, 1U << 18U).succeeded(),
          "toggle the channel-2 completion interrupt mask");
    check(bus.write32(0xB000A010U, source).succeeded() &&
              bus.write32(0xB000A020U, 1U).succeeded() &&
              bus.write32(0xB000A000U, 0x101U).succeeded(),
          "complete a normal one-qword GIF DMA");
    check((bus.dmacUnit().status() & (1U << 2U)) != 0U,
          "GIF DMA completion latches CIS for channel 2");
    check(bus.pendingCpuInterruptMask() == EeCop0::kStatusDmacEnable,
          "masked-in DMAC completion asserts the separate DMAC CPU input");

    check(bus.write32(0xB000E000U, 0U).succeeded() &&
              bus.pendingCpuInterruptMask() == 0U,
          "clearing DMAE suppresses the DMAC CPU input without clearing CIS");
    check(bus.write32(0xB000E000U, 1U).succeeded() &&
              bus.pendingCpuInterruptMask() == EeCop0::kStatusDmacEnable,
          "re-enabling DMAE restores the still-pending DMAC CPU input");
    check(bus.write32(0xB000F590U, 1U << 16U).succeeded() &&
              bus.pendingCpuInterruptMask() == 0U,
          "the DMAC master-disable gate suppresses its CPU input");
    check(bus.write32(0xB000F590U, 0U).succeeded() &&
              bus.pendingCpuInterruptMask() == EeCop0::kStatusDmacEnable,
          "clearing master-disable restores the DMAC CPU input");
}

void testCop0HardwareInterruptEntry() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();

    constexpr std::uint32_t status =
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable |
        EeCop0::kStatusIntcEnable;
    check(cop0.writeRegister(EeCop0::Status, status),
          "enable IE, EIE and the INTC source gate");
    check(cop0.hardwareInterruptsEnabled(EeCop0::kStatusIntcEnable),
          "COP0 accepts the enabled INTC interrupt input");
    check(!cop0.hardwareInterruptsEnabled(EeCop0::kStatusDmacEnable),
          "COP0 keeps the DMAC input disabled when its Status gate is clear");

    constexpr std::uint32_t interruptedPc = 0x80001000U;
    const auto entered = cop0.enterHardwareInterrupt(
        EeCop0::kStatusIntcEnable, interruptedPc, false);
    check(entered.entered && entered.vectorAddress == 0x80000200U,
          "level-0 INTC interrupt selects the normal interrupt vector");
    check(cop0.readRegister(EeCop0::Cause) == EeCop0::kStatusIntcEnable,
          "Cause records the INTC IP bit while ExcCode remains zero");
    check(cop0.readRegister(EeCop0::Epc) == interruptedPc,
          "hardware interrupt records the next instruction in EPC");
    check((cop0.readRegister(EeCop0::Status) & EeCop0::kStatusExl) != 0U,
          "hardware interrupt sets EXL");

    cop0.reset();
    cop0.writeRegister(EeCop0::Status,
        EeCop0::kStatusBev | EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable | EeCop0::kStatusDmacEnable);
    const auto bootstrap = cop0.enterHardwareInterrupt(
        EeCop0::kStatusDmacEnable, interruptedPc, false);
    check(bootstrap.entered && bootstrap.vectorAddress == 0xBFC00400U,
          "BEV selects the bootstrap interrupt vector");

    cop0.reset();
    cop0.writeRegister(EeCop0::Status, status | EeCop0::kStatusExl);
    check(!cop0.hardwareInterruptsEnabled(EeCop0::kStatusIntcEnable),
          "EXL masks further level-0 hardware interrupt entry");
}

void testGsSignalAndFinishRespectGsImrBeforeRaisingIntc() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t gifFifo = 0xB0006000U;
    constexpr std::uint32_t gsCsr = 0xB2001000U;
    constexpr std::uint32_t gsImr = 0xB2001010U;
    constexpr std::uint32_t intcStat = 0xB000F000U;
    constexpr std::uint32_t intcMask = 0xB000F010U;
    constexpr std::uint64_t packedAdTag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);

    check(bus.write32(intcMask, 1U).succeeded(),
          "unmask the GS source in the EE INTC");
    check(bus.write128(gifFifo, packedAdTag, 0xEU).succeeded() &&
              bus.write128(
                  gifFifo, 0x123456789ABCDEF0ULL,
                  hardware_data::gs::kAdRegisterSignal).succeeded(),
          "send a packed A+D SIGNAL command through GIF Path 2");

    std::uint64_t csr = 0U;
    std::uint32_t intc = 0U;
    check(bus.read64(gsCsr, csr).succeeded() && (csr & 1U) != 0U,
          "GS SIGNAL status becomes pending after the A+D command");
    check(bus.read32(intcStat, intc).succeeded() && (intc & 1U) == 0U &&
              bus.pendingCpuInterruptMask() == 0U,
          "GS IMR masks SIGNAL before it can latch INTC source 0");

    check(bus.write64(gsImr, 0x7E00U).succeeded(),
          "clear SIGMSK while keeping FINISHMSK set");
    check(bus.read32(intcStat, intc).succeeded() && (intc & 1U) != 0U &&
              bus.pendingCpuInterruptMask() == EeCop0::kStatusIntcEnable,
          "unmasking a pending SIGNAL raises the GS INTC source");

    check(bus.write32(gsCsr, 1U).succeeded() &&
              bus.read64(gsCsr, csr).succeeded() && (csr & 1U) == 0U,
          "GS CSR SIGNAL status is cleared with write-one-to-clear");
    check(bus.read32(intcStat, intc).succeeded() && (intc & 1U) != 0U,
          "GS CSR acknowledgement does not implicitly clear INTC_STAT");
    check(bus.write32(intcStat, 1U).succeeded(),
          "acknowledge the latched GS source through INTC_STAT");

    check(bus.write128(gifFifo, packedAdTag, 0xEU).succeeded() &&
              bus.write128(
                  gifFifo, 0x0FEDCBA987654321ULL,
                  hardware_data::gs::kAdRegisterFinish).succeeded(),
          "send a packed A+D FINISH command through GIF Path 2");
    check(bus.read64(gsCsr, csr).succeeded() && (csr & (1U << 1U)) != 0U &&
              bus.read32(intcStat, intc).succeeded() && (intc & 1U) == 0U,
          "GS FINISH remains pending but masked by FINISHMSK");

    check(bus.write64(gsImr, 0x7C00U).succeeded(),
          "clear FINISHMSK while retaining the GS writable mask encoding");
    check(bus.read32(intcStat, intc).succeeded() && (intc & 1U) != 0U &&
              bus.pendingCpuInterruptMask() == EeCop0::kStatusIntcEnable,
          "unmasking pending FINISH raises the same GS INTC source");
    check(bus.write32(gsCsr, 1U << 1U).succeeded() &&
              bus.write32(intcStat, 1U).succeeded() &&
              bus.pendingCpuInterruptMask() == 0U,
          "GS FINISH and its INTC source can be acknowledged independently");
}

void testInterpreterDefersInterruptUntilAfterDelaySlot() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);
    interpreter.reset();

    constexpr std::uint32_t branchPhysical = 0x00001000U;
    constexpr std::uint32_t branchVirtual = 0x80001000U;
    constexpr std::uint32_t beqZeroZeroOffsetOne = 0x10000001U;
    check(memory.write32(branchPhysical, beqZeroZeroOffsetOne) &&
              memory.write32(branchPhysical + 4U, 0U),
          "seed a branch instruction and its delay-slot NOP");
    interpreter.stateForTesting().pc = branchVirtual;

    const auto branch = interpreter.step();
    check(branch.status == EeStepStatus::Executed &&
              interpreter.state().branchPending &&
              interpreter.state().pc == branchVirtual + 4U,
          "taken branch schedules its delay slot");

    cop0.writeRegister(EeCop0::Status,
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable |
        EeCop0::kStatusIntcEnable);
    check(bus.write32(0xB000F010U, 1U).succeeded(),
          "unmask INTC source 0 before raising the test interrupt");
    bus.raiseIntcInterrupt(0U);

    const auto delaySlot = interpreter.step();
    check(delaySlot.status == EeStepStatus::Executed &&
              delaySlot.inBranchDelaySlot &&
              interpreter.state().pc == branchVirtual + 8U,
          "pending hardware interrupt does not skip the branch delay slot");

    const auto interrupt = interpreter.step();
    check(interrupt.status == EeStepStatus::Exception &&
              interrupt.exception.vectorAddress == 0x80000200U,
          "pending hardware interrupt is accepted at the next instruction boundary");
    check(cop0.readRegister(EeCop0::Epc) == branchVirtual + 8U &&
              cop0.readRegister(EeCop0::Cause) == EeCop0::kStatusIntcEnable,
          "delay-slot retirement leaves the correct interrupt EPC and Cause");
}

} // namespace

int main() {
    testRawIntcAndDmacPendingCausePredicates();
    testIntcRegistersAndMasking();
    testTimerEventsFeedIntc();
    testAllTimerOverflowSourcesReachTheirMatchingIntcBits();
    testDmacInterruptIsSeparateAndGated();
    testCop0HardwareInterruptEntry();
    testGsSignalAndFinishRespectGsImrBeforeRaisingIntc();
    testInterpreterDefersInterruptUntilAfterDelaySlot();

    if (failures != 0) {
        std::cerr << failures << " EE interrupt test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE interrupt tests passed.\n";
    return 0;
}
