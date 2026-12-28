#pragma once

#include "droidsx2/core/ps2/ee_interpreter.hpp"

#include <cstdint>

namespace droidsx2::core::ps2 {

#if defined(__aarch64__)
// ARM64-specialized packed operations for the Droidsx2 MMI ALU.
// EeMmiAlu remains the portable semantic reference; these routines preserve
// its lane mapping while using NEON for the Android runtime fast path.
class EeMmiAluArm64 final {
public:
    static bool executeMmi0Packed(const EeGpr128& lhs,
                                  const EeGpr128& rhs,
                                  std::uint32_t subOpcode,
                                  EeGpr128& result) noexcept;
    static bool executeMmi1Packed(const EeGpr128& lhs,
                                  const EeGpr128& rhs,
                                  std::uint32_t subOpcode,
                                  EeGpr128& result) noexcept;
    static bool executeLogical(const EeGpr128& lhs,
                               const EeGpr128& rhs,
                               std::uint32_t operation,
                               EeGpr128& result) noexcept;
    static EeGpr128 addUnsignedSaturatingWords(
        const EeGpr128& lhs, const EeGpr128& rhs) noexcept;
};
#endif

} // namespace droidsx2::core::ps2
