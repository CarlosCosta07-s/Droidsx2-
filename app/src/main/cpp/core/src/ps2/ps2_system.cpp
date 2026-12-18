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
        auto candidateInterpreter = std::make_unique<EeInterpreter>(*candidateBus, *candidateCop0);
        candidateInterpreter->reset();

        memory_ = std::move(candidateMemory);
        cop0_ = std::move(candidateCop0);
        memoryBus_ = std::move(candidateBus);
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
    interpreter_.reset();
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
    const std::uint64_t initialCount = interpreter_->state().instructionsExecuted;
    result.reason = EeRunStopReason::InstructionLimitReached;

    for (std::uint32_t index = 0; index < maximumInstructions; ++index) {
        result.lastStep = interpreter_->step();
        // Until instruction-specific timing exists, the reference interpreter
        // advances the EE bus clock by one cycle per instruction step.
        memoryBus_->advanceCycles(1U);
        result.endPc = interpreter_->state().pc;
        const std::uint64_t executed =
            interpreter_->state().instructionsExecuted - initialCount;
        result.executedInstructions = executed > maximumInstructions ?
            maximumInstructions : static_cast<std::uint32_t>(executed);

        if (result.lastStep.status == EeStepStatus::Exception) {
            result.reason = EeRunStopReason::Exception;
            break;
        }
        if (result.lastStep.status == EeStepStatus::BlockedByErrorLevel) {
            result.reason = EeRunStopReason::BlockedByErrorLevel;
            break;
        }
    }

    return result;
}

} // namespace droidsx2::core::ps2
