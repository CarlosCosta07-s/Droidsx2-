#include "droidsx2/core/ps2/ee_interpreter.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <cstdint>
#include <iostream>

namespace {
using namespace droidsx2::core::ps2;
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

std::uint32_t encodeI(std::uint32_t opcode,
                      std::uint32_t rs,
                      std::uint32_t rt,
                      std::int16_t immediate) {
    return (opcode << 26U) | (rs << 21U) | (rt << 16U) |
           static_cast<std::uint16_t>(immediate);
}

std::uint32_t encodeR(std::uint32_t rs,
                      std::uint32_t rt,
                      std::uint32_t rd,
                      std::uint32_t shift,
                      std::uint32_t function) {
    return (rs << 21U) | (rt << 16U) | (rd << 11U) |
           (shift << 6U) | function;
}

void writeProgram(EeMemory& memory, std::uint32_t physicalBase,
                  const std::uint32_t* program, std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        check(memory.write32(physicalBase + static_cast<std::uint32_t>(index * 4U),
                             program[index]),
              "write one instruction into test RAM");
    }
}

void testIntegerArithmeticAndZeroRegister() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeI(0x09U, 0U, 1U, 21),             // ADDIU r1,r0,21
        encodeI(0x09U, 1U, 2U, -6),             // ADDIU r2,r1,-6
        encodeR(1U, 2U, 3U, 0U, 0x21U),         // ADDU r3,r1,r2
        encodeR(0U, 3U, 4U, 1U, 0x00U),         // SLL r4,r3,1
        encodeI(0x0DU, 4U, 5U, 0x00FF),         // ORI r5,r4,0xFF
        encodeI(0x0CU, 5U, 6U, 0x000F)          // ANDI r6,r5,0xF
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    for (std::size_t i = 0; i < sizeof(program) / sizeof(program[0]); ++i) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "integer instruction executes without exception");
    }

    const auto& state = interpreter.state();
    check(state.gpr[1].low == 21U, "ADDIU writes the sign-extended 32-bit result");
    check(state.gpr[2].low == 15U, "ADDIU handles a negative immediate");
    check(state.gpr[3].low == 36U, "ADDU adds 32-bit operands");
    check(state.gpr[4].low == 72U, "SLL shifts and sign-extends the 32-bit result");
    check(state.gpr[5].low == 0xFFU, "ORI combines an immediate");
    check(state.gpr[6].low == 0xFU, "ANDI masks an immediate");
    check(state.gpr[0].low == 0U, "GPR zero remains immutable");
    check(state.instructionsExecuted == 6U, "instruction counter advances per executed instruction");
}

void testBranchDelaySlot() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeI(0x09U, 0U, 1U, 1),              // ADDIU r1,r0,1
        encodeI(0x04U, 1U, 1U, 2),              // BEQ r1,r1,+2 -> 0x80000010
        encodeI(0x09U, 0U, 2U, 22),             // delay slot: ADDIU r2,r0,22
        encodeI(0x09U, 0U, 2U, 99),             // skipped by branch
        encodeI(0x09U, 0U, 3U, 33)              // target
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    interpreter.step();
    const auto branch = interpreter.step();
    check(branch.status == EeStepStatus::Executed &&
              interpreter.state().branchPending &&
              interpreter.state().pc == 0x80000008U,
          "taken branch schedules one delay-slot instruction");
    const auto delay = interpreter.step();
    check(delay.status == EeStepStatus::Executed &&
              !interpreter.state().branchPending &&
              interpreter.state().pc == 0x80000010U,
          "delay slot executes before branch target");
    interpreter.step();

    check(interpreter.state().gpr[2].low == 22U,
          "branch delay-slot instruction executes");
    check(interpreter.state().gpr[3].low == 33U,
          "instruction at branch target executes");
}

