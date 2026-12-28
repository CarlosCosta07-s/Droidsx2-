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

std::uint32_t encodeCop1(std::uint32_t format,
                         std::uint32_t ft,
                         std::uint32_t fs,
                         std::uint32_t fd,
                         std::uint32_t function) {
    return (0x11U << 26U) | (format << 21U) | (ft << 16U) |
           (fs << 11U) | (fd << 6U) | function;
}

std::uint32_t encodeCop1Transfer(std::uint32_t operation,
                                 std::uint32_t rt,
                                 std::uint32_t fs) {
    return (0x11U << 26U) | (operation << 21U) |
           (rt << 16U) | (fs << 11U);
}

std::uint32_t encodeCop2Transfer(std::uint32_t operation,
                                 std::uint32_t rt,
                                 std::uint32_t fs) {
    return (0x12U << 26U) | (operation << 21U) |
           (rt << 16U) | (fs << 11U);
}

std::uint32_t encodeCop2Branch(std::uint32_t condition,
                               std::uint16_t offset) {
    return (0x12U << 26U) | (0x08U << 21U) |
           (condition << 16U) | offset;
}

std::uint32_t encodeVu0Macro(std::uint32_t mask,
                             std::uint32_t ft,
                             std::uint32_t fs,
                             std::uint32_t fd,
                             std::uint32_t function) {
    return (0x12U << 26U) |
           ((0x10U | (mask & 0x0FU)) << 21U) |
           ((ft & 0x1FU) << 16U) |
           ((fs & 0x1FU) << 11U) |
           ((fd & 0x1FU) << 6U) |
           (function & 0x3FU);
}

constexpr std::uint64_t signExtend32ForTest(std::uint32_t value) noexcept {
    return (value & 0x80000000U) != 0U
        ? (0xFFFFFFFF00000000ULL | value)
        : value;
}

void writeProgram(EeMemory& memory, std::uint32_t physicalBase,
                  const std::uint32_t* program, std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        check(memory.write32(physicalBase + static_cast<std::uint32_t>(index * 4U),
                             program[index]),
              "write one instruction into test RAM");
    }
}


void testEeShiftOperationsUseArchitecturalCountsAndSignExtension() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    auto& state = interpreter.stateForTesting();
    state.gpr[1].low = 1U;
    state.gpr[3].low = 31U;
    state.gpr[5].low = 0x80000000U;
    state.gpr[6].low = 1U;
    state.gpr[8].low = 31U;
    state.gpr[10].low = 1U;
    state.gpr[12].low = 0x8000000000000000ULL;
    state.gpr[15].low = 63U;
    state.gpr[16].low = 1U;

    const std::uint32_t program[] = {
        encodeR(0U, 1U, 2U, 31U, 0x00U),   // SLL r2,r1,31
        encodeR(3U, 1U, 4U, 0U, 0x04U),    // SLLV r4,r1,r3
        encodeR(6U, 5U, 7U, 0U, 0x06U),    // SRLV r7,r5,r6
        encodeR(8U, 5U, 9U, 0U, 0x07U),    // SRAV r9,r5,r8
        encodeR(0U, 10U, 11U, 31U, 0x38U), // DSLL r11,r10,31
        encodeR(0U, 10U, 20U, 0U, 0x3CU),  // DSLL32 r20,r10,0
        encodeR(0U, 12U, 13U, 0U, 0x3EU),  // DSRL32 r13,r12,0
        encodeR(0U, 12U, 14U, 0U, 0x3FU),  // DSRA32 r14,r12,0
        encodeR(0U, 12U, 21U, 5U, 0x3AU),  // DSRL r21,r12,5
        encodeR(0U, 12U, 22U, 6U, 0x3BU),  // DSRA r22,r12,6
        encodeR(15U, 16U, 17U, 0U, 0x14U), // DSLLV r17,r16,r15
        encodeR(15U, 12U, 18U, 0U, 0x16U), // DSRLV r18,r12,r15
        encodeR(15U, 12U, 19U, 0U, 0x17U)  // DSRAV r19,r12,r15
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    state.pc = 0x80000000U;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "EE shift instruction executes without exception");
    }

    const auto& result = interpreter.state();
    check(result.gpr[2].low == 0xFFFFFFFF80000000ULL,
          "SLL sign-extends its 32-bit result");
    check(result.gpr[4].low == 0xFFFFFFFF80000000ULL,
          "SLLV masks its variable shift count to five bits");
    check(result.gpr[7].low == 0x0000000040000000ULL,
          "SRLV uses a logical right shift and sign-extends positive result");
    check(result.gpr[9].low == 0xFFFFFFFFFFFFFFFFULL,
          "SRAV sign-fills the 32-bit negative operand");
    check(result.gpr[11].low == 0x0000000080000000ULL,
          "DSLL preserves the full 64-bit word result");
    check(result.gpr[20].low == 0x0000000100000000ULL,
          "DSLL32 shifts into the upper word");
    check(result.gpr[13].low == 0x0000000080000000ULL,
          "DSRL32 shifts the high word into the low word");
    check(result.gpr[14].low == 0xFFFFFFFF80000000ULL,
          "DSRA32 propagates the sign across the 32-bit boundary");
    check(result.gpr[21].low == 0x0400000000000000ULL,
          "DSRL performs a 64-bit logical immediate shift");
    check(result.gpr[22].low == 0xFE00000000000000ULL,
          "DSRA performs a 64-bit arithmetic immediate shift");
    check(result.gpr[17].low == 0x8000000000000000ULL,
          "DSLLV accepts the six-bit shift count");
    check(result.gpr[18].low == 1U,
          "DSRLV uses the complete six-bit shift count");
    check(result.gpr[19].low == 0xFFFFFFFFFFFFFFFFULL,
          "DSRAV propagates the sign for a variable shift of 63");
    check(result.gpr[0].low == 0U,
          "EE shifts never change the immutable zero register");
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

void testUnsignedWordArithmeticWrapAndSignExtension() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeI(0x0FU, 0U, 1U, 0x7FFF),          // LUI r1,0x7FFF
        encodeI(0x0DU, 1U, 1U, -1),              // ORI r1,r1,0xFFFF
        encodeI(0x09U, 1U, 2U, 1),               // ADDIU r2,r1,1 -> 0x80000000
        encodeR(2U, 2U, 3U, 0U, 0x21U),          // ADDU r3,r2,r2 -> 0
        encodeR(0U, 2U, 4U, 0U, 0x23U),          // SUBU r4,r0,r2 -> 0x80000000
        encodeI(0x09U, 0U, 5U, -1)               // ADDIU r5,r0,-1
    };
    writeProgram(memory, 0U, program,
                 sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "unsigned word operation executes without exception");
    }

    const auto& state = interpreter.state();
    check(state.gpr[1].low == 0x7FFFFFFFULL,
          "LUI plus ORI constructs the positive signed-word maximum");
    check(state.gpr[2].low == 0xFFFFFFFF80000000ULL,
          "ADDIU sign-extends the wrapped 32-bit result");
    check(state.gpr[3].low == 0U,
          "ADDU performs 32-bit wrap before sign extension");
    check(state.gpr[4].low == 0xFFFFFFFF80000000ULL,
          "SUBU sign-extends the wrapped negative word");
    check(state.gpr[5].low == 0xFFFFFFFFFFFFFFFFULL,
          "ADDIU sign-extends its negative immediate in word mode");
}

void testIntegerComparisonInstructions() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeR(1U, 2U, 4U, 0U, 0x2AU),         // SLT r4,r1,r2
        encodeR(2U, 1U, 5U, 0U, 0x2AU),         // SLT r5,r2,r1
        encodeR(3U, 2U, 6U, 0U, 0x2AU),         // SLT r6,r3,r2
        encodeR(1U, 2U, 7U, 0U, 0x2BU),         // SLTU r7,r1,r2
        encodeR(2U, 1U, 8U, 0U, 0x2BU),         // SLTU r8,r2,r1
        encodeI(0x0AU, 3U, 9U, 1),              // SLTI r9,r3,1
        encodeI(0x0AU, 2U, 10U, -1),             // SLTI r10,r2,-1
        encodeI(0x0BU, 1U, 11U, -1),             // SLTIU r11,r1,-1
        encodeI(0x0BU, 3U, 12U, -1),             // SLTIU r12,r3,-1
        encodeI(0x0BU, 0U, 13U, 1)              // SLTIU r13,r0,1
    };
    writeProgram(memory, 0U, program,
                 sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0x8000000000000000ULL;
    interpreter.stateForTesting().gpr[2].low = 0x7FFFFFFFFFFFFFFFULL;
    interpreter.stateForTesting().gpr[3].low = 0xFFFFFFFFFFFFFFFFULL;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "integer comparison instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[4].low == 1U && state.gpr[5].low == 0U &&
              state.gpr[6].low == 1U,
          "SLT handles negative/positive boundaries and equality ordering");
    check(state.gpr[7].low == 0U && state.gpr[8].low == 1U,
          "SLTU compares complete 64-bit unsigned register patterns");
    check(state.gpr[9].low == 1U && state.gpr[10].low == 0U,
          "SLTI uses a sign-extended signed immediate");
    check(state.gpr[11].low == 1U && state.gpr[12].low == 0U &&
              state.gpr[13].low == 1U,
          "SLTIU sign-extends its immediate before unsigned comparison");
}

void testSignedWordArithmetic() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeI(0x09U, 0U, 1U, -12),             // ADDIU r1,r0,-12
        encodeI(0x08U, 1U, 2U, 5),               // ADDI r2,r1,5 -> -7
        encodeR(1U, 2U, 3U, 0U, 0x20U),          // ADD r3,r1,r2 -> -19
        encodeR(2U, 1U, 4U, 0U, 0x22U),          // SUB r4,r2,r1 -> 5
        encodeR(1U, 2U, 5U, 0U, 0x21U),          // ADDU r5,r1,r2 -> -19
        encodeR(2U, 1U, 6U, 0U, 0x23U)           // SUBU r6,r2,r1 -> 5
    };
    writeProgram(memory, 0U, program,
                 sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "signed word arithmetic instruction executes");
    }

    check(interpreter.state().gpr[2].low == 0xFFFFFFFFFFFFFFF9ULL,
          "ADDI sign-extends the 32-bit result");
    check(interpreter.state().gpr[3].low == 0xFFFFFFFFFFFFFFEDULL,
          "ADD sign-extends the 32-bit result");
    check(interpreter.state().gpr[4].low == 5U,
          "SUB produces a positive signed word result");
    check(interpreter.state().gpr[5].low == 0xFFFFFFFFFFFFFFEDULL,
          "ADDU keeps 32-bit wrap and sign extension");
    check(interpreter.state().gpr[6].low == 5U,
          "SUBU keeps 32-bit wrap and sign extension");
}

