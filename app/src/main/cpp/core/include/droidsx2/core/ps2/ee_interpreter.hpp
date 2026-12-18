#pragma once

#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

struct EeGpr128 final {
    std::uint64_t low = 0;
    std::uint64_t high = 0;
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
 * Initial interpreter for the integer/control subset of the R5900.
 *
 * This is deliberately not advertised as a complete EE interpreter: FPU,
 * MMI, COP2/VU, cache instructions, LL/SC, unaligned merge loads/stores and
 * device timing remain unsupported and raise Reserved Instruction.
 */
class EeInterpreter final {
public:
    EeInterpreter(EeMemoryBus& memoryBus, EeCop0& cop0) noexcept
        : memoryBus_(memoryBus), cop0_(cop0) {}

    void reset() noexcept;
    EeStepResult step() noexcept;

    const EeCpuState& state() const noexcept { return state_; }
    EeCpuState& stateForTesting() noexcept { return state_; }

private:
    static std::uint64_t readGpr(const EeCpuState& state, std::uint32_t index) noexcept;
    static void writeGpr(EeCpuState& state, std::uint32_t index, std::uint64_t value) noexcept;

    EeStepResult raiseException(
        EeExceptionCode code,
        std::uint32_t instructionPc,
        bool inBranchDelaySlot,
        std::uint32_t instruction) noexcept;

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