void testMemoryLoadsStoresAndAddressExceptions() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    check(memory.write32(0x00100000U, 0xFFFFFFFEU), "seed data for load/store test");
    const std::uint32_t program[] = {
        encodeI(0x0FU, 0U, 1U, static_cast<std::int16_t>(0x8010U)), // LUI r1,0x8010
        encodeI(0x23U, 1U, 2U, 0),                                  // LW r2,0(r1)
        encodeI(0x2BU, 1U, 2U, 4),                                  // SW r2,4(r1)
        encodeI(0x24U, 1U, 3U, 0)                                   // LBU r3,0(r1)
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    for (int i = 0; i < 4; ++i) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "load/store instruction executes");
    }
    std::uint32_t stored = 0;
    check(interpreter.state().gpr[2].low == 0xFFFFFFFFFFFFFFFEULL,
          "LW sign-extends its 32-bit value");
    check(interpreter.state().gpr[3].low == 0xFEU,
          "LBU zero-extends its byte");
    check(memory.read32(0x00100004U, stored) && stored == 0xFFFFFFFEU,
          "SW writes the low 32 bits through KSEG0");

    interpreter.stateForTesting().pc = 0x80000020U;
    check(memory.write32(0x20U, encodeI(0x23U, 0U, 4U, 0x0002)),
          "write an intentionally misaligned LW");
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    const auto fault = interpreter.step();
    check(fault.status == EeStepStatus::Exception &&
              fault.memoryFault == EeMemoryFault::AddressError,
          "misaligned LW raises an address exception through the bus");
    check(interpreter.state().pc == 0xBFC00380U &&
              cop0.readRegister(EeCop0::BadVAddr) == 2U,
          "address exception enters BEV general vector and records BadVAddr");
}

void testBiosStoreDoublewordToGsSmode1() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    constexpr std::uint64_t biosVideoMode = 0x0000000740834504ULL;
    constexpr std::uint64_t gsSmode1 = 0xFFFFFFFFB2000010ULL;
    const std::uint32_t storeDoubleword = encodeI(0x3FU, 7U, 3U, 0); // SD r3,0(r7)
    writeProgram(memory, 0U, &storeDoubleword, 1U);
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[7].low = gsSmode1;
    interpreter.stateForTesting().gpr[3].low = biosVideoMode;

    const auto result = interpreter.step();
    check(result.status == EeStepStatus::Executed &&
              result.memoryFault == EeMemoryFault::None,
          "BIOS SD instruction to GS SMODE1 completes without a data-bus exception");

    std::uint64_t csrReadback = 0U;
    const auto readback = bus.read64(0xB2000010U, csrReadback);
    check(readback.succeeded() && readback.physicalAddress == 0x12000010U &&
              csrReadback == 0x551B4000ULL,
          "post-write GS access follows the CSR readback behavior rather than echoing SMODE1");
}

void testBiosToolBoardIdProbeUsesIopPage3() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeI(0x0FU, 0U, 2U, static_cast<std::int16_t>(0xBF80U)), // LUI v0,0xBF80
        encodeI(0x0DU, 2U, 2U, 0x3204),                            // ORI v0,v0,0x3204
        encodeI(0x24U, 2U, 3U, 0)                                 // LBU v1,0(v0)
    };
    writeProgram(memory, 0U, program, 3U);
    interpreter.stateForTesting().pc = 0x80000000U;

    check(interpreter.step().status == EeStepStatus::Executed,
          "BIOS TOOL probe constructs the virtual IOP page-3 address");
    check(interpreter.step().status == EeStepStatus::Executed,
          "BIOS TOOL probe finishes the 0xBF803204 address");
    const auto boardIdRead = interpreter.step();
    check(boardIdRead.status == EeStepStatus::Executed &&
              boardIdRead.memoryFault == EeMemoryFault::None,
          "BIOS LBU against the IOP TOOL board ID completes without a bus exception");
    check(interpreter.state().gpr[2].low == 0xFFFFFFFFBF803204ULL,
          "BIOS probe preserves the sign-extended KSEG1 base register");
    check(interpreter.state().gpr[3].low == 0x7CU,
          "BIOS LBU receives the PCSX2-compatible TOOL board ID value");
}