void testSignedWordOverflowExceptions() {
    const auto runOverflow = [](std::uint32_t instruction,
                                std::uint64_t lhs,
                                std::uint64_t rhs,
                                const char* label) {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        cop0.writeRegister(EeCop0::Status,
            cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        check(memory.write32(0U, instruction),
              "write signed word overflow instruction");
        interpreter.stateForTesting().pc = 0x80000000U;
        interpreter.stateForTesting().gpr[1].low = lhs;
        interpreter.stateForTesting().gpr[2].low = rhs;
        interpreter.stateForTesting().gpr[3].low = 0xA55AA55AA55AA55AULL;

        const auto result = interpreter.step();
        check(result.status == EeStepStatus::Exception, label);
        check(((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 12U,
              "signed word overflow reports the R5900 Overflow exception");
        check(interpreter.state().gpr[3].low == 0xA55AA55AA55AA55AULL,
              "word overflow suppresses the destination GPR write");
    };

    runOverflow(encodeR(1U, 2U, 3U, 0U, 0x20U),
                0x7FFFFFFFULL, 1U,
                "ADD raises an exception at signed maximum plus one");
    runOverflow(encodeR(1U, 2U, 3U, 0U, 0x22U),
                0x80000000ULL, 1U,
                "SUB raises an exception below signed minimum");
    runOverflow(encodeI(0x08U, 1U, 3U, 1),
                0x7FFFFFFFULL, 0U,
                "ADDI raises an exception at signed maximum plus one");
}

void testSignedDoublewordOverflowExceptions() {
    const auto runOverflow = [](std::uint32_t instruction,
                                std::uint64_t lhs,
                                std::uint64_t rhs,
                                const char* label) {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        cop0.writeRegister(EeCop0::Status,
            cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        check(memory.write32(0U, instruction),
              "write signed doubleword overflow instruction");
        interpreter.stateForTesting().pc = 0x80000000U;
        interpreter.stateForTesting().gpr[1].low = lhs;
        interpreter.stateForTesting().gpr[2].low = rhs;
        interpreter.stateForTesting().gpr[3].low = 0xA55AA55AA55AA55AULL;

        const auto result = interpreter.step();
        check(result.status == EeStepStatus::Exception, label);
        check(((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 12U,
              "signed doubleword overflow reports the R5900 Overflow exception");
        check(interpreter.state().gpr[3].low == 0xA55AA55AA55AA55AULL,
              "overflow exception suppresses the destination GPR write");
    };

    runOverflow(encodeR(1U, 2U, 3U, 0U, 0x2CU),
                0x7FFFFFFFFFFFFFFFULL, 1U,
                "DADD raises an exception at signed maximum plus one");
    runOverflow(encodeR(1U, 2U, 3U, 0U, 0x2EU),
                0x8000000000000000ULL, 1U,
                "DSUB raises an exception below signed minimum");
    runOverflow(encodeI(0x18U, 1U, 3U, 1),
                0x7FFFFFFFFFFFFFFFULL, 0U,
                "DADDI raises an exception at signed maximum plus one");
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


void testCop0Mfc0ZeroRegisterSideEffects() {
    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        cop0.writeRegister(EeCop0::Status, 0U);
        constexpr std::uint32_t kPccr =
            (1U << 31U) | (1U << 2U) | (1U << 5U); // CTE, K0, event 1.
        cop0.writePerformanceRegister(0U, kPccr);
        cop0.writePerformanceRegister(1U, 100U);
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        const std::uint32_t mfc0Pcr0ToZero =
            (0x10U << 26U) | (1U << 11U) |
            (static_cast<std::uint32_t>(EeCop0::PerfCnt) << 11U);
        const std::uint32_t mfc0Pcr0ToR5 =
            (0x10U << 26U) | (5U << 16U) |
            (static_cast<std::uint32_t>(EeCop0::PerfCnt) << 11U) |
            (1U << 6U);
        const std::uint32_t program[] = {mfc0Pcr0ToZero, mfc0Pcr0ToR5};
        writeProgram(memory, 0U, program, 2U);
        interpreter.stateForTesting().pc = 0x80000000U;

        check(interpreter.step().status == EeStepStatus::Executed,
              "MFC0 PCR0 with Rt=$zero executes as an architectural no-write");
        check(interpreter.step().status == EeStepStatus::Executed,
              "MFC0 PCR0 to a nonzero GPR still executes");
        check(interpreter.state().gpr[5].low == 101U,
              "MFC0 PCR0 to $zero does not trigger an extra minimum-cycle update");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        const std::uint32_t mfc0CountToZero =
            (0x10U << 26U) |
            (static_cast<std::uint32_t>(EeCop0::Count) << 11U);
        check(memory.write32(0U, mfc0CountToZero),
              "write MFC0 Count with Rt=$zero into the test program");
        interpreter.stateForTesting().pc = 0x80000000U;
        cop0.advanceCycles(7U);
        check(interpreter.step().status == EeStepStatus::Executed,
              "MFC0 Count with Rt=$zero still executes");
        check(cop0.readRegister(EeCop0::Count) == 8U,
              "MFC0 Count updates Count and applies its minimum even when Rt is $zero");
    }
}

void testCop0PerformanceCounterMfc0Mtc0Selectors() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status, 0U);
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeCop0Move = [](std::uint32_t rs, std::uint32_t rt,
                                   std::uint32_t selector) noexcept {
        return (0x10U << 26U) | (rs << 21U) | (rt << 16U) |
               (static_cast<std::uint32_t>(EeCop0::PerfCnt) << 11U) |
               (selector << 6U);
    };
    const std::uint32_t program[] = {
        encodeCop0Move(0x04U, 1U, 0U), // MTC0 PCCR
        encodeCop0Move(0x04U, 2U, 2U), // Ignored reserved even selector
        encodeCop0Move(0x04U, 3U, 1U), // MTC0 PCR0
        encodeCop0Move(0x04U, 4U, 3U), // MTC0 PCR1
        encodeCop0Move(0x00U, 5U, 2U), // MFC0 PCCR through an even alias
        encodeCop0Move(0x00U, 6U, 5U), // MFC0 PCR0
        encodeCop0Move(0x00U, 7U, 7U)  // MFC0 PCR1
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0x00002468U;
    interpreter.stateForTesting().gpr[2].low = 0xFFFFFFFFU;
    interpreter.stateForTesting().gpr[3].low = 0x11223344U;
    interpreter.stateForTesting().gpr[4].low = 0x55667788U;

    for (std::size_t index = 0; index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "MFC0/MTC0 performance counter selector instruction executes");
    }

    check(interpreter.state().gpr[5].low == 0x00002468U,
          "MFC0 rd=25 even selector returns PCCR");
    check(interpreter.state().gpr[6].low == 0x11223344U,
          "MFC0 rd=25 selector five returns PCR0");
    check(interpreter.state().gpr[7].low == 0x55667788U,
          "MFC0 rd=25 selector seven returns PCR1");
    check(cop0.readRegister(EeCop0::PerfCnt) == 0x00002468U,
          "MTC0 rd=25 reserved selector does not overwrite PCCR");
}

void testCop0DebugRegisterAccessIsIgnored() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t mfc0Debug =
        (0x10U << 26U) | (0x00U << 21U) | (3U << 16U) | (24U << 11U);
    const std::uint32_t mtc0Debug =
        (0x10U << 26U) | (0x04U << 21U) | (1U << 16U) | (24U << 11U);
    const std::uint32_t program[] = {mfc0Debug, mtc0Debug};
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0xDEADBEEFU;
    interpreter.stateForTesting().gpr[3] = {0x123456789ABCDEF0ULL, 0x0FEDCBA987654321ULL};

    check(interpreter.step().status == EeStepStatus::Executed,
          "MFC0 debug register executes as a compatibility no-op");
    check(interpreter.state().gpr[3].low == 0x123456789ABCDEF0ULL &&
              interpreter.state().gpr[3].high == 0x0FEDCBA987654321ULL,
          "MFC0 debug register leaves the complete destination GPR unchanged");

    check(interpreter.step().status == EeStepStatus::Executed,
          "MTC0 debug register executes as a compatibility no-op");
    check(cop0.readRegister(24U) == 0U,
          "MTC0 debug register does not create writable COP0 state");
}

void testCop0CountMfc0AndMtc0Instructions() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t mtc0Count =
        (0x10U << 26U) | (0x04U << 21U) | (1U << 16U) |
        (static_cast<std::uint32_t>(EeCop0::Count) << 11U);
    const std::uint32_t mfc0Count =
        (0x10U << 26U) | (0x00U << 21U) | (2U << 16U) |
        (static_cast<std::uint32_t>(EeCop0::Count) << 11U);
    const std::uint32_t program[] = {mtc0Count, mfc0Count};
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 100U;

    cop0.advanceCycles(10U);
    check(interpreter.step().status == EeStepStatus::Executed,
          "MTC0 Count executes through the EE interpreter");
    check(cop0.readRegister(EeCop0::Count) == 100U,
          "MTC0 Count resets the Count cycle baseline");
    cop0.advanceCycles(1U);
    check(interpreter.step().status == EeStepStatus::Executed,
          "MFC0 Count executes through the EE interpreter");
    check(interpreter.state().gpr[2].low == 102U,
          "MFC0 Count returns event-updated cycles plus the reference minimum increment");
}

void testCop0TimerInterruptIsSampledAtInstructionBoundary() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        0x2401002AU, // ADDIU r1,r0,42; should not retire when timer IRQ is pending
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    cop0.writeRegister(
        EeCop0::Status,
        EeCop0::kStatusInterruptEnable |
        EeCop0::kStatusExtendedInterruptEnable |
        EeCop0::kStatusTimerInterruptEnable);
    cop0.writeRegister(EeCop0::Compare, 1U);
    cop0.advanceCycles(1U);

    const EeStepResult result = interpreter.step();
    check(result.status == EeStepStatus::Exception &&
              result.pcAfter == 0x80000200U,
          "pending Count/Compare timer is taken before the next EE instruction");
    check(interpreter.state().gpr[1].low == 0U &&
              cop0.readRegister(EeCop0::Epc) == 0x80000000U,
          "timer interrupt prevents the next instruction from retiring");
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

void testMmi0SignedSaturation() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);
    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | 0x08U;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 20U), // PADDSH
        encodeMmi(1U, 2U, 4U, 21U), // PSUBSH
        encodeMmi(5U, 6U, 7U, 24U), // PADDSB
        encodeMmi(5U, 6U, 8U, 25U)  // PSUBSB
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0x80007FFF80007FFFULL, 0x80007FFF80007FFFULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x00018000FFFF0001ULL, 0x00018000FFFF0001ULL
    };
    interpreter.stateForTesting().gpr[5] = {
        0x7F80FF01807F807FULL, 0x7F80FF01807F807FULL
    };
    interpreter.stateForTesting().gpr[6] = {
        0x80FF01020180FF01ULL, 0x80FF01020180FF01ULL
    };

    check(interpreter.step().status == EeStepStatus::Executed, "PADDSH executes");
    check(interpreter.state().gpr[3].low == 0x8001FFFF80007FFFULL &&
              interpreter.state().gpr[3].high == 0x8001FFFF80007FFFULL,
          "PADDSH clamps signed halfword overflow at both limits");

    check(interpreter.step().status == EeStepStatus::Executed, "PSUBSH executes");
    check(interpreter.state().gpr[4].low == 0x80007FFF80017FFEULL &&
              interpreter.state().gpr[4].high == 0x80007FFF80017FFEULL,
          "PSUBSH clamps signed halfword underflow and overflow");

    check(interpreter.step().status == EeStepStatus::Executed, "PADDSB executes");
    check(interpreter.state().gpr[7].low == 0xFF80000381FF807FULL &&
              interpreter.state().gpr[7].high == 0xFF80000381FF807FULL,
          "PADDSB clamps signed byte overflow in all sixteen lanes");

    check(interpreter.step().status == EeStepStatus::Executed, "PSUBSB executes");
    check(interpreter.state().gpr[8].low == 0x7F81FEFF807F817EULL &&
              interpreter.state().gpr[8].high == 0x7F81FEFF807F817EULL,
          "PSUBSB clamps signed byte underflow and overflow in all lanes");
}

void testMmi0ExtractPackAndColorConversion() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);
    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | 0x08U;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 18U), // PEXTLW
        encodeMmi(1U, 2U, 4U, 19U), // PPACW
        encodeMmi(1U, 2U, 5U, 22U), // PEXTLH
        encodeMmi(1U, 2U, 6U, 23U), // PPACH
        encodeMmi(1U, 2U, 7U, 26U), // PEXTLB
        encodeMmi(1U, 2U, 8U, 27U), // PPACB
        encodeMmi(0U, 11U, 12U, 30U), // PEXT5
        encodeMmi(0U, 12U, 13U, 31U)  // PPAC5
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0x0706050403020100ULL, 0x0F0E0D0C0B0A0908ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x1716151413121110ULL, 0x1F1E1D1C1B1A1918ULL
    };
    interpreter.stateForTesting().gpr[11] = {
        0x0000FFFF0000FFFFULL, 0x0000FFFF0000FFFFULL
    };

    for (std::size_t index = 0U; index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "MMI0 extraction, packing or color conversion instruction executes");
    }
    const auto& state = interpreter.state();
    check(state.gpr[3].low == 0x0302010013121110ULL &&
              state.gpr[3].high == 0x0706050417161514ULL,
          "PEXT LW interleaves low word lanes");
    check(state.gpr[4].low == 0x1B1A191813121110ULL &&
              state.gpr[4].high == 0x0B0A090803020100ULL,
          "PPACW packs even word lanes from Rt then Rs");
    check(state.gpr[5].low == 0x0302131201001110ULL &&
              state.gpr[5].high == 0x0706171605041514ULL,
          "PEXTLH interleaves low halfword lanes");
    check(state.gpr[6].low == 0x1D1C191815141110ULL &&
              state.gpr[6].high == 0x0D0C090805040100ULL,
          "PPACH packs even halfword lanes from Rt then Rs");
    check(state.gpr[7].low == 0x0313021201110010ULL &&
              state.gpr[7].high == 0x0717061605150414ULL,
          "PEXTLB interleaves low byte lanes");
    check(state.gpr[8].low == 0x1E1C1A1816141210ULL &&
              state.gpr[8].high == 0x0E0C0A0806040200ULL,
          "PPACB packs even byte lanes from Rt then Rs");
    check(state.gpr[12].low == 0x80F8F8F880F8F8F8ULL &&
              state.gpr[12].high == 0x80F8F8F880F8F8F8ULL,
          "PEXT5 expands each packed 5:5:5:1 word");
    check(state.gpr[13].low == 0x0000FFFF0000FFFFULL &&
              state.gpr[13].high == 0x0000FFFF0000FFFFULL,
          "PPAC5 reverses PEXT5 for full-range 5:5:5:1 words");
}

void testSpecialMultiplyAccumulate() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeSpecial = [](std::uint32_t rs,
                                  std::uint32_t rt,
                                  std::uint32_t rd,
                                  std::uint32_t function) noexcept {
        return (rs << 21U) | (rt << 16U) | (rd << 11U) | function;
    };
    const std::uint32_t program[] = {
        encodeSpecial(1U, 2U, 3U, 0x1CU), // MADD
        encodeSpecial(4U, 5U, 4U, 0x1DU)  // MADDU, Rd aliases Rs
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().lo = {
        0x00000000FFFFFFF0ULL, 0x1122334455667788ULL
    };
    interpreter.stateForTesting().hi = {
        0x0000000000000000ULL, 0x8877665544332211ULL
    };
    interpreter.stateForTesting().gpr[1] = {
        0xAAAABBBB00000003ULL, 0x0102030405060708ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xCCCCDDDD00000004ULL, 0x1112131415161718ULL
    };
    interpreter.stateForTesting().gpr[3] = {
        0xAAAAAAAA55555555ULL, 0xCAFEBABEDEADBEEFULL
    };

    check(interpreter.step().status == EeStepStatus::Executed,
          "MADD SPECIAL opcode executes");
    check(interpreter.state().lo.low == 0xFFFFFFFFFFFFFFFCULL &&
              interpreter.state().hi.low == 0U,
          "MADD accumulates a signed word product into the primary HI/LO pair");
    check(interpreter.state().gpr[3].low == 0xFFFFFFFFFFFFFFFCULL &&
              interpreter.state().gpr[3].high == 0xCAFEBABEDEADBEEFULL,
          "MADD writes the low GPR lane and preserves the upper 64 bits");

    interpreter.stateForTesting().lo.low = 0x0000000000000002ULL;
    interpreter.stateForTesting().hi.low = 0U;
    interpreter.stateForTesting().gpr[4] = {
        0x12345678FFFFFFFFULL, 0x0F0E0D0C0B0A0908ULL
    };
    interpreter.stateForTesting().gpr[5] = {
        0xABCDEF01FFFFFFFFULL, 0x1020304050607080ULL
    };

    check(interpreter.step().status == EeStepStatus::Executed,
          "MADDU SPECIAL opcode executes with aliased Rd and Rs");
    check(interpreter.state().lo.low == 0x0000000000000003ULL &&
              interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFEULL,
          "MADDU accumulates the unsigned word product with 64-bit wraparound");
    check(interpreter.state().gpr[4].low == 0x0000000000000003ULL &&
              interpreter.state().gpr[4].high == 0x0F0E0D0C0B0A0908ULL,
          "MADDU snapshots the source and preserves the destination upper lane");
}

void testMmiPmfhlPmthlTransfers() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodePmfhl = [](std::uint32_t rd,
                                std::uint32_t sa) noexcept {
        return (0x1CU << 26U) | (rd << 11U) | (sa << 6U) | 0x30U;
    };
    const auto encodePmthl = [](std::uint32_t rs) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | 0x31U;
    };
    const std::uint32_t program[] = {
        encodePmfhl(3U, 0U), // PMFHL.LW
        encodePmfhl(4U, 1U), // PMFHL.UW
        encodePmfhl(5U, 2U), // PMFHL.SLW
        encodePmfhl(6U, 3U), // PMFHL.LH
        encodePmfhl(7U, 4U), // PMFHL.SH
        encodePmthl(1U)      // PMTHL.LW
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().lo = {
        0x40000000FFFFFFFFULL, 0x0000000180000000ULL
    };
    interpreter.stateForTesting().hi = {
        0x800000007FFFFFFFULL, 0x80000001FFFFFFFFULL
    };
    interpreter.stateForTesting().gpr[1] = {
        0x0000000200000001ULL, 0x0000000400000003ULL
    };

    for (std::size_t i = 0U; i < sizeof(program) / sizeof(program[0]); ++i) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "PMFHL/PMTHL instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[3].low == 0x7FFFFFFFFFFFFFFFULL &&
              state.gpr[3].high == 0xFFFFFFFF80000000ULL,
          "PMFHL.LW interleaves the even LO and HI word lanes");
    check(state.gpr[4].low == 0x8000000040000000ULL &&
              state.gpr[4].high == 0x8000000100000001ULL,
          "PMFHL.UW interleaves the odd LO and HI word lanes");
    check(state.gpr[5].low == 0x000000007FFFFFFFULL &&
              state.gpr[5].high == 0xFFFFFFFF80000000ULL,
          "PMFHL.SLW saturates signed 64-bit HI:LO pairs to signed words");
    check(state.gpr[6].low == 0x0000FFFF0000FFFFULL &&
              state.gpr[6].high == 0x0001FFFF00010000ULL,
          "PMFHL.LH extracts alternating halfwords from HI and LO");
    check(state.gpr[7].low == 0x80007FFF7FFFFFFFULL &&
              state.gpr[7].high == 0x8000FFFF00018000ULL,
          "PMFHL.SH clamps signed word lanes to signed halfwords");
    check(state.lo.low == 0x4000000000000001ULL &&
              state.lo.high == 0x0000000100000003ULL,
          "PMTHL writes the selected source words to LO and preserves other lanes");
    check(state.hi.low == 0x8000000000000002ULL &&
              state.hi.high == 0x8000000100000004ULL,
          "PMTHL writes the selected source words to HI and preserves other lanes");
}

