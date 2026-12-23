#pragma once

#include <cstdint>

namespace droidsx2::core::ps2 {

// Scalar lane operations used by the R5900 MMI packed-integer instruction
// family. The caller owns the 128-bit GPR storage and lane dispatch.
class EeMmiAlu final {
public:
    static constexpr std::uint32_t addWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return lhs + rhs;
    }

    static constexpr std::uint32_t subtractWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return lhs - rhs;
    }

    static constexpr bool greaterThanSignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const bool lhsNegative = (lhs & 0x80000000U) != 0U;
        const bool rhsNegative = (rhs & 0x80000000U) != 0U;
        return lhsNegative != rhsNegative ? !lhsNegative : lhs > rhs;
    }

    static constexpr std::uint32_t maxSignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return greaterThanSignedWord(lhs, rhs) ? lhs : rhs;
    }

    static constexpr std::uint32_t addSaturatingSignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const std::uint32_t result = lhs + rhs;
        const bool lhsNegative = (lhs & 0x80000000U) != 0U;
        const bool rhsNegative = (rhs & 0x80000000U) != 0U;
        const bool resultNegative = (result & 0x80000000U) != 0U;
        if (lhsNegative == rhsNegative && lhsNegative != resultNegative) {
            return lhsNegative ? 0x80000000U : 0x7FFFFFFFU;
        }
        return result;
    }

    static constexpr std::uint32_t subtractSaturatingSignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const std::uint32_t result = lhs - rhs;
        const bool lhsNegative = (lhs & 0x80000000U) != 0U;
        const bool rhsNegative = (rhs & 0x80000000U) != 0U;
        const bool resultNegative = (result & 0x80000000U) != 0U;
        if (lhsNegative != rhsNegative && lhsNegative != resultNegative) {
            return lhsNegative ? 0x80000000U : 0x7FFFFFFFU;
        }
        return result;
    }

    static constexpr std::uint16_t addHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        return static_cast<std::uint16_t>(
            static_cast<std::uint32_t>(lhs) + rhs);
    }

    static constexpr std::uint16_t subtractHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        return static_cast<std::uint16_t>(
            static_cast<std::uint32_t>(lhs) - rhs);
    }

    static constexpr bool greaterThanSignedHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        const bool lhsNegative = (lhs & 0x8000U) != 0U;
        const bool rhsNegative = (rhs & 0x8000U) != 0U;
        return lhsNegative != rhsNegative ? !lhsNegative : lhs > rhs;
    }

    static constexpr std::uint16_t maxSignedHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        return greaterThanSignedHalfword(lhs, rhs) ? lhs : rhs;
    }
};

} // namespace droidsx2::core::ps2
