#pragma once

#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

struct EeGpr128 final {
    std::uint64_t low = 0;
    std::uint64_t high = 0;
};

struct EeVu0State final {
    std::array<EeGpr128, 32> vectorRegisters{};
    std::array<std::uint16_t, 16> integerRegisters{};
    // COP2 control register image for VU0 registers 16–31.
    // VPU_STAT is kept separate because BC2 consumes its live condition bit.
    std::array<std::uint32_t, 16> controlRegisters{};
    std::uint32_t vpuStatus = 0U;
};

struct EeCpuState final {
    std::array<EeGpr128, 32> gpr{};
    // Low 64-bit lanes are the primary HI/LO bank; high lanes back HI1/LO1.
    EeGpr128 hi{};
    EeGpr128 lo{};
    std::uint32_t pc = 0xBFC00000U;
    std::uint32_t branchTarget = 0;
    bool branchPending = false;
    std::uint64_t instructionsExecuted = 0;
    // Append coprocessor state after the original integer context so existing
    // AArch64 code-generation offsets for PC and counters stay unchanged.
    // COP1: 32 single-precision registers, ACC and FCR31.
    std::array<std::uint32_t, 32> fpr{};
    std::uint32_t fpuAccumulator = 0U;
    std::uint32_t fcr31 = 0x01000001U;
    // R5900 byte-shifter amount register used by QFSRV and SA transfer ops.
    std::uint32_t sa = 0U;
    // First VU0 macro-mode register file. VF00/VI00 are hardwired by accessors.
    EeVu0State vu0{};
};

enum class EeStepStatus : std::uint8_t {
    Executed,
    Exception,
    BlockedByErrorLevel
};

struct EeStepResult final {
    EeStepStatus status = EeStepStatus::Executed;
    std::uint32_t pcBefore = 0;
    std::uint32_t pcAfter = 0;
    std::uint32_t instruction = 0;
    bool inBranchDelaySlot = false;
    EeMemoryFault memoryFault = EeMemoryFault::None;
    std::uint32_t faultVirtualAddress = 0U;
    std::uint32_t faultPhysicalAddress = 0U;
    std::uint8_t memoryAccessWidth = 0U;
    EeTlbAccess memoryAccess = EeTlbAccess::Read;
    EeExceptionResult exception{};
};

/**
 * Initial R5900 interpreter with integer/control operations and a partial
 * single-precision COP1 implementation.
 *
 * This is not a complete EE interpreter: VU macro arithmetic/micro mode,
 * remaining VU control behavior, remaining MMI operations, functional cache
 * instructions and device timing remain incomplete.
 */
class EeInterpreter final {
public:
    EeInterpreter(EeMemoryBus& memoryBus, EeCop0& cop0) noexcept
        : memoryBus_(memoryBus), cop0_(cop0) {}

    void reset() noexcept;
    EeStepResult step() noexcept;

    /** Returns the branch outcome for BC0F/BC0T/BC0FL/BC0TL. */
    static bool shouldTakeCop0Branch(bool condition,
                                     bool branchOnTrue) noexcept;

    const EeCpuState& state() const noexcept { return state_; }
    EeCpuState& stateForTesting() noexcept { return state_; }

private:
    static std::uint64_t readGpr(const EeCpuState& state, std::uint32_t index) noexcept;
    static void writeGpr(EeCpuState& state, std::uint32_t index, std::uint64_t value) noexcept;

    EeStepResult raiseException(
        EeExceptionCode code,
        std::uint32_t instructionPc,
        bool inBranchDelaySlot,
        std::uint32_t instruction,
        std::uint8_t coprocessorNumber = 0U) noexcept;

    EeStepResult raiseMemoryException(
        const EeMemoryAccessResult& accessResult,
        EeTlbAccess access,
        std::uint32_t instructionPc,
        bool inBranchDelaySlot,
        std::uint32_t instruction) noexcept;

    EeMemoryBus& memoryBus_;
    EeCop0& cop0_;
    EeCpuState state_{};
};

} // namespace droidsx2::core::ps2