void testMmiPrimaryPackedShifts() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmiPrimary = [](std::uint32_t rt,
                                     std::uint32_t rd,
                                     std::uint32_t sa,
                                     std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rt << 16U) | (rd << 11U) |
               (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmiPrimary(1U, 2U, 1U, 0x34U),  // PSLLH
        encodeMmiPrimary(1U, 3U, 4U, 0x36U),  // PSRLH
        encodeMmiPrimary(1U, 4U, 4U, 0x37U),  // PSRAH
        encodeMmiPrimary(1U, 5U, 4U, 0x3CU),  // PSLLW
        encodeMmiPrimary(1U, 6U, 4U, 0x3EU),  // PSRLW
        encodeMmiPrimary(1U, 7U, 4U, 0x3FU),  // PSRAW
        encodeMmiPrimary(1U, 1U, 0U, 0x34U),  // PSLLH alias, zero shift
        encodeMmiPrimary(1U, 8U, 31U, 0x3CU), // PSLLW boundary
        encodeMmiPrimary(1U, 9U, 31U, 0x3EU), // PSRLW boundary
        encodeMmiPrimary(1U, 10U, 31U, 0x3FU),// PSRAW boundary
        encodeMmiPrimary(1U, 11U, 15U, 0x37U) // PSRAH boundary
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0x8001FEDC7FFF1234ULL, 0xFFFF80000001ABCDULL
    };

    for (std::size_t i = 0U; i < sizeof(program) / sizeof(program[0]); ++i) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "packed shift instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[2].low == 0x0002FDB8FFFE2468ULL &&
              state.gpr[2].high == 0xFFFE00000002579AULL,
          "PSLLH shifts eight independent halfword lanes");
    check(state.gpr[3].low == 0x08000FED07FF0123ULL &&
              state.gpr[3].high == 0x0FFF080000000ABCULL,
          "PSRLH performs logical shifts on unsigned halfword lanes");
    check(state.gpr[4].low == 0xF800FFED07FF0123ULL &&
              state.gpr[4].high == 0xFFFFF8000000FABCULL,
          "PSRAH sign-extends each halfword independently");
    check(state.gpr[5].low == 0x001FEDC0FFF12340ULL &&
              state.gpr[5].high == 0xFFF80000001ABCD0ULL,
          "PSLLW shifts four independent word lanes");
    check(state.gpr[6].low == 0x08001FED07FFF123ULL &&
              state.gpr[6].high == 0x0FFFF80000001ABCULL,
          "PSRLW performs logical shifts on word lanes");
    check(state.gpr[7].low == 0xF8001FED07FFF123ULL &&
              state.gpr[7].high == 0xFFFFF80000001ABCULL,
          "PSRAW sign-extends each word lane independently");
    check(state.gpr[1].low == 0x8001FEDC7FFF1234ULL &&
              state.gpr[1].high == 0xFFFF80000001ABCDULL,
          "packed shifts support Rd equal to Rt and a zero shift amount");
    check(state.gpr[8].low == 0U &&
              state.gpr[8].high == 0x0000000080000000ULL,
          "PSLLW handles the maximum five-bit shift without undefined behavior");
    check(state.gpr[9].low == 0x0000000100000000ULL &&
              state.gpr[9].high == 0x0000000100000000ULL,
          "PSRLW handles the maximum five-bit shift");
    check(state.gpr[10].low == 0xFFFFFFFF00000000ULL &&
              state.gpr[10].high == 0xFFFFFFFF00000000ULL,
          "PSRAW sign-fills every negative lane at shift 31");
    check(state.gpr[11].low == 0xFFFFFFFF00000000ULL &&
              state.gpr[11].high == 0xFFFFFFFF0000FFFFULL,
          "PSRAH handles shift 15 for positive and negative halfwords");
}

void testMmiPlzcwLeadingSignWords() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodePlzcw = [](std::uint32_t rs,
                                std::uint32_t rd) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rd << 11U) | 0x04U;
    };
    const std::uint32_t program[] = {
        encodePlzcw(1U, 2U),
        encodePlzcw(3U, 4U),
        encodePlzcw(5U, 5U) // Rd aliases Rs.
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    interpreter.stateForTesting().gpr[1] = {
        0xFFFFFFFF80000000ULL, 0x0102030405060708ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xAAAAAAAA55555555ULL, 0xCAFEBABEDEADBEEFULL
    };
    interpreter.stateForTesting().gpr[3] = {
        0x7FFFFFFF00000000ULL, 0x1122334455667788ULL
    };
    interpreter.stateForTesting().gpr[4] = {
        0xBBBBBBBB66666666ULL, 0x123456789ABCDEF0ULL
    };
    interpreter.stateForTesting().gpr[5] = {
        0xFFFFFFF000000010ULL, 0x8877665544332211ULL
    };

    check(interpreter.step().status == EeStepStatus::Executed, "PLZCW executes");
    check(interpreter.state().gpr[2].low == 0x0000001F00000000ULL &&
              interpreter.state().gpr[2].high == 0xCAFEBABEDEADBEEFULL,
          "PLZCW counts sign bits and preserves the destination upper 64 bits");

    check(interpreter.step().status == EeStepStatus::Executed, "PLZCW zero/max case executes");
    check(interpreter.state().gpr[4].low == 0x000000000000001FULL &&
              interpreter.state().gpr[4].high == 0x123456789ABCDEF0ULL,
          "PLZCW returns 31 for zero and zero for the largest positive word");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PLZCW with Rd equal to Rs executes");
    check(interpreter.state().gpr[5].low == 0x0000001B0000001AULL &&
              interpreter.state().gpr[5].high == 0x8877665544332211ULL,
          "PLZCW handles positive/negative words and snapshots aliased source");
}

void testMmiWordLaneArithmeticAndComparisons() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmiSubtable = [](std::uint32_t rs,
                                      std::uint32_t rt,
                                      std::uint32_t rd,
                                      std::uint32_t subOpcode,
                                      std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (subOpcode << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmiSubtable(1U, 2U, 3U, 0U, 0x08U),  // PADDW
        encodeMmiSubtable(1U, 2U, 4U, 1U, 0x08U),  // PSUBW
        encodeMmiSubtable(1U, 2U, 5U, 2U, 0x08U),  // PCGTW
        encodeMmiSubtable(1U, 2U, 6U, 3U, 0x08U),  // PMAXW
        encodeMmiSubtable(1U, 2U, 7U, 16U, 0x08U), // PADDSW
        encodeMmiSubtable(1U, 2U, 8U, 17U, 0x08U), // PSUBSW
        encodeMmiSubtable(1U, 2U, 9U, 2U, 0x28U),  // PCEQW
        encodeMmiSubtable(1U, 2U, 10U, 3U, 0x28U), // PMINW
        encodeMmiSubtable(0U, 2U, 0U, 0U, 0x08U),  // PADDW $zero,...
        encodeMmiSubtable(1U, 2U, 11U, 11U, 0x08U) // Reserved MMI0[11]
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    // Four independent signed/unsigned words across both 64-bit GPR lanes.
    interpreter.stateForTesting().gpr[1] = {
        0x800000007FFFFFFFULL,
        0x00000005FFFFFFFFULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xFFFFFFFF00000001ULL,
        0x0000000500000001ULL
    };

    for (std::size_t index = 0U; index < 9U; ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "MMI word-lane arithmetic/comparison instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[3].low == 0x7FFFFFFF80000000ULL &&
              state.gpr[3].high == 0x0000000A00000000ULL,
          "PADDW wraps each of the four 32-bit lanes independently");
    check(state.gpr[4].low == 0x800000017FFFFFFEULL &&
              state.gpr[4].high == 0x00000000FFFFFFFEULL,
          "PSUBW wraps each of the four 32-bit lanes independently");
    check(state.gpr[5].low == 0x00000000FFFFFFFFULL &&
              state.gpr[5].high == 0x0000000000000000ULL,
          "PCGTW performs signed comparisons and writes full-lane masks");
    check(state.gpr[6].low == 0xFFFFFFFF7FFFFFFFULL &&
              state.gpr[6].high == 0x0000000500000001ULL,
          "PMAXW chooses the signed maximum in each lane");
    check(state.gpr[7].low == 0x800000007FFFFFFFULL &&
              state.gpr[7].high == 0x0000000A00000000ULL,
          "PADDSW saturates positive and negative signed overflow");
    check(state.gpr[8].low == 0x800000017FFFFFFEULL &&
              state.gpr[8].high == 0x00000000FFFFFFFEULL,
          "PSUBSW saturates signed overflow without cross-lane borrowing");
    check(state.gpr[9].low == 0x0000000000000000ULL &&
              state.gpr[9].high == 0xFFFFFFFF00000000ULL,
          "PCEQW compares all four words across both GPR halves");
    check(state.gpr[10].low == 0x8000000000000001ULL &&
              state.gpr[10].high == 0x00000005FFFFFFFFULL,
          "PMINW chooses the signed minimum in each lane");
    check(state.gpr[0].low == 0U && state.gpr[0].high == 0U,
          "MMI word-lane instructions preserve immutable GPR zero");

    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    const auto reserved = interpreter.step();
    check(reserved.status == EeStepStatus::Exception &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) ==
                  static_cast<std::uint32_t>(EeExceptionCode::ReservedInstruction),
          "unsupported MMI0 subopcodes still raise Reserved Instruction");
}

void testMmiHalfwordAndByteArithmetic() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi0 = [](std::uint32_t rd,
                               std::uint32_t subOpcode) noexcept {
        return (0x1CU << 26U) | (1U << 21U) | (2U << 16U) |
               (rd << 11U) | (subOpcode << 6U) | 0x08U;
    };
    const std::uint32_t program[] = {
        encodeMmi0(3U, 4U),  // PADDH
        encodeMmi0(4U, 5U),  // PSUBH
        encodeMmi0(5U, 6U),  // PCGTH
        encodeMmi0(6U, 7U),  // PMAXH
        encodeMmi0(7U, 8U),  // PADDB
        encodeMmi0(8U, 9U),  // PSUBB
        encodeMmi0(9U, 10U)  // PCGTB
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0xAA55FE0100FF7F80ULL,
        0xCC33FF00F010807FULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x55AA02FF01020101ULL,
        0x33CC00FF10F00180ULL
    };

    for (std::size_t index = 0U; index < 7U; ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "MMI halfword/byte arithmetic instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[3].low == 0xFFFF010002018081ULL &&
              state.gpr[3].high == 0xFFFFFFFF010081FFULL,
          "PADDH wraps independently in all eight 16-bit lanes");
    check(state.gpr[4].low == 0x54ABFB02FFFD7E7FULL &&
              state.gpr[4].high == 0x9867FE01DF207EFFULL,
          "PSUBH wraps independently without cross-lane borrow");
    check(state.gpr[5].low == 0x000000000000FFFFULL &&
              state.gpr[5].high == 0U,
          "PCGTH compares all eight signed halfword lanes");
    check(state.gpr[6].low == 0x55AA02FF01027F80ULL &&
              state.gpr[6].high == 0x33CC00FF10F00180ULL,
          "PMAXH selects the signed maximum in every halfword lane");
    check(state.gpr[7].low == 0xFFFF000001018081ULL &&
              state.gpr[7].high == 0xFFFFFFFF000081FFULL,
          "PADDB wraps independently in all sixteen byte lanes");
    check(state.gpr[8].low == 0x55ABFC02FFFD7E7FULL &&
              state.gpr[8].high == 0x9967FF01E0207FFFULL,
          "PSUBB wraps independently without cross-lane borrow");
    check(state.gpr[9].low == 0x00FF00FF0000FF00ULL &&
              state.gpr[9].high == 0x00FF00FF00FF00FFULL,
          "PCGTB compares signed values and emits full-byte masks");
    check(state.gpr[0].low == 0U && state.gpr[0].high == 0U,
          "MMI halfword and byte operations preserve immutable GPR zero");
}

void testMmi1PackedAbsoluteCompareAndSaturatingOps() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi1 = [](std::uint32_t rd,
                               std::uint32_t subOpcode) noexcept {
        return (0x1CU << 26U) | (1U << 21U) | (2U << 16U) |
               (rd << 11U) | (subOpcode << 6U) | 0x28U;
    };
    const std::uint32_t program[] = {
        encodeMmi1(3U, 1U),  // PABSW
        encodeMmi1(4U, 5U),  // PABSH
        encodeMmi1(5U, 6U),  // PCEQH
        encodeMmi1(6U, 7U),  // PMINH
        encodeMmi1(7U, 10U), // PCEQB
        encodeMmi1(8U, 20U), // PADDUH
        encodeMmi1(9U, 21U), // PSUBUH
        encodeMmi1(10U, 24U), // PADDUB
        encodeMmi1(11U, 25U) // PSUBUB
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0xAA55FE0100FF7F80ULL,
        0xCC33FF00F010807FULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xD5AA02FF80007F80ULL,
        0xB3CC00FF80F00180ULL
    };

    for (std::size_t index = 0U; index < 9U; ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "MMI1 packed operation executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[3].low == 0x2A55FD017FFF8080ULL &&
              state.gpr[3].high == 0x4C33FF017F0FFE80ULL,
          "PABSW computes signed absolute values across four words");
    check(state.gpr[4].low == 0x2A5602FF7FFF7F80ULL &&
              state.gpr[4].high == 0x4C3400FF7F100180ULL,
          "PABSH computes signed absolute values and clamps INT16_MIN");
    check(state.gpr[5].low == 0x000000000000FFFFULL &&
              state.gpr[5].high == 0U,
          "PCEQH compares eight halfwords and produces full-lane masks");
    check(state.gpr[6].low == 0xAA55FE0180007F80ULL &&
              state.gpr[6].high == 0xB3CCFF0080F0807FULL,
          "PMINH selects signed minima in each halfword lane");
    check(state.gpr[7].low == 0x000000000000FFFFULL &&
              state.gpr[7].high == 0U,
          "PCEQB compares all sixteen bytes and produces full-byte masks");
    check(state.gpr[8].low == 0xFFFFFFFF80FFFF00ULL &&
              state.gpr[8].high == 0xFFFFFFFFFFFF81FFULL,
          "PADDUH saturates unsigned halfword additions");
    check(state.gpr[9].low == 0x0000FB0200000000ULL &&
              state.gpr[9].high == 0x1867FE016F207EFFULL,
          "PSUBUH clamps unsigned halfword underflow to zero");
    check(state.gpr[10].low == 0xFFFFFFFF80FFFEFFULL &&
              state.gpr[10].high == 0xFFFFFFFFFFFF81FFULL,
          "PADDUB saturates unsigned byte additions");
    check(state.gpr[11].low == 0x0000FC0000FF0000ULL &&
              state.gpr[11].high == 0x1900FF0070007F00ULL,
          "PSUBUB clamps unsigned byte underflow to zero");
    check(state.gpr[0].low == 0U && state.gpr[0].high == 0U,
          "MMI1 packed operations preserve immutable GPR zero");
}

