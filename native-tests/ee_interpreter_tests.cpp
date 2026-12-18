#include "droidsx2/core/ps2/ee_interpreter.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"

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
} // namespace

int main() {
    testIntegerArithmeticAndZeroRegister();
    testBranchDelaySlot();
    testMemoryLoadsStoresAndAddressExceptions();
    testTlbMissDuringBranchDelay();
    testCop0MovesAndEret();

    if (failures != 0) {
        std::cerr << failures << " EE interpreter test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE interpreter tests passed.\n";
    return 0;
}