void testBusErrorReportsFaultAddress() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t loadByte = encodeI(0x24U, 1U, 3U, 0); // LBU r3,0(r1)
    check(memory.write32(0U, loadByte), "write LBU used by bus-error diagnostic test");
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0xB0002000U;

    const auto fault = interpreter.step();
    check(fault.status == EeStepStatus::Exception &&
              fault.memoryFault == EeMemoryFault::BusError,
          "unmapped KSEG1 data read raises a data-bus exception");
    check(fault.faultVirtualAddress == 0xB0002000U &&
              fault.faultPhysicalAddress == 0x10002000U,
          "bus exception preserves virtual and translated physical fault addresses");
    check(fault.memoryAccessWidth == 1U &&
              fault.memoryAccess == EeTlbAccess::Read,
          "bus exception preserves the actual failing access width and direction");
    check(((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 7U,
          "unmapped data read reports the architectural DBE exception code");
}

void testTlbMissDuringBranchDelay() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeI(0x04U, 0U, 0U, 1),               // BEQ r0,r0,+1
        encodeI(0x23U, 0U, 2U, 0x4000)           // delay slot: LW r2,0x4000(r0)
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    interpreter.step();
    const auto fault = interpreter.step();
    check(fault.status == EeStepStatus::Exception &&
              fault.inBranchDelaySlot &&
              fault.memoryFault == EeMemoryFault::TlbMiss,
          "TLB miss in delay slot enters an exception");
    check(cop0.readRegister(EeCop0::Epc) == 0x80000000U &&
              (cop0.readRegister(EeCop0::Cause) & EeCop0::kCauseBranchDelay) != 0U,
          "delay-slot fault records branch PC and Cause.BD");
    check(interpreter.state().pc == 0xBFC00200U,
          "delay-slot TLB miss enters bootstrap refill vector");
}

void testCop0MovesAndEret() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t mtc0Status =
        (0x10U << 26U) | (0x04U << 21U) | (1U << 16U) | (12U << 11U);
    const std::uint32_t mfc0Status =
        (0x10U << 26U) | (0x00U << 21U) | (2U << 16U) | (12U << 11U);
    const std::uint32_t eret =
        (0x10U << 26U) | (0x10U << 21U) | 0x18U;
    const std::uint32_t program[] = {mtc0Status, mfc0Status, eret};
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0x70400000U;
    cop0.writeRegister(EeCop0::Epc, 0x80001234U);

    check(interpreter.step().status == EeStepStatus::Executed,
          "MTC0 writes Status through the Droidsx2 COP0 bank");
    check((cop0.readRegister(EeCop0::Status) & EeCop0::kStatusErl) == 0U,
          "MTC0 clears ERL for the normal exception level");
    check(interpreter.step().status == EeStepStatus::Executed,
          "MFC0 reads Status into a GPR");
    check(interpreter.state().gpr[2].low == 0x70400000U,
          "MFC0 sign-extends the COP0 register value");
    const auto returned = interpreter.step();
    check(returned.status == EeStepStatus::Executed &&
              interpreter.state().pc == 0x80001234U,
          "ERET instruction transfers control to EPC");
}