void testMmiSaRegisterTransfersAndQfsrv() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeRegimm = [](std::uint32_t rs, std::uint32_t rt,
                                 std::int16_t immediate) noexcept {
        return (0x01U << 26U) | (rs << 21U) | (rt << 16U) |
               static_cast<std::uint16_t>(immediate);
    };
    const auto encodeSpecial = [](std::uint32_t rs, std::uint32_t rd,
                                  std::uint32_t function) noexcept {
        return (rs << 21U) | (rd << 11U) | function;
    };
    const auto encodeQfsrv = [](std::uint32_t rs, std::uint32_t rt,
                                std::uint32_t rd) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (27U << 6U) | 0x28U;
    };
    const std::uint32_t program[] = {
        encodeRegimm(1U, 0x18U, 5),     // MTSAB
        encodeSpecial(0U, 2U, 0x28U),   // MFSA
        encodeQfsrv(4U, 5U, 3U),         // QFSRV, SA = 8 => shift by 64
        encodeRegimm(6U, 0x19U, 3),     // MTSAH
        encodeSpecial(0U, 7U, 0x28U),   // MFSA
        encodeQfsrv(4U, 5U, 8U),         // QFSRV, SA = 12 => shift by 96
        encodeSpecial(9U, 0U, 0x29U),   // MTSA
        encodeSpecial(0U, 10U, 0x28U),  // MFSA
        encodeQfsrv(4U, 5U, 11U)         // QFSRV, SA = 3 => shift by 24
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0x0DU; // 0xD XOR 5 = 8.
    interpreter.stateForTesting().gpr[4] = {
        0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL
    };
    interpreter.stateForTesting().gpr[5] = {
        0x0102030405060708ULL, 0x1112131415161718ULL
    };
    interpreter.stateForTesting().gpr[6].low = 0x05U; // (5 XOR 3) << 1 = 12.
    interpreter.stateForTesting().gpr[9].low = 0x13U; // MTSA masks to 3.

    for (std::size_t index = 0U; index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "R5900 SA transfer or QFSRV instruction executes");
    }
    const auto& state = interpreter.state();
    check(state.sa == 3U, "MTSA stores only the low four SA bits");
    check(state.gpr[2].low == 8U, "MTSAB computes the byte shifter amount");
    check(state.gpr[3].low == 0x1112131415161718ULL &&
              state.gpr[3].high == 0x1122334455667788ULL,
          "QFSRV handles the exact 64-bit boundary without undefined shifts");
    check(state.gpr[7].low == 12U, "MTSAH computes an even halfword shifter amount");
    check(state.gpr[8].low == 0x5566778811121314ULL &&
              state.gpr[8].high == 0xDDEEFF0011223344ULL,
          "QFSRV combines adjacent qwords for shifts greater than 64 bits");
    check(state.gpr[10].low == 3U, "MFSA reads the masked MTSA value");
    check(state.gpr[11].low == 0x1617180102030405ULL &&
              state.gpr[11].high == 0x6677881112131415ULL,
          "QFSRV handles non-word-aligned byte shifts across both 64-bit lanes");
}

void testMmi1UpperLaneExtraction() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | 0x28U;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 18U), // PEXTUW
        encodeMmi(1U, 2U, 4U, 22U), // PEXTUH
        encodeMmi(1U, 2U, 5U, 26U), // PEXTUB
        encodeMmi(1U, 2U, 1U, 18U)  // PEXTUW with Rd == Rs
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    const EeGpr128 lhs{0x0706050403020100ULL, 0x0F0E0D0C0B0A0908ULL};
    const EeGpr128 rhs{0x1716151413121110ULL, 0x1F1E1D1C1B1A1918ULL};
    interpreter.stateForTesting().gpr[1] = lhs;
    interpreter.stateForTesting().gpr[2] = rhs;

    for (std::size_t index = 0U; index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "MMI1 upper-lane extraction instruction executes");
    }
    const auto& state = interpreter.state();
    check(state.gpr[3].low == 0x0B0A09081B1A1918ULL &&
              state.gpr[3].high == 0x0F0E0D0C1F1E1D1CULL,
          "PEXTUW interleaves the upper two words from Rt and Rs");
    check(state.gpr[4].low == 0x0B0A1B1A09081918ULL &&
              state.gpr[4].high == 0x0F0E1F1E0D0C1D1CULL,
          "PEXTUH interleaves the upper four halfwords from Rt and Rs");
    check(state.gpr[5].low == 0x0B1B0A1A09190818ULL &&
              state.gpr[5].high == 0x0F1F0E1E0D1D0C1CULL,
          "PEXTUB interleaves the upper eight bytes from Rt and Rs");
    check(state.gpr[1].low == state.gpr[3].low &&
              state.gpr[1].high == state.gpr[3].high,
          "PEXTUW snapshots source lanes when Rd aliases Rs");
    check(state.gpr[0].low == 0U && state.gpr[0].high == 0U,
          "MMI1 extraction preserves immutable GPR zero");
}

void testMmi1PadSbhAndPsubUw() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 4U, 0x28U),  // PADSBH
        encodeMmi(1U, 2U, 4U, 17U, 0x28U) // PSUBUW
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    interpreter.stateForTesting().gpr[1] = {
        0x7FFFFFFF00050001ULL, 0x1234FFFF80000001ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xFFFF000100030002ULL, 0x4321000180010002ULL
    };
    check(interpreter.step().status == EeStepStatus::Executed,
          "PADSBH executes");
    check(interpreter.state().gpr[3].low == 0x8000FFFE0002FFFFULL &&
              interpreter.state().gpr[3].high == 0x5555000000010003ULL,
          "PADSBH subtracts the low four halfwords and adds the high four with wrap");

    interpreter.stateForTesting().gpr[1] = {
        0xFFFFFFFF00000001ULL, 0x8000000000000000ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x0000000100000002ULL, 0x7FFFFFFF00000000ULL
    };
    check(interpreter.step().status == EeStepStatus::Executed,
          "PSUBUW executes");
    check(interpreter.state().gpr[4].low == 0xFFFFFFFE00000000ULL &&
              interpreter.state().gpr[4].high == 0x0000000100000000ULL,
          "PSUBUW performs unsigned saturating subtraction in four word lanes");
}

void testMmiHalfwordPairMultiplyAccumulate() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 17U, 0x09U), // PHMADH
        encodeMmi(1U, 2U, 4U, 21U, 0x09U)  // PHMSBH
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0xFFFC0003FFFE0001ULL, 0xFFF80007FFFA0005ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xFFFBFFFC00030002ULL, 0xFFF7FFF800070006ULL
    };

    check(interpreter.step().status == EeStepStatus::Executed,
          "PHMADH executes");
    check(interpreter.state().lo.low == 0xFFFFFFFAFFFFFFFCULL &&
              interpreter.state().lo.high == 0xFFFFFFD6FFFFFFF4ULL &&
              interpreter.state().hi.low == 0x0000001400000008ULL &&
              interpreter.state().hi.high == 0x0000004800000010ULL,
          "PHMADH stores pair sums and second products in the expected HI/LO lanes");
    check(interpreter.state().gpr[3].low == 0x00000008FFFFFFFCULL &&
              interpreter.state().gpr[3].high == 0x00000010FFFFFFF4ULL,
          "PHMADH returns the selected pair sums in Rd");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PHMSBH executes");
    check(interpreter.state().lo.low == 0x00000005FFFFFFF8ULL &&
              interpreter.state().lo.high == 0x00000029FFFFFFB8ULL &&
              interpreter.state().hi.low == 0xFFFFFFEB00000020ULL &&
              interpreter.state().hi.high == 0xFFFFFFB700000080ULL,
          "PHMSBH preserves the observed inverted second-product words");
    check(interpreter.state().gpr[4].low == 0x00000020FFFFFFF8ULL &&
              interpreter.state().gpr[4].high == 0x00000080FFFFFFB8ULL,
          "PHMSBH returns the selected pair differences in Rd");
}

void testMmiHalfwordMultiplyAccumulate() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 16U, 0x09U), // PMADDH
        encodeMmi(1U, 2U, 4U, 20U, 0x09U)  // PMSUBH
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0xFFFC0003FFFE0001ULL, 0xFFF80007FFFA0005ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xFFFBFFFC00030002ULL, 0xFFF7FFF800070006ULL
    };

    const EeGpr128 initialLo{0x000000C800000064ULL, 0x000001900000012CULL};
    const EeGpr128 initialHi{0x00000258000001F4ULL, 0x00000320000002BCULL};
    interpreter.stateForTesting().lo = initialLo;
    interpreter.stateForTesting().hi = initialHi;

    check(interpreter.step().status == EeStepStatus::Executed,
          "PMADDH executes through the shared Droidsx2 MMI ALU");
    check(interpreter.state().lo.low == 0x000000C200000066ULL &&
              interpreter.state().lo.high == 0x000001660000014AULL &&
              interpreter.state().hi.low == 0x0000026C000001E8ULL &&
              interpreter.state().hi.high == 0x0000036800000284ULL,
          "PMADDH accumulates all eight signed halfword products in HI/LO");
    check(interpreter.state().gpr[3].low == 0x000001E800000066ULL &&
              interpreter.state().gpr[3].high == 0x000002840000014AULL,
          "PMADDH interleaves selected LO and HI accumulator words in Rd");

    interpreter.stateForTesting().lo = initialLo;
    interpreter.stateForTesting().hi = initialHi;
    check(interpreter.step().status == EeStepStatus::Executed,
          "PMSUBH executes through the shared Droidsx2 MMI ALU");
    check(interpreter.state().lo.low == 0x000000CE00000062ULL &&
              interpreter.state().lo.high == 0x000001BA0000010EULL &&
              interpreter.state().hi.low == 0x0000024400000200ULL &&
              interpreter.state().hi.high == 0x000002D8000002F4ULL,
          "PMSUBH subtracts all eight signed halfword products from HI/LO");
    check(interpreter.state().gpr[4].low == 0x0000020000000062ULL &&
              interpreter.state().gpr[4].high == 0x000002F40000010EULL,
          "PMSUBH writes the selected LO/HI words to Rd");
}

void testUnassignedPackedHalfwordOpcodeRaisesReservedInstruction() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t unknownMmi2 =
        (0x1CU << 26U) | (1U << 21U) | (2U << 16U) |
        (3U << 11U) | (15U << 6U) | 0x09U;
    check(memory.write32(0U, unknownMmi2),
          "write an unassigned MMI2 sub-opcode");
    interpreter.stateForTesting().pc = 0x80000000U;
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);

    const auto result = interpreter.step();
    check(result.status == EeStepStatus::Exception &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) ==
                  static_cast<std::uint32_t>(EeExceptionCode::ReservedInstruction),
          "unassigned MMI2 sub-opcode still raises Reserved Instruction");
}

void testMmiSignedWordMultiplyAccumulate() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 0U, 0x09U), // PMADDW
        encodeMmi(4U, 5U, 6U, 0U, 0x09U), // PMADDW signed-product low/high edge case
        encodeMmi(1U, 2U, 7U, 4U, 0x09U)  // PMSUBW
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    interpreter.stateForTesting().gpr[1] = {
        0x0000000000000002ULL, 0x00000000FFFFFFFDULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x0000000000000004ULL, 0x0000000000000005ULL
    };
    interpreter.stateForTesting().hi = {1U, 0U};
    interpreter.stateForTesting().lo = {10U, 20U};

    check(interpreter.step().status == EeStepStatus::Executed,
          "PMADDW executes");
    check(interpreter.state().gpr[3].low == 0x0000000100000012ULL &&
              interpreter.state().gpr[3].high == 0x0000000000000005ULL,
          "PMADDW interleaves the two accumulated low and high result words");
    check(interpreter.state().lo.low == 18U &&
              interpreter.state().hi.low == 1U &&
              interpreter.state().lo.high == 5U &&
              interpreter.state().hi.high == 0U,
          "PMADDW updates both HI/LO accumulators");

    interpreter.stateForTesting().gpr[4] = {
        0x0000000000000002ULL, 0x0000000000000000ULL
    };
    interpreter.stateForTesting().gpr[5] = {
        0x0000000080000000ULL, 0x0000000000000005ULL
    };
    interpreter.stateForTesting().hi = {};
    interpreter.stateForTesting().lo = {};
    check(interpreter.step().status == EeStepStatus::Executed,
          "PMADDW signed-product edge case executes");
    check(interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFFULL &&
              interpreter.state().lo.low == 0U &&
              interpreter.state().gpr[6].low == 0xFFFFFFFF00000000ULL,
          "PMADDW preserves the full signed 64-bit product across HI/LO and Rd");

    interpreter.stateForTesting().hi = {1U, 2U};
    interpreter.stateForTesting().lo = {100U, 40U};
    check(interpreter.step().status == EeStepStatus::Executed,
          "PMSUBW executes");
    check(interpreter.state().gpr[7].low == 0x000000010000005CULL &&
              interpreter.state().gpr[7].high == 0x0000000200000037ULL,
          "PMSUBW returns the full 64-bit interleaved subtraction results");
    check(interpreter.state().lo.low == 92U &&
              interpreter.state().hi.low == 1U &&
              interpreter.state().lo.high == 55U &&
              interpreter.state().hi.high == 2U,
          "PMSUBW preserves the accumulator high words across signed subtraction");
}

void testMmiUnsignedWordMultiplyAccumulate() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 0U, 0x29U), // PMADDUW
        encodeMmi(1U, 2U, 0U, 0U, 0x29U)  // PMADDUW with Rd = zero
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0xAAAABBBB00000003ULL, 0xCCCCDDDD00000007ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x111122220000000AULL, 0x333344440000000BULL
    };
    interpreter.stateForTesting().hi = {
        0xAAAA0000FFFFFFFFULL, 0xBBBB00007FFFFFFFULL
    };
    interpreter.stateForTesting().lo = {
        0x55555555FFFFFFF0ULL, 0x66666666FFFFFFE0ULL
    };

    check(interpreter.step().status == EeStepStatus::Executed,
          "PMADDUW executes");
    check(interpreter.state().gpr[3].low == 0x000000000000000EULL &&
              interpreter.state().gpr[3].high == 0x800000000000002DULL,
          "PMADDUW returns both unsigned product-accumulate results in Rd");
    check(interpreter.state().lo.low == 0x000000000000000EULL &&
              interpreter.state().hi.low == 0x0000000000000000ULL &&
              interpreter.state().lo.high == 0x000000000000002DULL &&
              interpreter.state().hi.high == 0xFFFFFFFF80000000ULL,
          "PMADDUW updates paired HI/LO lanes with sign-extended 32-bit halves");

    const EeGpr128 priorHi = interpreter.state().hi;
    const EeGpr128 priorLo = interpreter.state().lo;
    check(interpreter.step().status == EeStepStatus::Executed,
          "PMADDUW with Rd zero still updates the accumulator");
    check(interpreter.state().gpr[0].low == 0U &&
              interpreter.state().gpr[0].high == 0U,
          "PMADDUW never modifies immutable GPR zero");
    check(interpreter.state().hi.low != priorHi.low ||
              interpreter.state().hi.high != priorHi.high ||
              interpreter.state().lo.low != priorLo.low ||
              interpreter.state().lo.high != priorLo.high,
          "PMADDUW updates HI/LO even when Rd is zero");
}

