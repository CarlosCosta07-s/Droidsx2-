#pragma once

#include "droidsx2/core/ps2/ee_interpreter.hpp"
#include "droidsx2/core/ps2/iop_interpreter.hpp"
#include "droidsx2/core/ps2/iop_clock.hpp"
#include "droidsx2/core/ps2/ee_block_profiler.hpp"
#include "droidsx2/core/ps2/ee_decoded_block_cache.hpp"
#include "droidsx2/core/ps2/ee_arm64_block_compiler.hpp"
#include "droidsx2/core/ps2/ee_arm64_executable_cache.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace droidsx2::core::ps2 {

enum class SystemState {
    Uninitialized,
    BiosLoaded,
};

enum class EeRunStopReason : std::uint8_t {
    InstructionLimitReached,
    Exception,
    BlockedByErrorLevel,
    SystemNotInitialized,
    InvalidInstructionLimit
};

struct EeTraceEntry final {
    std::uint32_t pc = 0;
    std::uint32_t instruction = 0;
    std::uint32_t nextPc = 0;
    bool inBranchDelaySlot = false;
    EeStepStatus status = EeStepStatus::Executed;
    EeMemoryFault memoryFault = EeMemoryFault::None;
    std::uint32_t exceptionVector = 0;
};

struct EeRunResult final {
    static constexpr std::size_t kRecentTraceCapacity = 16U;
    EeRunStopReason reason = EeRunStopReason::SystemNotInitialized;
    std::uint32_t requestedInstructions = 0;
    std::uint32_t executedInstructions = 0;
    std::uint64_t iopCyclesAdvanced = 0U;
    std::uint32_t iopInstructionsExecuted = 0U;
    std::uint32_t iopExceptions = 0U;
    std::uint32_t iopStartPc = 0U;
    std::uint32_t iopEndPc = 0U;
    IopStepResult lastIopStep{};
    std::uint32_t startPc = 0;
    std::uint32_t endPc = 0;
    EeStepResult lastStep{};
    std::array<EeTraceEntry, kRecentTraceCapacity> recentTrace{};
    std::size_t recentTraceCount = 0U;
    std::array<EeHotBlock, EeBlockProfiler::kHotBlockCapacity> hotBlocks{};
    EeDecodedBlockCacheStats decodedCacheStats{};
    EeArm64CodeCache::Stats arm64CodeCacheStats{};
    EeArm64ExecutableCache::Stats arm64ExecutableCacheStats{};
};

/**
 * Owns the first native PS2 system resources implemented by Droidsx2.
 * The memory bus references the memory and COP0 instances owned by this object.
 */
class Ps2System final {
public:
    static constexpr std::uint32_t kMaximumInstructionsPerCall = 1'000'000U;

    bool initialize(const std::string& biosPath, std::string* error = nullptr);
    void shutdown() noexcept;

    SystemState state() const noexcept;
    bool isInitialized() const noexcept;
    bool hasBios() const noexcept;

    /**
     * Executes a bounded number of reference-interpreter steps.
     * The caller must serialize access to the system and invoke this off the UI thread.
     * It stops immediately on an exception or an ERL-blocked exception.
     */
    EeRunResult runInstructions(std::uint32_t maximumInstructions) noexcept;

    EeMemory* memory() noexcept { return memory_.get(); }
    const EeMemory* memory() const noexcept { return memory_.get(); }
    EeCop0* cop0() noexcept { return cop0_.get(); }
    const EeCop0* cop0() const noexcept { return cop0_.get(); }
    EeMemoryBus* memoryBus() noexcept { return memoryBus_.get(); }
    const EeMemoryBus* memoryBus() const noexcept { return memoryBus_.get(); }
    IopInterpreter* iopInterpreter() noexcept { return iopInterpreter_.get(); }
    const IopInterpreter* iopInterpreter() const noexcept { return iopInterpreter_.get(); }
    EeInterpreter* interpreter() noexcept { return interpreter_.get(); }
    const EeInterpreter* interpreter() const noexcept { return interpreter_.get(); }
    const EeBlockProfiler& blockProfiler() const noexcept { return blockProfiler_; }

private:
    // Destruction order is explicit in shutdown(): interpreter first,
    // then bus, COP0 and memory, because earlier objects hold references.
    std::unique_ptr<EeMemory> memory_;
    std::unique_ptr<EeCop0> cop0_;
    std::unique_ptr<EeMemoryBus> memoryBus_;
    std::unique_ptr<IopInterpreter> iopInterpreter_;
    std::unique_ptr<EeInterpreter> interpreter_;
    EeBlockProfiler blockProfiler_{};
    EeDecodedBlockCache decodedBlockCache_{};
    EeArm64BlockCompiler arm64BlockCompiler_{};
    EeArm64CodeCache arm64CodeCache_{};
    EeArm64ExecutableCache arm64ExecutableCache_{};
    IopClockDivider iopClockDivider_{};
    std::uint32_t activeBlockStartPc_ = 0U;
    std::uint32_t activeBlockInstructionCount_ = 0U;
    SystemState state_ = SystemState::Uninitialized;
};

} // namespace droidsx2::core::ps2