void testQuadwordAndUnalignedMemoryOperations() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    check(memory.write64(0x00100020U, 0x0123456789ABCDEFULL), "seed low lane for LQ");
    check(memory.write64(0x00100028U, 0xFEDCBA9876543210ULL), "seed high lane for LQ");
    const std::uint32_t quadProgram[] = {
        encodeI(0x1EU, 1U, 2U, 0), // LQ, address silently aligned down
        encodeI(0x1FU, 1U, 2U, 0)  // SQ, address silently aligned down
    };
    writeProgram(memory, 0U, quadProgram, 2U);
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0x8010002BU;
    check(interpreter.step().status == EeStepStatus::Executed, "LQ executes");
    check(interpreter.state().gpr[2].low == 0x0123456789ABCDEFULL &&
              interpreter.state().gpr[2].high == 0xFEDCBA9876543210ULL,
          "LQ populates both 64-bit lanes of a 128-bit GPR");
    check(interpreter.step().status == EeStepStatus::Executed, "SQ executes");
    std::uint64_t low = 0U;
    std::uint64_t high = 0U;
    check(bus.read128(0x80100020U, low, high).succeeded() &&
              low == 0x0123456789ABCDEFULL &&
              high == 0xFEDCBA9876543210ULL,
          "SQ writes both lanes to the aligned physical quadword");

    check(memory.write32(0x00100000U, 0x44332211U), "seed LWL/LWR data");
    const std::uint32_t mergeLoadProgram[] = {
        encodeI(0x22U, 1U, 3U, 0), // LWL
        encodeI(0x26U, 1U, 4U, 1)  // LWR
    };
    writeProgram(memory, 0x100U, mergeLoadProgram, 2U);
    interpreter.stateForTesting().pc = 0x80000100U;
    interpreter.stateForTesting().gpr[1].low = 0x80100000U;
    interpreter.stateForTesting().gpr[3].low = 0xAABBCCDDU;
    interpreter.stateForTesting().gpr[4].low = 0xFEDCBA98AABBCCDDULL;
    check(interpreter.step().status == EeStepStatus::Executed, "LWL executes");
    check(interpreter.state().gpr[3].low == 0x11BBCCDDU,
          "LWL merges the left bytes and sign-extends its 32-bit result");
    check(interpreter.step().status == EeStepStatus::Executed, "LWR executes");
    check(interpreter.state().gpr[4].low == 0xFEDCBA98AA443322ULL,
          "LWR preserves unaffected bytes and the upper half of the destination");

    check(memory.write32(0x00100004U, 0x44332211U), "seed SWL/SWR data");
    const std::uint32_t mergeStoreProgram[] = {
        encodeI(0x2AU, 1U, 5U, 0), // SWL
        encodeI(0x2EU, 1U, 5U, 3)  // SWR
    };
    writeProgram(memory, 0x120U, mergeStoreProgram, 2U);
    interpreter.stateForTesting().pc = 0x80000120U;
    interpreter.stateForTesting().gpr[1].low = 0x80100004U;
    interpreter.stateForTesting().gpr[5].low = 0xAABBCCDDU;
    check(interpreter.step().status == EeStepStatus::Executed, "SWL executes");
    check(interpreter.step().status == EeStepStatus::Executed, "SWR executes");
    std::uint32_t mergedWord = 0U;
    check(memory.read32(0x00100004U, mergedWord) && mergedWord == 0xDD3322AAU,
          "SWL/SWR preserve bytes outside their little-endian merge masks");

    check(memory.write64(0x00100040U, 0x8877665544332211ULL), "seed LDL/LDR data");
    const std::uint32_t doubleLoadProgram[] = {
        encodeI(0x1AU, 1U, 6U, 0), // LDL
        encodeI(0x1BU, 1U, 7U, 1)  // LDR
    };
    writeProgram(memory, 0x140U, doubleLoadProgram, 2U);
    interpreter.stateForTesting().pc = 0x80000140U;
    interpreter.stateForTesting().gpr[1].low = 0x80100040U;
    interpreter.stateForTesting().gpr[6].low = 0xFFEEDDCCBBAA9988ULL;
    interpreter.stateForTesting().gpr[7].low = 0xFFEEDDCCBBAA9988ULL;
    check(interpreter.step().status == EeStepStatus::Executed, "LDL executes");
    check(interpreter.state().gpr[6].low == 0x11EEDDCCBBAA9988ULL,
          "LDL merges left doubleword bytes correctly");
    check(interpreter.step().status == EeStepStatus::Executed, "LDR executes");
    check(interpreter.state().gpr[7].low == 0xFF88776655443322ULL,
          "LDR merges right doubleword bytes correctly");
}