void testMmiHalfwordMultiplyAndWordByHalfwordDivide() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 28U, 0x09U), // PMULTH
        encodeMmi(5U, 6U, 14U, 29U, 0x09U), // PDIVBW
        encodeMmi(5U, 7U, 15U, 29U, 0x09U), // PDIVBW divide by zero
        encodeMmi(8U, 9U, 14U, 29U, 0x09U)  // PDIVBW INT_MIN / -1
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    interpreter.stateForTesting().gpr[1] = {
        0xFFFC0003FFFE0001ULL, 0xFFF80007FFFA0005ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0xFFFBFFFC00030002ULL, 0xFFF7FFF800070006ULL
    };
    interpreter.stateForTesting().gpr[5] = {
        0x00000014FFFFFFF6ULL, 0x00000028FFFFFFE2ULL
    };
    interpreter.stateForTesting().gpr[6] = {
        0x0000000000000003ULL, 0x0000000000000003ULL
    };
    interpreter.stateForTesting().gpr[7] = {
        0x0000000000000000ULL, 0x0000000000000000ULL
    };
    interpreter.stateForTesting().gpr[8] = {
        0xFFFFFFFB80000000ULL, 0x0000000580000000ULL
    };
    interpreter.stateForTesting().gpr[9] = {
        0x000000000000FFFFULL, 0x0000000000000000ULL
    };
    interpreter.stateForTesting().gpr[14] = {
        0x1414141414141414ULL, 0x1414141414141414ULL
    };
    interpreter.stateForTesting().gpr[15] = {
        0x1515151515151515ULL, 0x1515151515151515ULL
    };

    check(interpreter.step().status == EeStepStatus::Executed,
          "PMULTH executes");
    check(interpreter.state().lo.low == 0xFFFFFFFA00000002ULL &&
              interpreter.state().lo.high == 0xFFFFFFD60000001EULL &&
              interpreter.state().hi.low == 0x00000014FFFFFFF4ULL &&
              interpreter.state().hi.high == 0x00000048FFFFFFC8ULL,
          "PMULTH distributes all eight signed products across HI and LO");
    check(interpreter.state().gpr[3].low == 0xFFFFFFF400000002ULL &&
              interpreter.state().gpr[3].high == 0xFFFFFFC80000001EULL,
          "PMULTH writes the four selected even halfword products into Rd");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PDIVBW executes");
    check(interpreter.state().gpr[14].low == 0x1414141414141414ULL &&
              interpreter.state().gpr[14].high == 0x1414141414141414ULL,
          "PDIVBW does not write Rd");
    check(interpreter.state().lo.low == 0x00000006FFFFFFFDULL &&
              interpreter.state().lo.high == 0x0000000DFFFFFFF6ULL &&
              interpreter.state().hi.low == 0x00000002FFFFFFFFULL &&
              interpreter.state().hi.high == 0x0000000100000000ULL,
          "PDIVBW divides all four signed words by the low signed halfword");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PDIVBW with zero divisor executes without host fault");
    check(interpreter.state().gpr[15].low == 0x1515151515151515ULL &&
              interpreter.state().gpr[15].high == 0x1515151515151515ULL,
          "PDIVBW divide-by-zero preserves Rd");
    check(interpreter.state().lo.low == 0xFFFFFFFF00000001ULL &&
              interpreter.state().lo.high == 0xFFFFFFFF00000001ULL &&
              interpreter.state().hi.low == 0x00000014FFFFFFF6ULL &&
              interpreter.state().hi.high == 0x00000028FFFFFFE2ULL,
          "PDIVBW applies the R5900 quotient and remainder rules on divide by zero");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PDIVBW signed overflow case executes without host fault");
    check(interpreter.state().lo.low == 0x0000000580000000ULL &&
              interpreter.state().lo.high == 0xFFFFFFFB80000000ULL &&
              interpreter.state().hi.low == 0U &&
              interpreter.state().hi.high == 0U,
          "PDIVBW handles INT_MIN divided by minus one in all four word lanes");
}

void testMmiWordMultiplyAndDivide() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 12U, 0x09U), // PMULTW
        encodeMmi(1U, 2U, 4U, 12U, 0x29U), // PMULTUW
        encodeMmi(1U, 2U, 14U, 13U, 0x09U), // PDIVW
        encodeMmi(1U, 2U, 15U, 13U, 0x29U), // PDIVUW
        encodeMmi(5U, 6U, 0U, 13U, 0x09U), // PDIVW, including divide by zero
        encodeMmi(5U, 6U, 0U, 13U, 0x29U)  // PDIVUW, including divide by zero
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0x11111111FFFFFFFFULL, 0x3333333380000000ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x2222222200000002ULL, 0x44444444FFFFFFFFULL
    };
    interpreter.stateForTesting().gpr[5] = {
        0x55555555FFFFFFF9ULL, 0x77777777FFFFFFFBULL
    };
    interpreter.stateForTesting().gpr[6] = {
        0x3333333300000003ULL, 0x4444444400000000ULL
    };
    interpreter.stateForTesting().gpr[14] = {0x1414141414141414ULL, 0x1414141414141414ULL};
    interpreter.stateForTesting().gpr[15] = {0x1515151515151515ULL, 0x1515151515151515ULL};

    check(interpreter.step().status == EeStepStatus::Executed,
          "PMULTW executes");
    check(interpreter.state().gpr[3].low == 0xFFFFFFFFFFFFFFFEULL &&
              interpreter.state().gpr[3].high == 0x0000000080000000ULL,
          "PMULTW writes signed 64-bit products from even word lanes");
    check(interpreter.state().lo.low == 0xFFFFFFFFFFFFFFFEULL &&
              interpreter.state().lo.high == 0xFFFFFFFF80000000ULL &&
              interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFFULL &&
              interpreter.state().hi.high == 0U,
          "PMULTW writes sign-extended product halves to HI/LO");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PMULTUW executes");
    check(interpreter.state().gpr[4].low == 0x00000001FFFFFFFEULL &&
              interpreter.state().gpr[4].high == 0x7FFFFFFF80000000ULL,
          "PMULTUW writes full unsigned products");
    check(interpreter.state().lo.low == 0xFFFFFFFFFFFFFFFEULL &&
              interpreter.state().lo.high == 0xFFFFFFFF80000000ULL &&
              interpreter.state().hi.low == 1U &&
              interpreter.state().hi.high == 0x000000007FFFFFFFULL,
          "PMULTUW updates both 64-bit HI/LO lanes");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PDIVW executes");
    check(interpreter.state().gpr[14].low == 0x1414141414141414ULL &&
              interpreter.state().gpr[14].high == 0x1414141414141414ULL,
          "PDIVW does not write its Rd field");
    check(interpreter.state().lo.low == 0U &&
              interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFFULL &&
              interpreter.state().lo.high == 0xFFFFFFFF80000000ULL &&
              interpreter.state().hi.high == 0U,
          "PDIVW handles signed division and INT_MIN divided by minus one");

    check(interpreter.step().status == EeStepStatus::Executed,
          "PDIVUW executes");
    check(interpreter.state().gpr[15].low == 0x1515151515151515ULL &&
              interpreter.state().gpr[15].high == 0x1515151515151515ULL,
          "PDIVUW does not write its Rd field");
    check(interpreter.state().lo.low == 0x000000007FFFFFFFULL &&
              interpreter.state().hi.low == 1U &&
              interpreter.state().lo.high == 0U &&
              interpreter.state().hi.high == 0xFFFFFFFF80000000ULL,
          "PDIVUW performs unsigned division on both even word lanes");

    check(interpreter.step().status == EeStepStatus::Executed,
          "signed PDIVW divide-by-zero cases execute without host faults");
    check(interpreter.state().lo.low == 0xFFFFFFFFFFFFFFFEULL &&
              interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFFULL &&
              interpreter.state().lo.high == 1U &&
              interpreter.state().hi.high == 0xFFFFFFFFFFFFFFFBULL,
          "PDIVW preserves the EE quotient and remainder rules for zero divisors");

    check(interpreter.step().status == EeStepStatus::Executed,
          "unsigned PDIVUW divide-by-zero cases execute without host faults");
    check(interpreter.state().lo.low == 0x0000000055555553ULL &&
              interpreter.state().hi.low == 0U &&
              interpreter.state().lo.high == 0xFFFFFFFFFFFFFFFFULL &&
              interpreter.state().hi.high == 0xFFFFFFFFFFFFFFFBULL,
          "PDIVUW returns the documented all-ones quotient and signed HI value for zero divisors");
}

void testMmiVariableWordShifts() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmi = [](std::uint32_t rs, std::uint32_t rt,
                              std::uint32_t rd, std::uint32_t sa,
                              std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (sa << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmi(1U, 2U, 3U, 2U, 0x09U), // PSLLVW
        encodeMmi(1U, 2U, 4U, 3U, 0x09U), // PSRLVW
        encodeMmi(1U, 2U, 5U, 3U, 0x29U)  // PSRAVW
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {
        0x0000000500000021ULL, 0x0000000700000023ULL
    };
    interpreter.stateForTesting().gpr[2] = {
        0x1234567880000001ULL, 0x89ABCDEFF0000001ULL
    };

    for (std::size_t index = 0U; index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "R5900 variable word shift instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[3].low == 0x0000000000000002ULL &&
              state.gpr[3].high == 0xFFFFFFFF80000008ULL,
          "PSLLVW shifts even word lanes and sign-extends both results");
    check(state.gpr[4].low == 0x0000000040000000ULL &&
              state.gpr[4].high == 0x000000001E000000ULL,
          "PSRLVW shifts even word lanes logically and sign-extends results");
    check(state.gpr[5].low == 0xFFFFFFFFC0000000ULL &&
              state.gpr[5].high == 0xFFFFFFFFFE000000ULL,
          "PSRAVW preserves sign when shifting negative word lanes");
    check(state.gpr[0].low == 0U && state.gpr[0].high == 0U,
          "MMI variable shifts preserve immutable GPR zero");
}

void testMmi2Mmi3PackedShufflesAndCopies() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory,cop0);
    EeInterpreter interpreter(bus,cop0);

    const auto encodeMmi=[](std::uint32_t rs,std::uint32_t rt,
                            std::uint32_t rd,std::uint32_t sa,
                            std::uint32_t function) noexcept {
        return (0x1CU<<26U)|(rs<<21U)|(rt<<16U)|(rd<<11U)|(sa<<6U)|function;
    };
    const std::uint32_t program[]={
        encodeMmi(1U,2U,3U,10U,0x09U), // PINTH
        encodeMmi(1U,2U,4U,14U,0x09U), // PCPYLD
        encodeMmi(0U,2U,5U,26U,0x09U), // PEXEH
        encodeMmi(0U,2U,6U,27U,0x09U), // PREVH
        encodeMmi(0U,2U,7U,30U,0x09U), // PEXEW
        encodeMmi(0U,2U,8U,31U,0x09U), // PROT3W
        encodeMmi(1U,2U,9U,10U,0x29U), // PINTEH
        encodeMmi(1U,2U,10U,14U,0x29U), // PCPYUD
        encodeMmi(0U,2U,11U,26U,0x29U), // PEXCH
        encodeMmi(0U,2U,12U,27U,0x29U), // PCPYH
        encodeMmi(0U,2U,13U,28U,0x29U), // PEXCW
        encodeMmi(1U,2U,1U,14U,0x09U) // PCPYLD with Rd == Rs
    };
    writeProgram(memory,0U,program,sizeof(program)/sizeof(program[0]));
    interpreter.stateForTesting().pc=0x80000000U;

    const EeGpr128 rs{0x1103110211011100ULL,0x1107110611051104ULL};
    const EeGpr128 rt{0x2203220222012200ULL,0x2207220622052204ULL};
    interpreter.stateForTesting().gpr[1]=rs;
    interpreter.stateForTesting().gpr[2]=rt;

    for(std::size_t i=0U;i<sizeof(program)/sizeof(program[0]);++i) {
        check(interpreter.step().status==EeStepStatus::Executed,
              "MMI2/MMI3 shuffle or copy instruction executes");
    }

    const auto& state=interpreter.state();
    check(state.gpr[3].low==0x1105220111042200ULL &&
          state.gpr[3].high==0x1107220311062202ULL,
          "PINTH interleaves Rt lower lanes and Rs upper halfwords");
    check(state.gpr[4].low==rt.low && state.gpr[4].high==rs.low,
          "PCPYLD copies the low qwords from Rt and Rs");
    check(state.gpr[5].low==0x2203220022012202ULL &&
          state.gpr[5].high==0x2207220422052206ULL,
          "PEXEH permutes halfwords independently in each qword");
    check(state.gpr[6].low==0x2200220122022203ULL &&
          state.gpr[6].high==0x2204220522062207ULL,
          "PREVH reverses halfword order independently in each qword");
    check(state.gpr[7].low==0x2203220222052204ULL &&
          state.gpr[7].high==0x2207220622012200ULL,
          "PEXEW permutes the four 32-bit lanes");
    check(state.gpr[8].low==0x2205220422032202ULL &&
          state.gpr[8].high==0x2207220622012200ULL,
          "PROT3W rotates the first three word lanes");
    check(state.gpr[9].low==0x1102220211002200ULL &&
          state.gpr[9].high==0x1106220611042204ULL,
          "PINTEH interleaves even halfwords from both source registers");
    check(state.gpr[10].low==rs.high && state.gpr[10].high==rt.high,
          "PCPYUD copies the upper qwords from Rs and Rt");
    check(state.gpr[11].low==0x2203220122022200ULL &&
          state.gpr[11].high==0x2207220522062204ULL,
          "PEXCH swaps the middle halfwords in each qword");
    check(state.gpr[12].low==0x2200220022002200ULL &&
          state.gpr[12].high==0x2204220422042204ULL,
          "PCPYH replicates the lowest halfword of each qword");
    check(state.gpr[13].low==0x2205220422012200ULL &&
          state.gpr[13].high==0x2207220622032202ULL,
          "PEXCW swaps the middle word lanes");
    check(state.gpr[1].low==rt.low && state.gpr[1].high==rs.low,
          "PCPYLD snapshots both inputs when Rd aliases Rs");
    check(state.gpr[0].low==0U && state.gpr[0].high==0U,
          "MMI2/MMI3 packed shuffles preserve immutable GPR zero");
}

