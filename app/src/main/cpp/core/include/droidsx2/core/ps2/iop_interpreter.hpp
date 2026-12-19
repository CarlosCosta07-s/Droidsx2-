#pragma once

#include "droidsx2/core/ps2/iop_memory.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

enum class IopExceptionCode : std::uint8_t {
    Interrupt = 0U,
    AddressLoad = 4U,
    AddressStore = 5U,
    InstructionBusError = 6U,
    DataBusError = 7U,
    Syscall = 8U,
    Breakpoint = 9U,
    ReservedInstruction = 10U,
    CoprocessorUnusable = 11U,
    Overflow = 12U
};

enum class IopStepStatus : std::uint8_t {
    Executed,
    Exception
};

struct IopCpuState final {
    std::array<std::uint32_t, 32> gpr{};
    std::uint32_t hi = 0U;
    std::uint32_t lo = 0U;
    std::uint32_t pc = 0xBFC00000U;
    std::uint32_t branchTarget = 0U;
    bool branchPending = false;
    std::array<std::uint32_t, 32> cop0{};
    std::uint8_t delayedLoadRegister = 0U;
    std::uint32_t delayedLoadValue = 0U;
    bool delayedLoadPending = false;
    std::uint64_t instructionsExecuted = 0U;
};

struct IopStepResult final {
    IopStepStatus status = IopStepStatus::Executed;
    std::uint32_t pcBefore = 0U;
    std::uint32_t pcAfter = 0U;
    std::uint32_t instruction = 0U;
    bool inBranchDelaySlot = false;
    bool loadDelayHazard = false;
    IopExceptionCode exceptionCode = IopExceptionCode::Interrupt;
    std::uint32_t badAddress = 0U;
};

/**
 * Initial R3000A-compatible IOP interpreter.
 *
 * Implements the base MIPS-I integer/control subset, CP0 moves/RFE,
 * byte/halfword/word memory operations, unaligned word merges, branch delay
 * slots and the one-instruction load delay. IOP MMIO, cache behavior,
 * interrupts, DMA timing and processor scheduling remain separate work.
 */
class IopInterpreter final {
public:
    explicit IopInterpreter(IopMemory& memory) noexcept : memory_(memory) {}

    void reset() noexcept;
    IopStepResult step() noexcept;

    const IopCpuState& state() const noexcept { return state_; }
    IopCpuState& stateForTesting() noexcept { return state_; }

private:
    IopStepResult raiseException(IopExceptionCode code,
                                 std::uint32_t instructionPc,
                                 bool inBranchDelaySlot,
                                 std::uint32_t instruction,
                                 std::uint32_t badAddress = 0U) noexcept;

    IopMemory& memory_;
    IopCpuState state_{};
};

} // namespace droidsx2::core::ps2