void testVariableShiftsConditionalMovesAndTrap() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeI(0x19U, 0U, 1U, 3),              // DADDIU r1,r0,3
        encodeI(0x19U, 0U, 2U, 5),              // DADDIU r2,r0,5
        encodeR(1U, 2U, 3U, 0U, 0x14U),         // DSLLV r3,r2,r1
        encodeR(1U, 3U, 4U, 0U, 0x16U),         // DSRLV r4,r3,r1
        encodeR(4U, 0U, 5U, 0U, 0x0AU),         // MOVZ r5,r4,r0
        encodeR(3U, 2U, 6U, 0U, 0x0BU),         // MOVN r6,r3,r2
        encodeR(1U, 2U, 0U, 0U, 0x30U),         // TGE r1,r2 (false)
        encodeI(0x01U, 1U, 0x08U, 4),           // TGEI r1,4 (false)
        encodeI(0x01U, 1U, 0x0EU, 2)            // TNEI r1,2 (trap)
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    for (int i = 0; i < 8; ++i) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "variable shift, conditional move and non-trapping comparison execute");
    }
    check(interpreter.state().gpr[3].low == 40U, "DSLLV performs a register-selected 64-bit shift");
    check(interpreter.state().gpr[4].low == 5U, "DSRLV performs a logical 64-bit shift");
    check(interpreter.state().gpr[5].low == 5U, "MOVZ copies when its test register is zero");
    check(interpreter.state().gpr[6].low == 40U, "MOVN copies when its test register is nonzero");

    const auto trap = interpreter.step();
    check(trap.status == EeStepStatus::Exception && trap.exception.entered &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 13U,
          "TNEI raises the R5900 Trap exception when its condition is true");
}

void testEiDiAndCacheHints() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t ei = (0x10U << 26U) | (0x10U << 21U) | 0x38U;
    const std::uint32_t di = (0x10U << 26U) | (0x10U << 21U) | 0x39U;
    const std::uint32_t program[] = {
        ei,
        di,
        encodeI(0x2FU, 1U, 0U, 0), // CACHE: not modeled
        encodeI(0x33U, 1U, 0U, 0)  // PREF: no-op
    };
    writeProgram(memory, 0U, program, 4U);
    interpreter.stateForTesting().pc = 0x80000000U;
    cop0.writeRegister(EeCop0::Status, 0x00000000U);

    check(interpreter.step().status == EeStepStatus::Executed, "EI executes");
    check((cop0.readRegister(EeCop0::Status) & (1U << 16U)) != 0U,
          "EI sets Status.EIE in kernel mode");
    check(interpreter.step().status == EeStepStatus::Executed, "DI executes");
    check((cop0.readRegister(EeCop0::Status) & (1U << 16U)) == 0U,
          "DI clears Status.EIE");
    check(interpreter.step().status == EeStepStatus::Executed, "CACHE is accepted as a deferred no-op");
    check(interpreter.step().status == EeStepStatus::Executed, "PREF is accepted as a deferred no-op");
}

void testRealResetProbeUsesEeProcessorId() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    // Mirrors the BIOS reset stub's architectural probe:
    // MFC0 k0,PRid; SLTI at,k0,0x59; BNE at,zero,+5; NOP;
    // LUI/ORI k0 with the supported EE startup continuation; JR k0; NOP.
    const std::uint32_t program[] = {
        (0x10U << 26U) | (26U << 16U) | (15U << 11U), // MFC0 k0,PRid
        0x00000000U,                                  // NOP
        encodeI(0x0AU, 26U, 1U, 0x0059),               // SLTI at,k0,0x59
        encodeI(0x05U, 1U, 0U, 5),                    // BNE at,zero,+5
        0x00000000U,                                  // delay slot
        encodeI(0x0FU, 0U, 26U, static_cast<std::int16_t>(0xBFC0U)), // LUI k0,0xBFC0
        encodeI(0x0DU, 26U, 26U, 0x0800),              // ORI k0,k0,0x0800
        encodeR(26U, 0U, 0U, 0U, 0x08U),               // JR k0
        0x00000000U                                   // delay slot
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    const auto readId = interpreter.step();
    check(readId.status == EeStepStatus::Executed &&
              interpreter.state().gpr[26].low == EeCop0::kEeProcessorId,
          "MFC0 reads the real EE PRid reset value into k0");

    for (int instruction = 0; instruction < 8; ++instruction) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "BIOS-style PRid probe and jump sequence executes");
    }
    check(interpreter.state().pc == 0xBFC00800U,
          "EE PRid value selects the expected non-fallback reset continuation");
    check(interpreter.state().gpr[1].low == 0U,
          "real EE PRid is not classified below the BIOS compatibility threshold");
}

