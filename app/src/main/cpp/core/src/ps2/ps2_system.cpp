#include "droidsx2/core/ps2/ps2_system.hpp"

#include <new>
#include <utility>

namespace droidsx2::core::ps2 {

bool Ps2System::initialize(const std::string& biosPath, std::string* error) {
    shutdown();

    try {
        auto candidateMemory = std::make_unique<EeMemory>();
        if (!candidateMemory->loadBiosFile(biosPath, error)) {
            return false;
        }

        auto candidateCop0 = std::make_unique<EeCop0>();
        candidateCop0->reset();

        auto candidateBus = std::make_unique<EeMemoryBus>(*candidateMemory, *candidateCop0);
        auto candidateIopInterpreter =
            std::make_unique<IopInterpreter>(candidateBus->iopBus());
        candidateIopInterpreter->reset();

        auto candidateInterpreter = std::make_unique<EeInterpreter>(*candidateBus, *candidateCop0);
        candidateInterpreter->reset();

        memory_ = std::move(candidateMemory);
        cop0_ = std::move(candidateCop0);
        memoryBus_ = std::move(candidateBus);
        iopInterpreter_ = std::move(candidateIopInterpreter);
        interpreter_ = std::move(candidateInterpreter);
        state_ = SystemState::BiosLoaded;
        return true;
    } catch (const std::bad_alloc&) {
        shutdown();
        if (error != nullptr) {
            *error = "Memória insuficiente para inicializar os recursos do Emotion Engine.";
        }
        return false;
    }
}

void Ps2System::shutdown() noexcept {
    state_ = SystemState::Uninitialized;
    activeBlockStartPc_ = 0U;
    activeBlockInstructionCount_ = 0U;
    iopClockDivider_.reset();
    blockProfiler_.reset();
    decodedBlockCache_.reset();
    arm64CodeCache_.reset();
    arm64ExecutableCache_.reset();
    interpreter_.reset();
    iopInterpreter_.reset();
    memoryBus_.reset();
    cop0_.reset();
    memory_.reset();
}

SystemState Ps2System::state() const noexcept {
    return state_;
}

bool Ps2System::isInitialized() const noexcept {
    return state_ == SystemState::BiosLoaded &&
           hasBios() &&
           cop0_ != nullptr &&
           memoryBus_ != nullptr &&
           iopInterpreter_ != nullptr &&
           interpreter_ != nullptr;
}

bool Ps2System::hasBios() const noexcept {
    return memory_ != nullptr && memory_->hasBios();
}

EeRunResult Ps2System::runInstructions(std::uint32_t maximumInstructions) noexcept {
    EeRunResult result{};
    result.requestedInstructions = maximumInstructions;

    if (!isInitialized()) {
        result.reason = EeRunStopReason::SystemNotInitialized;
        return result;
    }

    if (maximumInstructions == 0U ||
        maximumInstructions > kMaximumInstructionsPerCall) {
        result.reason = EeRunStopReason::InvalidInstructionLimit;
        result.startPc = interpreter_->state().pc;
        result.endPc = result.startPc;
        return result;
    }

    result.startPc = interpreter_->state().pc;
    result.endPc = result.startPc;
    result.iopStartPc = iopInterpreter_->state().pc;
    result.iopEndPc = result.iopStartPc;
    const std::uint64_t initialCount = interpreter_->state().instructionsExecuted;
    const std::uint64_t initialIopCount =
        iopInterpreter_->state().instructionsExecuted;
    result.reason = EeRunStopReason::InstructionLimitReached;
    std::size_t nextTraceIndex = 0U;

    for (std::uint32_t index = 0; index < maximumInstructions; ++index) {
        result.lastStep = interpreter_->step();

        if (activeBlockInstructionCount_ == 0U) {
            activeBlockStartPc_ = result.lastStep.pcBefore;
        }
        if (activeBlockInstructionCount_ != 0xFFFFFFFFU) {
            ++activeBlockInstructionCount_;
        }

        EeTraceEntry& trace = result.recentTrace[nextTraceIndex];
        trace.pc = result.lastStep.pcBefore;
        trace.instruction = result.lastStep.instruction;
        trace.nextPc = result.lastStep.pcAfter;
        trace.inBranchDelaySlot = result.lastStep.inBranchDelaySlot;
        trace.status = result.lastStep.status;
        trace.memoryFault = result.lastStep.memoryFault;
        trace.exceptionVector = result.lastStep.exception.vectorAddress;
        nextTraceIndex = (nextTraceIndex + 1U) % EeRunResult::kRecentTraceCapacity;
        if (result.recentTraceCount < EeRunResult::kRecentTraceCapacity) {
            ++result.recentTraceCount;
        }
        // Until instruction-specific timing exists, the reference interpreter
        // advances the EE bus clock by one cycle per instruction step.
        memoryBus_->advanceCycles(1U);
        cop0_->advanceCycles(1U);
        const std::uint64_t iopCycles =
            iopClockDivider_.advanceEeCycles(1U);
        for (std::uint64_t cycle = 0U; cycle < iopCycles; ++cycle) {
            // Advance IOP-side devices before the CPU samples interrupt lines
            // at this cycle boundary.
            memoryBus_->advanceIopCycles(1U);
            ++result.iopCyclesAdvanced;
            result.lastIopStep = iopInterpreter_->step();
            if (result.lastIopStep.status == IopStepStatus::Exception &&
                result.iopExceptions != 0xFFFFFFFFU) {
                ++result.iopExceptions;
            }
        }
        result.endPc = interpreter_->state().pc;
        const std::uint64_t executed =
            interpreter_->state().instructionsExecuted - initialCount;
        result.executedInstructions = executed > maximumInstructions ?
            maximumInstructions : static_cast<std::uint32_t>(executed);

        // Keep a pending branch open across runner batches so its delay slot is
        // recorded in the same basic block as the branch instruction.
        const bool stepStopped = result.lastStep.status != EeStepStatus::Executed;
        const bool delaySlotRetired = result.lastStep.inBranchDelaySlot;
        const bool controlFlowRedirected =
            result.lastStep.pcAfter != result.lastStep.pcBefore + 4U;
        const bool branchStillPending = interpreter_->state().branchPending;
        const bool blockComplete =
            stepStopped ||
            delaySlotRetired ||
            (!branchStillPending && controlFlowRedirected);
        if (blockComplete && activeBlockInstructionCount_ != 0U) {
            blockProfiler_.recordBlock(
                activeBlockStartPc_,
                result.lastStep.pcAfter,
                activeBlockInstructionCount_);
            activeBlockInstructionCount_ = 0U;
        }

        if (result.lastStep.status == EeStepStatus::Exception) {
            result.reason = EeRunStopReason::Exception;
            break;
        }
        if (result.lastStep.status == EeStepStatus::BlockedByErrorLevel) {
            result.reason = EeRunStopReason::BlockedByErrorLevel;
            break;
        }
    }

    // If the fixed-size trace wrapped, rotate it so index zero is the oldest
    // retained instruction and the remaining entries are in execution order.
    if (result.recentTraceCount == EeRunResult::kRecentTraceCapacity &&
        nextTraceIndex != 0U) {
        const auto wrappedTrace = result.recentTrace;
        for (std::size_t index = 0U;
             index < EeRunResult::kRecentTraceCapacity; ++index) {
            result.recentTrace[index] =
                wrappedTrace[(nextTraceIndex + index) % EeRunResult::kRecentTraceCapacity];
        }
    }

    result.iopEndPc = iopInterpreter_->state().pc;
    const std::uint64_t iopExecuted =
        iopInterpreter_->state().instructionsExecuted - initialIopCount;
    result.iopInstructionsExecuted = iopExecuted > 0xFFFFFFFFULL
        ? 0xFFFFFFFFU : static_cast<std::uint32_t>(iopExecuted);

    result.hotBlocks = blockProfiler_.hottestBlocks();
    for (const EeHotBlock& hotBlock : result.hotBlocks) {
        if (hotBlock.executionCount != 0U) {
            // Only profile-selected hot blocks are pre-decoded. The reference
            // interpreter remains the execution backend at this stage.
            const EeDecodedBlockResult decoded =
                decodedBlockCache_.acquire(hotBlock.startPc, *memoryBus_);
            if (decoded.block != nullptr) {
                // Compile a bounded AArch64 integer prefix and publish it
                // through the Android-only RW -> RX cache. The entry remains
                // dormant: the reference interpreter is still the only executor.
                const auto compiled =
                    arm64CodeCache_.acquire(*decoded.block, *memoryBus_, arm64BlockCompiler_);
                if (compiled.image != nullptr) {
                    arm64ExecutableCache_.acquire(*compiled.image, *memoryBus_);
                }
            }
        }
    }
    result.decodedCacheStats = decodedBlockCache_.stats();
    result.arm64CodeCacheStats = arm64CodeCache_.stats();
    result.arm64ExecutableCacheStats = arm64ExecutableCache_.stats();
    return result;
}

} // namespace droidsx2::core::ps2