void testMmi128BitLogicalAndHiLoTransfers() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const auto encodeMmiSubtable = [](std::uint32_t rs,
                                      std::uint32_t rt,
                                      std::uint32_t rd,
                                      std::uint32_t subOpcode,
                                      std::uint32_t function) noexcept {
        return (0x1CU << 26U) | (rs << 21U) | (rt << 16U) |
               (rd << 11U) | (subOpcode << 6U) | function;
    };
    const std::uint32_t program[] = {
        encodeMmiSubtable(1U, 2U, 3U, 18U, 0x09U), // PAND
        encodeMmiSubtable(1U, 2U, 4U, 19U, 0x09U), // PXOR
        encodeMmiSubtable(0U, 0U, 5U, 8U, 0x09U),  // PMFHI
        encodeMmiSubtable(0U, 0U, 6U, 9U, 0x09U),  // PMFLO
        encodeMmiSubtable(7U, 0U, 0U, 8U, 0x29U),  // PMTHI
        encodeMmiSubtable(8U, 0U, 0U, 9U, 0x29U),  // PMTLO
        encodeMmiSubtable(1U, 2U, 9U, 18U, 0x29U), // POR
        encodeMmiSubtable(1U, 2U, 10U, 19U, 0x29U) // PNOR
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    const EeGpr128 left{0xF0F0F0F0F0F0F0F0ULL, 0x0123456789ABCDEFULL};
    const EeGpr128 right{0x0FF00FF00FF00FF0ULL, 0xFEDCBA9876543210ULL};
    const EeGpr128 initialHi{0x1111222233334444ULL, 0xAAAABBBBCCCCDDDDULL};
    const EeGpr128 initialLo{0x5555666677778888ULL, 0x0123456789ABCDEFULL};
    const EeGpr128 newHi{0x0F0F0F0F0F0F0F0FULL, 0xF0E0D0C0B0A09080ULL};
    const EeGpr128 newLo{0x1020304050607080ULL, 0x8877665544332211ULL};
    interpreter.stateForTesting().gpr[1] = left;
    interpreter.stateForTesting().gpr[2] = right;
    interpreter.stateForTesting().gpr[7] = newHi;
    interpreter.stateForTesting().gpr[8] = newLo;
    interpreter.stateForTesting().hi = initialHi;
    interpreter.stateForTesting().lo = initialLo;

    for (std::size_t index = 0U; index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "128-bit MMI logical or HI/LO transfer instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[3].low == (left.low & right.low) &&
              state.gpr[3].high == (left.high & right.high),
          "PAND combines both 64-bit halves without cross-lane effects");
    check(state.gpr[4].low == (left.low ^ right.low) &&
              state.gpr[4].high == (left.high ^ right.high),
          "PXOR combines both 64-bit halves without cross-lane effects");
    check(state.gpr[5].low == initialHi.low &&
              state.gpr[5].high == initialHi.high,
          "PMFHI transfers the complete 128-bit HI register to a GPR");
    check(state.gpr[6].low == initialLo.low &&
              state.gpr[6].high == initialLo.high,
          "PMFLO transfers the complete 128-bit LO register to a GPR");
    check(state.hi.low == newHi.low && state.hi.high == newHi.high,
          "PMTHI replaces both halves of the 128-bit HI register");
    check(state.lo.low == newLo.low && state.lo.high == newLo.high,
          "PMTLO replaces both halves of the 128-bit LO register");
    check(state.gpr[9].low == (left.low | right.low) &&
              state.gpr[9].high == (left.high | right.high),
          "POR performs a 128-bit OR");
    check(state.gpr[10].low == ~(left.low | right.low) &&
              state.gpr[10].high == ~(left.high | right.high),
          "PNOR performs a 128-bit NOR");
    check(state.gpr[0].low == 0U && state.gpr[0].high == 0U,
          "128-bit MMI operations preserve immutable GPR zero");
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


void testCop1SinglePrecisionArithmeticAndMemoryTransfers() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeCop1Transfer(0x04U, 1U, 2U),      // MTC1 r1,f2
        encodeCop1Transfer(0x04U, 2U, 3U),      // MTC1 r2,f3
        encodeCop1(0x10U, 3U, 2U, 4U, 0x00U),  // ADD.S f4,f2,f3
        encodeCop1(0x10U, 3U, 4U, 5U, 0x02U),  // MUL.S f5,f4,f3
        encodeCop1(0x10U, 3U, 5U, 6U, 0x03U),  // DIV.S f6,f5,f3
        encodeCop1(0x10U, 0U, 6U, 7U, 0x07U),  // NEG.S f7,f6
        encodeCop1(0x10U, 0U, 7U, 8U, 0x05U),  // ABS.S f8,f7
        encodeCop1Transfer(0x00U, 9U, 8U),      // MFC1 r9,f8
        (0x39U << 26U) | (4U << 21U) | (8U << 16U), // SWC1 f8,0(r4)
        (0x31U << 26U) | (4U << 21U) | (10U << 16U), // LWC1 f10,0(r4)
        encodeCop1Transfer(0x00U, 11U, 10U),    // MFC1 r11,f10
        encodeCop1(0x10U, 3U, 2U, 0U, 0x34U),   // C.LT.S f2,f3
        encodeCop1Transfer(0x02U, 12U, 31U),    // CFC1 r12,FCR31
        encodeCop1Transfer(0x02U, 13U, 0U)      // CFC1 r13,FCR0
    };
    writeProgram(memory, 0U, program,
                 sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0x3FC00000U; // 1.5
    interpreter.stateForTesting().gpr[2].low = 0x40000000U; // 2.0
    interpreter.stateForTesting().gpr[4].low = 0x80000100U;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "single-precision COP1 instruction executes");
    }

    check(interpreter.state().fpr[2] == 0x3FC00000U &&
              interpreter.state().fpr[3] == 0x40000000U,
          "MTC1 transfers the raw single-precision values into FPRs");
    check(interpreter.state().fpr[4] == 0x40600000U,
          "ADD.S computes 1.5 + 2.0 as 3.5");
    check(interpreter.state().fpr[5] == 0x40E00000U,
          "MUL.S computes 3.5 * 2.0 as 7.0");
    check(interpreter.state().fpr[6] == 0x40600000U,
          "DIV.S computes 7.0 / 2.0 as 3.5");
    check(interpreter.state().fpr[7] == 0xC0600000U &&
              interpreter.state().fpr[8] == 0x40600000U,
          "NEG.S and ABS.S preserve the EE sign and magnitude encoding");
    check(interpreter.state().gpr[9].low == 0x40600000U &&
              interpreter.state().gpr[11].low == 0x40600000U,
          "MFC1 reads the FPR after direct and memory-based transfers");

    std::uint32_t stored = 0U;
    check(memory.read32(0x100U, stored) && stored == 0x40600000U,
          "SWC1 stores the raw FPR word and LWC1 reloads it");
    check((interpreter.state().fcr31 & (1U << 23U)) != 0U,
          "C.LT.S sets FCR31 condition code when the first operand is smaller");
    check(interpreter.state().gpr[12].low == 0x01800001U,
          "CFC1 exposes FCR31 condition and fixed bits");
    check(interpreter.state().gpr[13].low == 0x00002E00U,
          "CFC1 reads the R5900 FCR0 implementation identifier");
}

void testCop1ConversionsAccumulatorAndExceptionFlags() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeCop1(0x10U, 0U, 1U, 2U, 0x24U),   // CVT.W.S f2,f1
        encodeCop1(0x14U, 0U, 14U, 4U, 0x20U),  // CVT.S.W f4,f14
        encodeCop1(0x10U, 6U, 5U, 7U, 0x03U),   // DIV.S f7,f5,f6
        encodeCop1(0x10U, 8U, 8U, 9U, 0x03U),   // DIV.S f9,f8,f8 (0/0)
        encodeCop1(0x10U, 0U, 10U, 11U, 0x04U), // SQRT.S f11,f10
        encodeCop1(0x10U, 3U, 1U, 12U, 0x18U),  // ADDA.S ACC,f1,f3
        encodeCop1(0x10U, 3U, 1U, 13U, 0x1CU)   // MADD.S f13,ACC,f1,f3
    };
    writeProgram(memory, 0U, program,
                 sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().fpr[1] = 0x40700000U;  // 3.75
    interpreter.stateForTesting().fpr[3] = 0xC0400000U;  // -3.0
    interpreter.stateForTesting().fpr[14] = 0xFFFFFFFDU; // signed integer -3
    interpreter.stateForTesting().fpr[5] = 0x3F800000U;  // 1
    interpreter.stateForTesting().fpr[6] = 0x00000000U;  // 0
    interpreter.stateForTesting().fpr[8] = 0x00000000U;  // 0
    interpreter.stateForTesting().fpr[10] = 0xC0800000U; // -4

    check(interpreter.step().status == EeStepStatus::Executed,
          "CVT.W.S executes");
    check(interpreter.state().fpr[2] == 3U,
          "CVT.W.S truncates a positive fractional value toward zero");
    check(interpreter.step().status == EeStepStatus::Executed,
          "CVT.S.W executes");
    check(interpreter.state().fpr[4] == 0xC0400000U,
          "CVT.S.W converts a signed word to the R5900 single format");

    check(interpreter.step().status == EeStepStatus::Executed,
          "DIV.S by zero executes without a CPU floating-point exception");
    check(interpreter.state().fpr[7] == 0x7FFFFFFFU &&
              (interpreter.state().fcr31 & 0x00010000U) != 0U &&
              (interpreter.state().fcr31 & (1U << 5U)) != 0U,
          "DIV.S by zero writes Fmax and sets D cause and sticky flags");

    check(interpreter.step().status == EeStepStatus::Executed,
          "0/0 executes without a CPU floating-point exception");
    check(interpreter.state().fpr[9] == 0x7FFFFFFFU &&
              (interpreter.state().fcr31 & (1U << 17U)) != 0U &&
              (interpreter.state().fcr31 & (1U << 6U)) != 0U &&
              (interpreter.state().fcr31 & (1U << 5U)) != 0U,
          "0/0 sets invalid cause while preserving the previous divide sticky flag");

    check(interpreter.step().status == EeStepStatus::Executed,
          "negative SQRT.S executes");
    check(interpreter.state().fpr[11] == 0x40000000U &&
              (interpreter.state().fcr31 & (1U << 17U)) != 0U,
          "negative SQRT.S produces sqrt(abs(x)) and records invalid operation");

    check(interpreter.step().status == EeStepStatus::Executed,
          "ADDA.S updates the accumulator");
    check(interpreter.state().fpuAccumulator == 0x3F400000U,
          "ADDA.S accumulates 3.75 + (-3) into ACC");
    check(interpreter.step().status == EeStepStatus::Executed,
          "MADD.S combines ACC and a product");
    check(interpreter.state().fpr[13] == 0xC1280000U,
          "MADD.S writes ACC + 3.75 * (-3) to its destination FPR");
    check((interpreter.state().fcr31 & 0x0003C000U) == 0U &&
              (interpreter.state().fcr31 & 0x00000060U) == 0x60U,
          "ordinary arithmetic clears current causes but preserves sticky D and I");
}

void testCop1BranchDelayAndCoprocessorUnusable() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeCop1(0x10U, 2U, 1U, 0U, 0x34U), // C.LT.S f1,f2
        (0x11U << 26U) | (0x08U << 21U) | (1U << 16U) | 2U, // BC1T +2
        encodeI(0x09U, 0U, 3U, 11), // branch delay slot
        encodeI(0x09U, 0U, 3U, 22), // skipped
        encodeI(0x09U, 0U, 4U, 33)  // branch target
    };
    writeProgram(memory, 0U, program,
                 sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().fpr[1] = 0x3F800000U; // 1
    interpreter.stateForTesting().fpr[2] = 0x40000000U; // 2

    check(interpreter.step().status == EeStepStatus::Executed,
          "COP1 comparison executes before branch evaluation");
    check(interpreter.step().status == EeStepStatus::Executed &&
              interpreter.state().branchPending,
          "BC1T schedules the standard MIPS branch delay slot");
    check(interpreter.step().status == EeStepStatus::Executed &&
              interpreter.state().gpr[3].low == 11U &&
              interpreter.state().pc == 0x80000010U,
          "BC1T executes its delay slot and redirects to the target");
    check(interpreter.step().status == EeStepStatus::Executed &&
              interpreter.state().gpr[4].low == 33U,
          "execution resumes at the BC1T target");

    const std::uint32_t floatingAdd =
        encodeCop1(0x10U, 2U, 1U, 3U, 0x00U);
    check(memory.write32(0x100U, floatingAdd),
          "write COP1 opcode for coprocessor-unusable check");
    interpreter.stateForTesting().pc = 0x80000100U;
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) &
            ~(EeCop0::kStatusErl | (1U << 29U)));
    const auto unavailable = interpreter.step();
    check(unavailable.status == EeStepStatus::Exception &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) ==
                  static_cast<std::uint32_t>(EeExceptionCode::CoprocessorUnusable),
          "COP1 raises Coprocessor Unusable when Status.CU1 is clear");
}

