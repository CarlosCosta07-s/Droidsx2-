#pragma once

#include "droidsx2/core/ps2/ee_interpreter.hpp"

#include <memory>
#include <string>

namespace droidsx2::core::ps2 {

enum class SystemState {
    Uninitialized,
    BiosLoaded,
};

/**
 * Owns the first native PS2 system resources implemented by Droidsx2.
 * The memory bus references the memory and COP0 instances owned by this object.
 */
class Ps2System final {
public:
    bool initialize(const std::string& biosPath, std::string* error = nullptr);
    void shutdown() noexcept;

    SystemState state() const noexcept;
    bool isInitialized() const noexcept;
    bool hasBios() const noexcept;

    EeMemory* memory() noexcept { return memory_.get(); }
    const EeMemory* memory() const noexcept { return memory_.get(); }
    EeCop0* cop0() noexcept { return cop0_.get(); }
    const EeCop0* cop0() const noexcept { return cop0_.get(); }
    EeMemoryBus* memoryBus() noexcept { return memoryBus_.get(); }
    const EeMemoryBus* memoryBus() const noexcept { return memoryBus_.get(); }
    EeInterpreter* interpreter() noexcept { return interpreter_.get(); }
    const EeInterpreter* interpreter() const noexcept { return interpreter_.get(); }

private:
    // Destruction order is explicit in shutdown(): bus first, then COP0 and RAM.
    std::unique_ptr<EeMemory> memory_;
    std::unique_ptr<EeCop0> cop0_;
    std::unique_ptr<EeMemoryBus> memoryBus_;
    std::unique_ptr<EeInterpreter> interpreter_;
    SystemState state_ = SystemState::Uninitialized;
};

} // namespace droidsx2::core::ps2