void testBiosUsedPadduwMmi1Instruction() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    // Primary opcode 0x1C, MMI1 subtable (funct=0x28), PADDUW index 16.
    // This matches the BIOS reset words' MMI1[16] decoder path.
    const std::uint32_t padduw =
        (0x1CU << 26U) | (1U << 21U) | (2U << 16U) |
        (3U << 11U) | (16U << 6U) | 0x28U;
    check(memory.write32(0U, padduw), "write BIOS-used PADDUW into synthetic EE program");
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0xFFFFFFFF00000001ULL;
    interpreter.stateForTesting().gpr[1].high = 0x80000000FFFFFFFEULL;
    interpreter.stateForTesting().gpr[2].low = 0x0000000100000002ULL;
    interpreter.stateForTesting().gpr[2].high = 0x8000000000000001ULL;

    const auto result = interpreter.step();
    check(result.status == EeStepStatus::Executed,
          "PADDUW MMI1 instruction from the BIOS bootstrap stream executes");
    check(interpreter.state().gpr[3].low == 0xFFFFFFFF00000003ULL,
          "PADDUW saturates the first two unsigned 32-bit lanes independently");
    check(interpreter.state().gpr[3].high == 0xFFFFFFFFFFFFFFFFULL,
          "PADDUW saturates the upper two unsigned 32-bit lanes independently");
}

void testMmiSecondaryHiLoBankAndArithmetic() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 0U, 0x1AU), // DIV1
        encodeMmi(0U, 0U, 3U, 0x12U), // MFLO1
        encodeMmi(0U, 0U, 4U, 0x10U), // MFHI1
        encodeMmi(5U, 6U, 7U, 0x18U), // MULT1
        encodeMmi(8U, 9U, 10U, 0x19U), // MULTU1
        encodeMmi(11U, 0U, 0U, 0x11U), // MTHI1
        encodeMmi(12U, 0U, 0U, 0x13U), // MTLO1
        encodeMmi(0U, 0U, 13U, 0x12U), // MFLO1
        encodeMmi(0U, 0U, 14U, 0x10U), // MFHI1
        encodeMmi(8U, 9U, 15U, 0x20U), // MADD1
        encodeMmi(8U, 9U, 16U, 0x21U)  // MADDU1
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0xFFFFFFEAU; // -22
    interpreter.stateForTesting().gpr[2].low = 7U;
    interpreter.stateForTesting().gpr[5].low = 0xFFFFFFFEU; // -2
    interpreter.stateForTesting().gpr[6].low = 5U;
    interpreter.stateForTesting().gpr[8].low = 3U;
    interpreter.stateForTesting().gpr[9].low = 7U;
    interpreter.stateForTesting().gpr[11].low = 0x123456789ABCDEF0ULL;
    interpreter.stateForTesting().gpr[12].low = 0xFEDCBA9876543210ULL;

    for (int i = 0; i < 9; ++i) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "MMI secondary-bank instruction executes");
    }
    check(interpreter.state().lo.high == 0xFEDCBA9876543210ULL,
          "MTLO1 writes the upper LO lane independently of the primary LO bank");
    check(interpreter.state().hi.high == 0x123456789ABCDEF0ULL,
          "MTHI1 writes the upper HI lane independently of the primary HI bank");
    check(interpreter.state().gpr[3].low == 0xFFFFFFFFFFFFFFFDULL &&
              interpreter.state().gpr[4].low == 0xFFFFFFFFFFFFFFFFULL,
          "DIV1 then MFLO1/MFHI1 returns signed quotient and remainder");
    check(interpreter.state().gpr[7].low == 0xFFFFFFFFFFFFFFF6ULL,
          "MULT1 writes its sign-extended product into LO1 and Rd");
    check(interpreter.state().gpr[10].low == 21U,
          "MULTU1 writes its product into LO1 and Rd");
    check(interpreter.state().gpr[13].low == 0xFEDCBA9876543210ULL &&
              interpreter.state().gpr[14].low == 0x123456789ABCDEF0ULL,
          "MFLO1/MFHI1 transfer the secondary accumulator lanes");

    interpreter.stateForTesting().lo.high = 10U;
    interpreter.stateForTesting().hi.high = 1U;
    check(interpreter.step().status == EeStepStatus::Executed,
          "MADD1 executes with the secondary 64-bit accumulator");
    check(interpreter.state().gpr[15].low == 31U &&
              interpreter.state().lo.high == 31U &&
              interpreter.state().hi.high == 1U,
          "MADD1 accumulates the signed product in HI1/LO1");

    check(interpreter.step().status == EeStepStatus::Executed,
          "MADDU1 executes with the secondary 64-bit accumulator");
    check(interpreter.state().gpr[16].low == 52U &&
              interpreter.state().lo.high == 52U &&
              interpreter.state().hi.high == 1U,
          "MADDU1 accumulates the unsigned product in HI1/LO1");
}

