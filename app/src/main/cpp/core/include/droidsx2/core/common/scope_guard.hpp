// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-FileCopyrightText: 2026 Droidsx2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Adapted from PCSX2 common/ScopedGuard.h at
// https://github.com/PCSX2/pcsx2/blob/74c294ee5397f06a4b0394253f674362c883e2e8/common/ScopedGuard.h.
// The PCSX2 scope-exit pattern is retained; project-specific macros and
// dependencies were removed for the Android C++17 core.

#pragma once

#include <type_traits>
#include <utility>

namespace droidsx2::core::common {

/**
 * Runs a non-throwing cleanup callable when the guard leaves scope.
 *
 * Ownership can be transferred with move construction, dismissed when the
 * resource is committed to another owner, or triggered early with run().
 */
template <typename Callable>
class ScopeGuard final {
public:
    explicit ScopeGuard(Callable&& callable) noexcept(
        std::is_nothrow_move_constructible_v<Callable>)
        : callable_(std::forward<Callable>(callable)) {
        static_assert(std::is_nothrow_invocable_v<Callable&>,
                      "ScopeGuard cleanup callables must be noexcept");
    }

    ScopeGuard(ScopeGuard&& other) noexcept(
        std::is_nothrow_move_constructible_v<Callable>)
        : callable_(std::move(other.callable_)),
          active_(std::exchange(other.active_, false)) {}

    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
    ScopeGuard& operator=(ScopeGuard&&) = delete;

    ~ScopeGuard() noexcept {
        run();
    }

    void run() noexcept {
        if (!active_) {
            return;
        }
        active_ = false;
        callable_();
    }

    void dismiss() noexcept {
        active_ = false;
    }

    bool active() const noexcept {
        return active_;
    }

private:
    Callable callable_;
    bool active_ = true;
};

template <typename Callable>
ScopeGuard(Callable&&) -> ScopeGuard<std::decay_t<Callable>>;

} // namespace droidsx2::core::common
