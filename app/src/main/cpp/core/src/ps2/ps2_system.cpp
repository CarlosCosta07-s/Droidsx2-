#include "droidsx2/core/ps2/ps2_system.hpp"

#include <new>
#include <utility>

namespace droidsx2::core::ps2 {

bool Ps2System::initialize(const std::string& biosPath, std::string* error) {
    shutdown();

    try {
        auto candidate = std::make_unique<EeMemory>();
        if (!candidate->loadBiosFile(biosPath, error)) {
            return false;
        }
        memory_ = std::move(candidate);
        state_ = SystemState::BiosLoaded;
        return true;
    } catch (const std::bad_alloc&) {
        if (error != nullptr) {
            *error = "Memória insuficiente para reservar a RAM do Emotion Engine.";
        }
        return false;
    }
}

void Ps2System::shutdown() noexcept {
    state_ = SystemState::Uninitialized;
    memory_.reset();
}

SystemState Ps2System::state() const noexcept {
    return state_;
}

bool Ps2System::isInitialized() const noexcept {
    return state_ == SystemState::BiosLoaded && hasBios();
}

bool Ps2System::hasBios() const noexcept {
    return memory_ != nullptr && memory_->hasBios();
}

} // namespace droidsx2::core::ps2