void testBiosMmi3PorInstruction() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    // Exact BIOS word at ROM offset 0x0CCC: POR r2,r0,r0.
    check(memory.write32(0U, 0x700014A9U), "write exact BIOS MMI3 POR opcode");
    const std::uint32_t por =
        (0x1CU << 26U) | (1U << 21U) | (2U << 16U) |
        (3U << 11U) | (18U << 6U) | 0x29U;
    check(memory.write32(4U, por), "write POR with nonzero source registers");

    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[2].low = 0xFFFFFFFFFFFFFFFFULL;
    interpreter.stateForTesting().gpr[2].high = 0xFFFFFFFFFFFFFFFFULL;
    check(interpreter.step().status == EeStepStatus::Executed,
          "the exact BIOS POR r2,r0,r0 instruction executes");
    check(interpreter.state().gpr[2].low == 0U &&
              interpreter.state().gpr[2].high == 0U,
          "POR with zero-register operands clears both 64-bit destination lanes");

    interpreter.stateForTesting().gpr[1].low = 0x0F0F0F0F33333333ULL;
    interpreter.stateForTesting().gpr[1].high = 0xAAAAAAAA55555555ULL;
    interpreter.stateForTesting().gpr[2].low = 0xF0F0F0F0CCCCCCCCULL;
    interpreter.stateForTesting().gpr[2].high = 0x55555555AAAAAAAAULL;
    check(interpreter.step().status == EeStepStatus::Executed,
          "POR executes with nonzero 128-bit operands");
    check(interpreter.state().gpr[3].low == 0xFFFFFFFFFFFFFFFFULL &&
              interpreter.state().gpr[3].high == 0xFFFFFFFFFFFFFFFFULL,
          "POR ORs both low and high 64-bit lanes independently");
}
} // namespace

int main() {
    testIntegerArithmeticAndZeroRegister();
    testRealResetProbeUsesEeProcessorId();
    testBiosUsedPadduwMmi1Instruction();
    testMmiSecondaryHiLoBankAndArithmetic();
    testBiosMmi3PorInstruction();
    testBranchDelaySlot();
    testMemoryLoadsStoresAndAddressExceptions();
    testBiosToolBoardIdProbeUsesIopPage3();
    testBiosStoreDoublewordToGsSmode1();
    testBusErrorReportsFaultAddress();
    testQuadwordAndUnalignedMemoryOperations();
    testVariableShiftsConditionalMovesAndTrap();
    testEiDiAndCacheHints();
    testTlbMissDuringBranchDelay();
    testCop0MovesAndEret();

    if (failures != 0) {
        std::cerr << failures << " EE interpreter test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE interpreter tests passed.\n";
    return 0;
}
