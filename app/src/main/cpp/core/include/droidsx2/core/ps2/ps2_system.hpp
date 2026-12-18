#pragma once

#include "droidsx2/core/ps2/ee_memory.hpp"

#include <memory>
#include <string>

namespace droidsx2::core::ps2 {

enum class SystemState {
    Uninitialized,
    BiosLoaded,
};

/** Owns the first native PS2 hardware resources implemented by Droidsx2. */
class Ps2System final {
public:
    bool initialize(const std::string& biosPath, std::string* error = nullptr);
    void shutdown() noexcept;

    SystemState state() const noexcept;
    bool isInitialized() const noexcept;
    bool hasBios() const noexcept;

private:
    std::unique_ptr<EeMemory> memory_;
    SystemState state_ = SystemState::Uninitialized;
};

} // namespace droidsx2::core::ps2