void testCop0DmacConditionBranches() {
    check(EeInterpreter::shouldTakeCop0Branch(false, false),
          "BC0F/BC0FL take the branch when CPCOND0 is false");
    check(!EeInterpreter::shouldTakeCop0Branch(true, false),
          "BC0F/BC0FL do not take the branch when CPCOND0 is true");
    check(EeInterpreter::shouldTakeCop0Branch(true, true),
          "BC0T/BC0TL take the branch when CPCOND0 is true");
    check(!EeInterpreter::shouldTakeCop0Branch(false, true),
          "BC0T/BC0TL do not take the branch when CPCOND0 is false");

    check(EeDmac::evaluateCop0Condition0(0U, 0U),
          "CPCOND0 is true when no channels are selected");
    check(!EeDmac::evaluateCop0Condition0(1U << 8U, (1U << 8U) | (1U << 9U)),
          "CPCOND0 is false when one selected channel has not completed");
    check(EeDmac::evaluateCop0Condition0((1U << 8U) | (1U << 9U),
                                         (1U << 8U) | (1U << 9U)),
          "CPCOND0 becomes true when every selected channel is complete");
    check(EeDmac::evaluateCop0Condition0(0xFFFFFFFFU, 0U),
          "CPCOND0 ignores completion flags outside the ten channel bits");

    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    constexpr std::uint32_t kUncached = 0xA0000000U;
    constexpr std::uint32_t kDmacControl = kUncached | EeDmac::kControl;
    constexpr std::uint32_t kDmacStatus = kUncached | EeDmac::kStatus;
    constexpr std::uint32_t kDmacPcr = kUncached | EeDmac::kPriorityControl;
    constexpr std::uint32_t kD8Chcr = kUncached | EeDmac::kSprFromChcr;
    constexpr std::uint32_t kD8Madr = kUncached | EeDmac::kSprFromMadr;
    constexpr std::uint32_t kD8Qwc = kUncached | EeDmac::kSprFromQwc;
    constexpr std::uint32_t kD8Sadr = kUncached | EeDmac::kSprFromSadr;
    constexpr std::uint32_t kD9Chcr = kUncached | EeDmac::kSprToChcr;
    constexpr std::uint32_t kD9Madr = kUncached | EeDmac::kSprToMadr;
    constexpr std::uint32_t kD9Qwc = kUncached | EeDmac::kSprToQwc;
    constexpr std::uint32_t kD9Sadr = kUncached | EeDmac::kSprToSadr;
    constexpr std::uint32_t kCpcConditionMask = (1U << 8U) | (1U << 9U);

    const std::uint32_t program[] = {
        encodeI(0x10U, 8U, 0U, 2),  // BC0F -> index 3 while condition is false
        encodeI(0x09U, 0U, 1U, 1),  // delay slot
        encodeI(0x09U, 0U, 2U, 2),  // skipped
        encodeI(0x10U, 8U, 3U, 2),  // BC0TL -> skip its delay slot while false
        encodeI(0x09U, 0U, 3U, 3),  // annulled delay slot
        encodeI(0x09U, 0U, 4U, 4),  // fallthrough
        encodeI(0x10U, 8U, 1U, 2),  // BC0T -> index 9 after both DMAs complete
        encodeI(0x09U, 0U, 5U, 5),  // delay slot
        encodeI(0x09U, 0U, 6U, 6),  // skipped
        encodeI(0x10U, 8U, 2U, 2),  // BC0FL -> annul delay slot while condition is true
        encodeI(0x09U, 0U, 7U, 7),  // annulled delay slot
        encodeI(0x09U, 0U, 8U, 8),  // fallthrough
        encodeI(0x10U, 8U, 4U, 0)   // reserved BC0 encoding
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    check(bus.write32(kDmacControl, 1U).succeeded() &&
              bus.write32(kDmacPcr, kCpcConditionMask).succeeded(),
          "enable EE DMAC and select channels 8/9 for CPCOND0");
    check(!bus.dmacUnit().cop0Condition0(),
          "CPCOND0 is false until every selected channel completion flag is set");

    interpreter.stateForTesting().pc = 0x80000000U;
    const auto bc0f = interpreter.step();
    check(bc0f.status == EeStepStatus::Executed &&
              interpreter.state().branchPending &&
              interpreter.state().branchTarget == 0x8000000CU,
          "BC0F branches while CPCOND0 is false");
    check(interpreter.step().status == EeStepStatus::Executed &&
              interpreter.state().pc == 0x8000000CU &&
              interpreter.state().gpr[1].low == 1U,
          "BC0F executes its delay slot before the target");

    const auto bc0tl = interpreter.step();
    check(bc0tl.status == EeStepStatus::Executed &&
              !interpreter.state().branchPending &&
              interpreter.state().pc == 0x80000014U,
          "BC0TL annuls its delay slot when CPCOND0 is false");
    check(interpreter.step().status == EeStepStatus::Executed &&
              interpreter.state().pc == 0x80000018U &&
              interpreter.state().gpr[4].low == 4U,
          "BC0TL resumes at the first instruction after its annulled delay slot");

    // Complete both selected EE channels through the real bus/DMAC path.
    const std::uint64_t source = 0x8877665544332211ULL;
    check(memory.write64(EeMemory::kScratchpadBase, source) &&
              memory.write64(0x00100010U, 0x1020304050607080ULL),
          "seed D8 and D9 data for the CPCOND0 integration test");
    check(bus.write32(kD8Madr, 0x00100000U).succeeded() &&
              bus.write32(kD8Qwc, 1U).succeeded() &&
              bus.write32(kD8Sadr, 0U).succeeded() &&
              bus.write32(kD8Chcr, EeDmac::kChcrStartMask).succeeded(),
          "complete D8 through the EE DMAC");
    check(!bus.dmacUnit().cop0Condition0(),
          "CPCOND0 remains false while selected channel D9 is incomplete");
    check(bus.write32(kD9Madr, 0x00100010U).succeeded() &&
              bus.write32(kD9Qwc, 1U).succeeded() &&
              bus.write32(kD9Sadr, 0x10U).succeeded() &&
              bus.write32(kD9Chcr, EeDmac::kChcrStartMask).succeeded(),
          "complete D9 through the EE DMAC");
    check(bus.dmacUnit().cop0Condition0(),
          "CPCOND0 becomes true when every selected CIS flag is latched");

    const auto bc0t = interpreter.step();
    check(bc0t.status == EeStepStatus::Executed &&
              interpreter.state().branchPending &&
              interpreter.state().branchTarget == 0x80000024U,
          "BC0T branches when CPCOND0 becomes true");
    check(interpreter.step().status == EeStepStatus::Executed &&
              interpreter.state().pc == 0x80000024U &&
              interpreter.state().gpr[5].low == 5U,
          "BC0T retires its delay slot before the branch target");

    const auto bc0fl = interpreter.step();
    check(bc0fl.status == EeStepStatus::Executed &&
              !interpreter.state().branchPending &&
              interpreter.state().pc == 0x8000002CU,
          "BC0FL annuls its delay slot when CPCOND0 is true");

    check(bus.write32(kDmacStatus, 1U << 8U).succeeded() &&
              !bus.dmacUnit().cop0Condition0(),
          "clearing a selected D_STAT completion flag clears CPCOND0 combinationally");

    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    interpreter.stateForTesting().pc = 0x80000030U;
    const auto reserved = interpreter.step();
    check(reserved.status == EeStepStatus::Exception &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) ==
                  static_cast<std::uint32_t>(EeExceptionCode::ReservedInstruction),
          "BC0 rejects reserved rt encodings with Reserved Instruction");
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

void testVu0Cop2RegisterAndMemoryTransfers() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    constexpr std::uint64_t sourceLow = 0x112233445566CDEFULL;
    constexpr std::uint64_t sourceHigh = 0x99AABBCCDDEEFF00ULL;
    constexpr std::uint64_t loadedLow = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t loadedHigh = 0xFEDCBA9876543210ULL;
    check(memory.write64(0x00100000U, loadedLow) &&
              memory.write64(0x00100008U, loadedHigh),
          "seed memory for VU0 LQC2/SQC2 tests");

    const std::uint32_t program[] = {
        encodeCop2Transfer(0x05U, 1U, 3U),       // QMTC2 r1,vf03
        encodeCop2Transfer(0x01U, 2U, 3U),       // QMFC2 r2,vf03
        encodeI(0x36U, 4U, 5U, 0),               // LQC2 vf05,0(r4)
        encodeCop2Transfer(0x01U, 6U, 5U),       // QMFC2 r6,vf05
        encodeI(0x3EU, 4U, 5U, 0x10),            // SQC2 vf05,16(r4)
        encodeCop2Transfer(0x05U, 1U, 0U),       // QMTC2 r1,vf00 (ignored)
        encodeCop2Transfer(0x01U, 7U, 0U),       // QMFC2 r7,vf00
        encodeI(0x3EU, 4U, 0U, 0x20),            // SQC2 vf00,32(r4)
        encodeCop2Transfer(0x02U, 8U, 3U),       // CFC2 r8,vi03
        encodeCop2Transfer(0x06U, 1U, 4U),       // CTC2 r1,vi04
        encodeCop2Transfer(0x02U, 9U, 0U)        // CFC2 r9,vi00
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1] = {sourceLow, sourceHigh};
    interpreter.stateForTesting().gpr[4].low = 0xFFFFFFFF80100000ULL;
    interpreter.stateForTesting().vu0.integerRegisters[3] = 0xFF80U;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "supported VU0 COP2 register or memory transfer executes");
    }

    const auto& state = interpreter.state();
    check(state.gpr[2].low == sourceLow && state.gpr[2].high == sourceHigh,
          "QMTC2/QMFC2 preserve all 128 bits of a vector register");
    check(state.gpr[6].low == loadedLow && state.gpr[6].high == loadedHigh,
          "LQC2 loads both 64-bit halves into the selected VF register");

    std::uint64_t storedLow = 0U;
    std::uint64_t storedHigh = 0U;
    const auto stored = bus.read128(0x80100010U, storedLow, storedHigh);
    check(stored.succeeded() && storedLow == loadedLow &&
              storedHigh == loadedHigh,
          "SQC2 writes the complete VU0 vector register through the EE bus");

    check(state.gpr[7].low == 0U &&
              state.gpr[7].high == 0x3F80000000000000ULL,
          "VF00 is hardwired to the vector {0,0,0,1}");
    storedLow = 0U;
    storedHigh = 0U;
    const auto storedVf0 = bus.read128(0x80100020U, storedLow, storedHigh);
    check(storedVf0.succeeded() && storedLow == 0U &&
              storedHigh == 0x3F80000000000000ULL,
          "SQC2 reads the constant VF00 value rather than a writable backing slot");

    check(state.gpr[8].low == 0x000000000000FF80ULL,
          "CFC2 zero-extends the selected 16-bit VI register");
    check(state.vu0.integerRegisters[4] == 0xCDEFU &&
              state.gpr[9].low == 0U,
          "CTC2 writes VI registers while VI00 remains hardwired to zero");
}

void testVu0IntegerMacroOperations() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeVu0Macro(0U, 2U, 1U, 3U, 0x30U), // VIADD vi3,vi1,vi2
        encodeVu0Macro(0U, 2U, 3U, 4U, 0x31U), // VISUB vi4,vi3,vi2
        encodeVu0Macro(0U, 5U, 4U, 31U, 0x32U), // VIADDI vi5,vi4,-1
        encodeVu0Macro(0U, 4U, 3U, 6U, 0x34U), // VIAND vi6,vi3,vi4
        encodeVu0Macro(0U, 4U, 3U, 7U, 0x35U), // VIOR vi7,vi3,vi4
        encodeVu0Macro(0x0AU, 2U, 1U, 0U, 0x30U), // VIADD vi0,vi1,vi2 (discard)
        encodeCop2Transfer(0x02U, 8U, 3U), // CFC2 r8,vi3
        encodeCop2Transfer(0x02U, 9U, 4U), // CFC2 r9,vi4
        encodeCop2Transfer(0x02U, 10U, 5U), // CFC2 r10,vi5
        encodeCop2Transfer(0x02U, 11U, 6U), // CFC2 r11,vi6
        encodeCop2Transfer(0x02U, 12U, 7U), // CFC2 r12,vi7
        encodeCop2Transfer(0x02U, 13U, 0U) // CFC2 r13,vi0
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().vu0.integerRegisters[1] = 0x7FFFU;
    interpreter.stateForTesting().vu0.integerRegisters[2] = 0x0002U;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "supported VU0 integer macro operation or CFC2 executes");
    }

    const auto& state = interpreter.state();
    check(state.vu0.integerRegisters[3] == 0x8001U &&
              state.gpr[8].low == 0x8001U,
          "VIADD wraps the 16-bit result and CFC2 zero-extends it");
    check(state.vu0.integerRegisters[4] == 0x7FFFU &&
              state.gpr[9].low == 0x7FFFU,
          "VISUB wraps the 16-bit result and preserves VI source values");
    check(state.vu0.integerRegisters[5] == 0x7FFEU &&
              state.gpr[10].low == 0x7FFEU,
          "VIADDI sign-extends its five-bit immediate");
    check(state.vu0.integerRegisters[6] == 0x0001U &&
              state.gpr[11].low == 0x0001U,
          "VIAND operates on the low 16-bit integer-register values");
    check(state.vu0.integerRegisters[7] == 0xFFFFU &&
              state.gpr[12].low == 0xFFFFU,
          "VIOR operates on the low 16-bit integer-register values");
    check(state.vu0.integerRegisters[0] == 0U &&
              state.gpr[13].low == 0U,
          "VI00 remains hardwired to zero and ignores macro writes");
}

void testVu0VectorMacroMoveOperations() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeVu0Macro(0x0BU, 5U, 2U, 7U, 0x3DU), // VABS VF05,VF02 (X/Z/W)
        encodeVu0Macro(0x06U, 6U, 4U, 12U, 0x3CU), // VMOVE VF06,VF04 (Y/Z)
        encodeVu0Macro(0x0FU, 7U, 3U, 12U, 0x3DU)  // VMR32 VF07,VF03
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    auto& vu0 = interpreter.stateForTesting().vu0;
    vu0.vectorRegisters[2] = {
        0x40000000BF800000ULL, // X=-1.0, Y=2.0
        0x40800000C0400000ULL  // Z=-3.0, W=4.0
    };
    vu0.vectorRegisters[5] = {
        0x2222222211111111ULL,
        0x4444444433333333ULL
    };
    vu0.vectorRegisters[4] = {
        0xBBBBBBBBAAAAAAAAULL,
        0xDDDDDDDDCCCCCCCCULL
    };
    vu0.vectorRegisters[6] = {
        0x6666666655555555ULL,
        0x8888888877777777ULL
    };
    vu0.vectorRegisters[3] = {
        0x0000000200000001ULL,
        0x0000000400000003ULL
    };
    vu0.vectorRegisters[7] = {
        0xBBBBBBBBAAAAAAAAULL,
        0xDDDDDDDDCCCCCCCCULL
    };

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "supported VU0 vector move macro operation executes");
    }

    const auto& state = interpreter.state();
    check(state.vu0.vectorRegisters[5].low == 0x222222223F800000ULL &&
              state.vu0.vectorRegisters[5].high == 0x4080000040400000ULL,
          "VABS clears selected sign bits and preserves masked-off components");
    check(state.vu0.vectorRegisters[6].low == 0xBBBBBBBB55555555ULL &&
              state.vu0.vectorRegisters[6].high == 0x88888888CCCCCCCCULL,
          "VMOVE copies only selected components and leaves other destination lanes intact");
    check(state.vu0.vectorRegisters[7].low == 0x0000000300000002ULL &&
              state.vu0.vectorRegisters[7].high == 0x0000000100000004ULL,
          "VMR32 rotates X/Y/Z/W source components in architectural order");
}

void testVu0VectorNoOperation() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    // SPECIAL2 index 47 is encoded by SA=11 and function=0x3F.
    const std::uint32_t vnop =
        encodeVu0Macro(0x0FU, 5U, 4U, 11U, 0x3FU);
    check(memory.write32(0U, vnop), "write VU0 VNOP instruction");
    interpreter.stateForTesting().pc = 0x80000000U;
    auto& vu0 = interpreter.stateForTesting().vu0;
    vu0.integerRegisters[3] = 0xA55AU;
    vu0.vectorRegisters[5] = {
        0x0123456789ABCDEFULL,
        0xFEDCBA9876543210ULL
    };
    const EeGpr128 vectorBefore = vu0.vectorRegisters[5];
    const auto integerBefore = vu0.integerRegisters;

    const auto result = interpreter.step();
    const auto& after = interpreter.state().vu0;
    check(result.status == EeStepStatus::Executed &&
              interpreter.state().pc == 0x80000004U,
          "VNOP is accepted and retires as a VU0 macro instruction");
    check(after.vectorRegisters[5].low == vectorBefore.low &&
              after.vectorRegisters[5].high == vectorBefore.high &&
              after.integerRegisters == integerBefore,
          "VNOP leaves vector and integer register files unchanged");
}

void testVu0VectorIntegerTransferOperations() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeVu0Macro(0x0AU, 3U, 2U, 15U, 0x3DU), // VMFIR VF3,VI2 (X/Z)
        encodeVu0Macro(0x02U, 6U, 3U, 15U, 0x3CU), // VMTIR VI6,VF3.Z
        encodeVu0Macro(0x03U, 7U, 3U, 15U, 0x3CU), // VMTIR VI7,VF3.W
        encodeVu0Macro(0x0FU, 4U, 0U, 15U, 0x3DU), // VMFIR VF4,VI0 (all)
        encodeVu0Macro(0x03U, 0U, 3U, 15U, 0x3CU), // VMTIR VI0,VF3.W (discard)
        encodeCop2Transfer(0x02U, 8U, 6U),         // CFC2 r8,VI6
        encodeCop2Transfer(0x02U, 9U, 7U),         // CFC2 r9,VI7
        encodeCop2Transfer(0x02U, 10U, 0U)         // CFC2 r10,VI0
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;

    auto& vu0 = interpreter.stateForTesting().vu0;
    vu0.integerRegisters[2] = 0x8001U;
    vu0.vectorRegisters[3] = {
        0x1122334455667788ULL,
        0xDDEEFF0099AABBCCULL
    };
    vu0.vectorRegisters[4] = {
        0x2222222211111111ULL,
        0x4444444433333333ULL
    };

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "supported VU0 VF/VI transfer or CFC2 instruction executes");
    }

    const auto& state = interpreter.state();
    check(state.vu0.vectorRegisters[3].low == 0x11223344FFFF8001ULL &&
              state.vu0.vectorRegisters[3].high == 0xDDEEFF00FFFF8001ULL,
          "VMFIR sign-extends a 16-bit VI source into selected VF components");
    check(state.gpr[8].low == 0x8001U &&
              state.gpr[9].low == 0xFF00U,
          "VMTIR extracts the low halfword from the selected VF component");
    check(state.vu0.vectorRegisters[4].low == 0U &&
              state.vu0.vectorRegisters[4].high == 0U,
          "VMFIR reads hardwired VI00 as zero for every selected component");
    check(state.vu0.integerRegisters[0] == 0U &&
              state.gpr[10].low == 0U,
          "VMTIR cannot modify hardwired VI00");
}

