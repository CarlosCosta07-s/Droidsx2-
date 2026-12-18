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

} // namespace droidsx2::core::ps2