void testVu0Cop2ConditionalBranches() {
    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        const std::uint32_t program[] = {
            encodeCop2Transfer(0x02U, 5U, 29U), // CFC2 r5,VPU_STAT
            encodeCop2Branch(0x01U, 2U),        // BC2T target=PC+12
            encodeI(0x09U, 0U, 1U, 11),          // delay slot
            encodeI(0x09U, 0U, 2U, 22),          // skipped
            encodeI(0x09U, 0U, 3U, 33)           // branch target
        };
        writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
        interpreter.stateForTesting().pc = 0x80000000U;
        interpreter.stateForTesting().vu0.vpuStatus = 1U << 8U;

        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().gpr[5].low == 0x100U,
              "CFC2 reads the modeled VPU_STAT control register");
        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().branchPending,
              "BC2T schedules a taken branch when VPU_STAT bit 8 is set");
        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().gpr[1].low == 11U &&
                  interpreter.state().pc == 0x80000010U,
              "BC2T executes its delay slot before redirecting to the target");
        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().gpr[3].low == 33U &&
                  interpreter.state().gpr[2].low == 0U,
              "BC2T continues at the target without executing fall-through code");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        const std::uint32_t program[] = {
            encodeCop2Branch(0x03U, 2U),        // BC2TL; false, so annul delay slot
            encodeI(0x09U, 0U, 1U, 11),
            encodeI(0x09U, 0U, 2U, 22)
        };
        writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
        interpreter.stateForTesting().pc = 0x80000000U;

        check(interpreter.step().status == EeStepStatus::Executed &&
                  !interpreter.state().branchPending &&
                  interpreter.state().pc == 0x80000008U,
              "BC2TL annuls the delay slot when its condition is false");
        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().gpr[1].low == 0U &&
                  interpreter.state().gpr[2].low == 22U,
              "BC2TL resumes at fall-through after annulling the delay slot");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        const std::uint32_t program[] = {
            encodeCop2Branch(0x00U, 1U),        // BC2F; false condition, taken
            encodeI(0x09U, 0U, 1U, 11),          // delay slot
            encodeI(0x09U, 0U, 2U, 22)           // target
        };
        writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
        interpreter.stateForTesting().pc = 0x80000000U;

        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().branchPending,
              "BC2F branches when VPU_STAT bit 8 is clear");
        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().gpr[1].low == 11U &&
                  interpreter.state().pc == 0x80000008U,
              "BC2F preserves its ordinary branch delay slot");
        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().gpr[2].low == 22U,
              "BC2F reaches its branch target");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        EeInterpreter interpreter(bus, cop0);

        const std::uint32_t program[] = {
            encodeCop2Branch(0x02U, 1U),        // BC2FL; true, so annul delay slot
            encodeI(0x09U, 0U, 1U, 11),
            encodeI(0x09U, 0U, 2U, 22)
        };
        writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
        interpreter.stateForTesting().pc = 0x80000000U;
        interpreter.stateForTesting().vu0.vpuStatus = 1U << 8U;

        check(interpreter.step().status == EeStepStatus::Executed &&
                  !interpreter.state().branchPending &&
                  interpreter.state().pc == 0x80000008U,
              "BC2FL annuls the delay slot when its condition is true");
        check(interpreter.step().status == EeStepStatus::Executed &&
                  interpreter.state().gpr[1].low == 0U &&
                  interpreter.state().gpr[2].low == 22U,
              "BC2FL resumes at fall-through after annulling the delay slot");
    }
}

void testVu0Cop2ControlRegisters() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    constexpr std::uint32_t source = 0xA5C3E7F1U;
    constexpr std::uint32_t initialMac = 0x12345678U;
    constexpr std::uint32_t initialTpc = 0x87654321U;
    constexpr std::uint32_t initialVpuStatus = 1U << 8U;

    const std::uint32_t program[] = {
        encodeCop2Transfer(0x06U, 1U, 16U), // CTC2 r1,STATUS
        encodeCop2Transfer(0x02U, 2U, 16U), // CFC2 r2,STATUS
        encodeCop2Transfer(0x06U, 1U, 18U), // CTC2 r1,CLIP
        encodeCop2Transfer(0x02U, 3U, 18U), // CFC2 r3,CLIP
        encodeCop2Transfer(0x06U, 1U, 20U), // CTC2 r1,R
        encodeCop2Transfer(0x02U, 4U, 20U), // CFC2 r4,R
        encodeCop2Transfer(0x06U, 1U, 21U), // CTC2 r1,I
        encodeCop2Transfer(0x02U, 5U, 21U), // CFC2 r5,I
        encodeCop2Transfer(0x06U, 1U, 22U), // CTC2 r1,Q
        encodeCop2Transfer(0x02U, 6U, 22U), // CFC2 r6,Q
        encodeCop2Transfer(0x06U, 1U, 27U), // CTC2 r1,CMSAR0
        encodeCop2Transfer(0x02U, 7U, 27U), // CFC2 r7,CMSAR0
        encodeCop2Transfer(0x06U, 1U, 28U), // CTC2 r1,FBRST
        encodeCop2Transfer(0x02U, 8U, 28U), // CFC2 r8,FBRST
        encodeCop2Transfer(0x06U, 1U, 17U), // CTC2 r1,MAC (read-only)
        encodeCop2Transfer(0x02U, 9U, 17U), // CFC2 r9,MAC
        encodeCop2Transfer(0x06U, 1U, 26U), // CTC2 r1,TPC (read-only)
        encodeCop2Transfer(0x02U, 10U, 26U),// CFC2 r10,TPC
        encodeCop2Transfer(0x06U, 1U, 29U), // CTC2 r1,VPU_STAT (read-only)
        encodeCop2Transfer(0x02U, 11U, 29U) // CFC2 r11,VPU_STAT
    };
    writeProgram(memory, 0U, program, sizeof(program) / sizeof(program[0]));
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = source;
    interpreter.stateForTesting().vu0.controlRegisters[0U] = 0x35U;
    interpreter.stateForTesting().vu0.controlRegisters[1U] = initialMac;
    interpreter.stateForTesting().vu0.controlRegisters[10U] = initialTpc;
    interpreter.stateForTesting().vu0.vpuStatus = initialVpuStatus;

    for (std::size_t index = 0U;
         index < sizeof(program) / sizeof(program[0]); ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "supported VU0 control-register transfer executes");
    }

    const auto& vu0 = interpreter.state().vu0;
    const auto& gpr = interpreter.state().gpr;
    check(vu0.controlRegisters[0U] == 0x000007F5U &&
              gpr[2].low == 0x000007F5U,
          "CTC2 STATUS preserves read-only low flags and updates sticky bits only");
    check(vu0.controlRegisters[2U] == source &&
              gpr[3].low == signExtend32ForTest(source),
          "CTC2/CFC2 transfer the CLIP flag register");
    check(vu0.controlRegisters[4U] == ((source & 0x007FFFFFU) | 0x3F800000U) &&
              gpr[4].low == (source & 0x007FFFFFU),
          "VU0 R register fixes its exponent and exposes only the mantissa");
    check(vu0.controlRegisters[5U] == source &&
              vu0.controlRegisters[6U] == source &&
              gpr[5].low == signExtend32ForTest(source) &&
              gpr[6].low == signExtend32ForTest(source),
          "CTC2/CFC2 retain the scalar I and Q registers");
    check(vu0.controlRegisters[11U] == source &&
              gpr[7].low == signExtend32ForTest(source),
          "CTC2/CFC2 retain the CMSAR0 microprogram address without starting it");
    check(vu0.controlRegisters[12U] == (source & 0x00000C0CU) &&
              gpr[8].low == signExtend32ForTest(source & 0x00000C0CU),
          "FBRST retains only its documented configuration bits");
    check(vu0.controlRegisters[1U] == initialMac &&
              vu0.controlRegisters[10U] == initialTpc &&
              vu0.vpuStatus == initialVpuStatus &&
              gpr[9].low == signExtend32ForTest(initialMac) &&
              gpr[10].low == signExtend32ForTest(initialTpc) &&
              gpr[11].low == signExtend32ForTest(initialVpuStatus),
          "MAC, TPC and VPU_STAT ignore CTC2 writes and remain readable");

    {
        EeMemory resetMemory;
        EeCop0 resetCop0;
        resetCop0.reset();
        EeMemoryBus resetBus(resetMemory, resetCop0);
        EeInterpreter resetInterpreter(resetBus, resetCop0);

        const std::uint32_t resetProgram[] = {
            encodeCop2Transfer(0x06U, 1U, 28U), // CTC2 r1,FBRST: reset VU0
            encodeCop2Transfer(0x02U, 2U, 29U), // CFC2 r2,VPU_STAT
            encodeCop2Transfer(0x02U, 3U, 28U)  // CFC2 r3,FBRST
        };
        writeProgram(resetMemory, 0U, resetProgram,
                     sizeof(resetProgram) / sizeof(resetProgram[0]));
        resetInterpreter.stateForTesting().pc = 0x80000000U;
        resetInterpreter.stateForTesting().gpr[1].low = 0x00000C02U;
        resetInterpreter.stateForTesting().vu0.vpuStatus = 0x000001FFU;
        resetInterpreter.stateForTesting().vu0.controlRegisters[12U] = 0x0000000CU;

        for (std::size_t index = 0U;
             index < sizeof(resetProgram) / sizeof(resetProgram[0]); ++index) {
            check(resetInterpreter.step().status == EeStepStatus::Executed,
                  "VU0 FBRST reset sequence executes");
        }
        check(resetInterpreter.state().vu0.vpuStatus == 0x00000100U &&
                  resetInterpreter.state().gpr[2].low == 0x00000100U,
              "VU0 reset clears its low status byte and preserves upper status bits");
        check(resetInterpreter.state().vu0.controlRegisters[12U] == 0x00000C00U &&
                  resetInterpreter.state().gpr[3].low == 0x00000C00U,
              "VU0 reset clears FBRST strobe bits but retains configuration bits");
    }

}

void testVu0CoprocessorUnusableReportsCop2() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) &
        ~(EeCop0::kStatusErl | EeCop0::kStatusCoprocessor2Usable));
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t qmfc2 = encodeCop2Transfer(0x01U, 1U, 2U);
    check(memory.write32(0U, qmfc2), "write COP2 instruction for CU2 exception test");
    interpreter.stateForTesting().pc = 0x80000000U;

    const auto result = interpreter.step();
    const std::uint32_t cause = cop0.readRegister(EeCop0::Cause);
    check(result.status == EeStepStatus::Exception &&
              ((cause >> 2U) & 0x1FU) ==
                  static_cast<std::uint32_t>(EeExceptionCode::CoprocessorUnusable),
          "using COP2 while Status.CU2 is clear raises Coprocessor Unusable");
    check(((cause >> 28U) & 0x3U) == 0U,
          "pinned cpuException clears Cause.CE when it replaces Cause with code & 0xffff");
}


void testMultiplyDivideUsesSharedDroidsx2Semantics() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    cop0.writeRegister(EeCop0::Status,
        cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    EeMemoryBus bus(memory, cop0);
    EeInterpreter interpreter(bus, cop0);

    const std::uint32_t program[] = {
        encodeR(1U, 2U, 3U, 0U, 0x18U), // MULT
        encodeR(4U, 5U, 6U, 0U, 0x19U), // MULTU
        encodeR(7U, 8U, 0U, 0U, 0x1AU), // DIV
        encodeR(9U, 10U, 0U, 0U, 0x1BU) // DIVU
    };
    writeProgram(memory, 0U, program, 4U);
    interpreter.stateForTesting().pc = 0x80000000U;
    interpreter.stateForTesting().gpr[1].low = 0xFFFFFFFFU;
    interpreter.stateForTesting().gpr[2].low = 2U;
    interpreter.stateForTesting().gpr[4].low = 0xFFFFFFFFU;
    interpreter.stateForTesting().gpr[5].low = 0xFFFFFFFFU;
    interpreter.stateForTesting().gpr[7].low = 0xFFFFFFF3U;
    interpreter.stateForTesting().gpr[8].low = 5U;
    interpreter.stateForTesting().gpr[9].low = 0xFFFFFFFFU;
    interpreter.stateForTesting().gpr[10].low = 2U;

    for (unsigned int index = 0U; index < 4U; ++index) {
        check(interpreter.step().status == EeStepStatus::Executed,
              "R5900 MULT/MULTU/DIV/DIVU instruction executes");
        if (index == 0U) {
            check(interpreter.state().lo.low == 0xFFFFFFFFFFFFFFFEULL &&
                      interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFFULL &&
                      interpreter.state().gpr[3].low == 0xFFFFFFFFFFFFFFFEULL,
                  "MULT updates HI/LO and its R5900 Rd result");
        } else if (index == 1U) {
            check(interpreter.state().lo.low == 1U &&
                      interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFEULL &&
                      interpreter.state().gpr[6].low == 1U,
                  "MULTU updates HI/LO and its R5900 Rd result");
        } else if (index == 2U) {
            check(interpreter.state().lo.low == 0xFFFFFFFFFFFFFFFEULL &&
                      interpreter.state().hi.low == 0xFFFFFFFFFFFFFFFDU,
                  "DIV preserves signed quotient and remainder semantics");
        } else {
            check(interpreter.state().lo.low == 0x7FFFFFFFU &&
                      interpreter.state().hi.low == 1U,
                  "DIVU preserves unsigned quotient and remainder semantics");
        }
    }
}

} // namespace

int main() {
    testCop0Mfc0ZeroRegisterSideEffects();
    testCop0PerformanceCounterMfc0Mtc0Selectors();
    testCop0DebugRegisterAccessIsIgnored();
    testCop0CountMfc0AndMtc0Instructions();
    testCop0TimerInterruptIsSampledAtInstructionBoundary();
    testEeShiftOperationsUseArchitecturalCountsAndSignExtension();
    testIntegerArithmeticAndZeroRegister();
    testUnsignedWordArithmeticWrapAndSignExtension();
    testIntegerComparisonInstructions();
    testSignedWordArithmetic();
    testSignedWordOverflowExceptions();
    testSignedDoublewordOverflowExceptions();
    testRealResetProbeUsesEeProcessorId();
    testBiosUsedPadduwMmi1Instruction();
    testMmiHalfwordAndByteArithmetic();
    testMmi1PackedAbsoluteCompareAndSaturatingOps();
    testMmi128BitLogicalAndHiLoTransfers();
    testMmiVariableWordShifts();
    testMmiWordMultiplyAndDivide();
    testMmiUnsignedWordMultiplyAccumulate();
    testMmiSignedWordMultiplyAccumulate();
    testMmiHalfwordMultiplyAccumulate();
    testUnassignedPackedHalfwordOpcodeRaisesReservedInstruction();
    testMmiHalfwordPairMultiplyAccumulate();
    testMmi1PadSbhAndPsubUw();
    testMmi1UpperLaneExtraction();
    testMmiSaRegisterTransfersAndQfsrv();
    testMmiHalfwordMultiplyAndWordByHalfwordDivide();
    testMmi2Mmi3PackedShufflesAndCopies();
    testMmiSecondaryHiLoBankAndArithmetic();
    testMmiWordLaneArithmeticAndComparisons();
    testSpecialMultiplyAccumulate();
    testMmiPmfhlPmthlTransfers();
    testMmiPrimaryPackedShifts();
    testMmiPlzcwLeadingSignWords();
    testMmi0SignedSaturation();
    testMmi0ExtractPackAndColorConversion();
    testCop1SinglePrecisionArithmeticAndMemoryTransfers();
    testCop1ConversionsAccumulatorAndExceptionFlags();
    testCop1BranchDelayAndCoprocessorUnusable();
    testVu0Cop2RegisterAndMemoryTransfers();
    testVu0IntegerMacroOperations();
    testVu0VectorMacroMoveOperations();
    testVu0VectorNoOperation();
    testVu0VectorIntegerTransferOperations();
    testVu0Cop2ConditionalBranches();
    testVu0Cop2ControlRegisters();
    testVu0CoprocessorUnusableReportsCop2();
    testBiosMmi3PorInstruction();
    testBranchDelaySlot();
    testMemoryLoadsStoresAndAddressExceptions();
    testBiosToolBoardIdProbeUsesIopPage3();
    testBiosStoreDoublewordToGsSmode1();
    testBusErrorReportsFaultAddress();
    testQuadwordAndUnalignedMemoryOperations();
    testVariableShiftsConditionalMovesAndTrap();
    testMultiplyDivideUsesSharedDroidsx2Semantics();
    testEiDiAndCacheHints();
    testTlbMissDuringBranchDelay();
    testCop0MovesAndEret();
    testCop0DmacConditionBranches();

    if (failures != 0) {
        std::cerr << failures << " EE interpreter test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE interpreter tests passed.\n";
    return 0;
}
