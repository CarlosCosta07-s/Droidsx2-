#pragma once

#include <cstdint>

namespace droidsx2::core::ps2 {

class EeIntegerAlu final {
public:
    struct SignedResult final {
        std::uint64_t value = 0U;
        bool overflow = false;
    };

    struct WordHiLoResult final {
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
    };

    static constexpr std::uint64_t addUnsigned(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs + rhs;
    }

    static constexpr std::uint64_t subtractUnsigned(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs - rhs;
    }

    // Signed arithmetic is evaluated as unsigned bit-pattern arithmetic so
    // host-language signed overflow is never invoked.
    static constexpr SignedResult addSigned(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        const std::uint64_t value = lhs + rhs;
        const bool overflow =
            ((~(lhs ^ rhs) & (lhs ^ value)) & 0x8000000000000000ULL) != 0U;
        return {value, overflow};
    }

    static constexpr SignedResult subtractSigned(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        const std::uint64_t value = lhs - rhs;
        const bool overflow =
            (((lhs ^ rhs) & (lhs ^ value)) & 0x8000000000000000ULL) != 0U;
        return {value, overflow};
    }

    // Word-width arithmetic wraps at 32 bits and sign-extends the result
    // into the EE's 64-bit GPR lane.
    static constexpr SignedResult addSigned32(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const std::uint32_t value = lhs + rhs;
        const bool overflow =
            ((~(lhs ^ rhs) & (lhs ^ value)) & 0x80000000U) != 0U;
        const std::uint64_t extended = (value & 0x80000000U) != 0U
            ? (0xFFFFFFFF00000000ULL | value)
            : static_cast<std::uint64_t>(value);
        return {extended, overflow};
    }

    static constexpr SignedResult subtractSigned32(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const std::uint32_t value = lhs - rhs;
        const bool overflow =
            (((lhs ^ rhs) & (lhs ^ value)) & 0x80000000U) != 0U;
        const std::uint64_t extended = (value & 0x80000000U) != 0U
            ? (0xFFFFFFFF00000000ULL | value)
            : static_cast<std::uint64_t>(value);
        return {extended, overflow};
    }

    static constexpr SignedResult addSigned32Immediate(
        std::uint32_t lhs, std::uint16_t immediate) noexcept {
        const std::uint32_t rhs = (immediate & 0x8000U) != 0U
            ? (0xFFFF0000U | static_cast<std::uint32_t>(immediate))
            : static_cast<std::uint32_t>(immediate);
        return addSigned32(lhs, rhs);
    }

    static constexpr std::uint64_t signExtendWord(
        std::uint32_t value) noexcept {
        return (value & 0x80000000U) != 0U
            ? (0xFFFFFFFF00000000ULL | value)
            : static_cast<std::uint64_t>(value);
    }

    // The R5900 MULT/DIV family writes 32-bit results into sign-extended
    // 64-bit HI/LO lanes. All intermediate arithmetic is unsigned so edge
    // cases (including INT_MIN / -1) never invoke host-language UB.
    static constexpr WordHiLoResult multiplySignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const bool lhsNegative = (lhs & 0x80000000U) != 0U;
        const bool rhsNegative = (rhs & 0x80000000U) != 0U;
        const std::uint32_t lhsMagnitude = lhsNegative ? (0U - lhs) : lhs;
        const std::uint32_t rhsMagnitude = rhsNegative ? (0U - rhs) : rhs;
        std::uint64_t product =
            static_cast<std::uint64_t>(lhsMagnitude) * rhsMagnitude;
        if (lhsNegative != rhsNegative) {
            product = 0U - product;
        }
        return {
            signExtendWord(static_cast<std::uint32_t>(product)),
            signExtendWord(static_cast<std::uint32_t>(product >> 32U))
        };
    }

    static constexpr WordHiLoResult multiplyUnsignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const std::uint64_t product =
            static_cast<std::uint64_t>(lhs) * rhs;
        return {
            signExtendWord(static_cast<std::uint32_t>(product)),
            signExtendWord(static_cast<std::uint32_t>(product >> 32U))
        };
    }

    // The R5900 MADD/MADDU families add a word product to a 64-bit
    // accumulator formed from two sign-extended 32-bit HI/LO words.
    static constexpr WordHiLoResult multiplyAccumulateSignedWord(
        std::uint32_t accumulatorLow,
        std::uint32_t accumulatorHigh,
        std::uint32_t lhs,
        std::uint32_t rhs) noexcept {
        const WordHiLoResult product = multiplySignedWord(lhs, rhs);
        const std::uint64_t productBits =
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(product.high)) << 32U) |
            static_cast<std::uint32_t>(product.low);
        const std::uint64_t accumulator =
            (static_cast<std::uint64_t>(accumulatorHigh) << 32U) | accumulatorLow;
        const std::uint64_t result = accumulator + productBits;
        return {
            signExtendWord(static_cast<std::uint32_t>(result)),
            signExtendWord(static_cast<std::uint32_t>(result >> 32U))
        };
    }

    static constexpr WordHiLoResult multiplyAccumulateUnsignedWord(
        std::uint32_t accumulatorLow,
        std::uint32_t accumulatorHigh,
        std::uint32_t lhs,
        std::uint32_t rhs) noexcept {
        const WordHiLoResult product = multiplyUnsignedWord(lhs, rhs);
        const std::uint64_t productBits =
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(product.high)) << 32U) |
            static_cast<std::uint32_t>(product.low);
        const std::uint64_t accumulator =
            (static_cast<std::uint64_t>(accumulatorHigh) << 32U) | accumulatorLow;
        const std::uint64_t result = accumulator + productBits;
        return {
            signExtendWord(static_cast<std::uint32_t>(result)),
            signExtendWord(static_cast<std::uint32_t>(result >> 32U))
        };
    }

    static constexpr WordHiLoResult divideSignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const bool lhsNegative = (lhs & 0x80000000U) != 0U;
        const bool rhsNegative = (rhs & 0x80000000U) != 0U;
        if (rhs == 0U) {
            return {
                lhsNegative ? 1U : ~std::uint64_t{0},
                signExtendWord(lhs)
            };
        }
        if (lhs == 0x80000000U && rhs == 0xFFFFFFFFU) {
            return {signExtendWord(0x80000000U), 0U};
        }

        const std::uint32_t lhsMagnitude = lhsNegative ? (0U - lhs) : lhs;
        const std::uint32_t rhsMagnitude = rhsNegative ? (0U - rhs) : rhs;
        const std::uint32_t quotientMagnitude = lhsMagnitude / rhsMagnitude;
        const std::uint32_t remainderMagnitude = lhsMagnitude % rhsMagnitude;
        const std::uint32_t quotient =
            lhsNegative != rhsNegative ? (0U - quotientMagnitude) : quotientMagnitude;
        const std::uint32_t remainder =
            lhsNegative ? (0U - remainderMagnitude) : remainderMagnitude;
        return {signExtendWord(quotient), signExtendWord(remainder)};
    }

    static constexpr WordHiLoResult divideUnsignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        if (rhs == 0U) {
            return {~std::uint64_t{0}, signExtendWord(lhs)};
        }
        return {signExtendWord(lhs / rhs), signExtendWord(lhs % rhs)};
    }

    // R5900 word shifts always sign-extend their 32-bit result to the GPR lane.
    static constexpr std::uint64_t shiftLeftLogical32(
        std::uint32_t value, std::uint32_t shift) noexcept {
        return signExtendWord(value << (shift & 0x1FU));
    }

    static constexpr std::uint64_t shiftRightLogical32(
        std::uint32_t value, std::uint32_t shift) noexcept {
        return signExtendWord(value >> (shift & 0x1FU));
    }

    // Implement sign propagation with unsigned masks. This avoids relying on
    // implementation-defined right shifts of negative signed integers.
    static constexpr std::uint32_t shiftRightArithmetic32Bits(
        std::uint32_t value, std::uint32_t shift) noexcept {
        const std::uint32_t amount = shift & 0x1FU;
        if (amount == 0U) {
            return value;
        }
        const std::uint32_t shifted = value >> amount;
        return (value & 0x80000000U) != 0U
            ? (shifted | (0xFFFFFFFFU << (32U - amount)))
            : shifted;
    }

    static constexpr std::uint64_t shiftRightArithmetic32(
        std::uint32_t value, std::uint32_t shift) noexcept {
        return signExtendWord(shiftRightArithmetic32Bits(value, shift));
    }

    static constexpr std::uint64_t shiftLeftLogical64(
        std::uint64_t value, std::uint32_t shift) noexcept {
        return value << (shift & 0x3FU);
    }

    static constexpr std::uint64_t shiftRightLogical64(
        std::uint64_t value, std::uint32_t shift) noexcept {
        return value >> (shift & 0x3FU);
    }

    static constexpr std::uint64_t shiftRightArithmetic64(
        std::uint64_t value, std::uint32_t shift) noexcept {
        const std::uint32_t amount = shift & 0x3FU;
        if (amount == 0U) {
            return value;
        }
        const std::uint64_t shifted = value >> amount;
        return (value & 0x8000000000000000ULL) != 0U
            ? (shifted | (0xFFFFFFFFFFFFFFFFULL << (64U - amount)))
            : shifted;
    }

    // Variable-shift R5900 instructions use only the low five/six bits of Rs.
    // Keep these wrappers separate so the active dispatcher and the reference
    // interpreter share exactly the same guest-visible count semantics.
    static constexpr std::uint64_t shiftLeftLogicalVariable32(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return shiftLeftLogical32(value, amount & 0x1FU);
    }

    static constexpr std::uint64_t shiftRightLogicalVariable32(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return shiftRightLogical32(value, amount & 0x1FU);
    }

    static constexpr std::uint64_t shiftRightArithmeticVariable32(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return shiftRightArithmetic32(value, amount & 0x1FU);
    }

    static constexpr std::uint64_t shiftLeftLogicalVariable64(
        std::uint64_t value, std::uint32_t amount) noexcept {
        return shiftLeftLogical64(value, amount & 0x3FU);
    }

    static constexpr std::uint64_t shiftRightLogicalVariable64(
        std::uint64_t value, std::uint32_t amount) noexcept {
        return shiftRightLogical64(value, amount & 0x3FU);
    }

    static constexpr std::uint64_t shiftRightArithmeticVariable64(
        std::uint64_t value, std::uint32_t amount) noexcept {
        return shiftRightArithmetic64(value, amount & 0x3FU);
    }

    // ADDU/SUBU/ADDIU wrap at 32 bits, then sign-extend the word result.
    static constexpr std::uint64_t addUnsigned32(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return signExtendWord(lhs + rhs);
    }

    static constexpr std::uint64_t subtractUnsigned32(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return signExtendWord(lhs - rhs);
    }

    static constexpr std::uint64_t addImmediateUnsigned32(
        std::uint32_t lhs, std::uint16_t immediate) noexcept {
        const std::uint32_t rhs = (immediate & 0x8000U) != 0U
            ? (0xFFFF0000U | static_cast<std::uint32_t>(immediate))
            : static_cast<std::uint32_t>(immediate);
        return signExtendWord(lhs + rhs);
    }

    static constexpr std::uint64_t signExtendImmediate(
        std::uint16_t immediate) noexcept {
        return (immediate & 0x8000U) != 0U
            ? (0xFFFFFFFFFFFF0000ULL | immediate)
            : static_cast<std::uint64_t>(immediate);
    }

    static constexpr SignedResult addSignedImmediate(
        std::uint64_t lhs, std::uint16_t immediate) noexcept {
        return addSigned(lhs, signExtendImmediate(immediate));
    }

    // Signed ordering is derived from the sign bits and unsigned bit patterns;
    // no implementation-defined uint64_t-to-int64_t conversion is required.
    static constexpr bool lessThanSigned(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        const bool lhsNegative = (lhs & 0x8000000000000000ULL) != 0U;
        const bool rhsNegative = (rhs & 0x8000000000000000ULL) != 0U;
        return lhsNegative != rhsNegative ? lhsNegative : lhs < rhs;
    }

    static constexpr bool lessThanUnsigned(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs < rhs;
    }

    static constexpr bool lessThanSignedImmediate(
        std::uint64_t lhs, std::uint16_t immediate) noexcept {
        return lessThanSigned(lhs, signExtendImmediate(immediate));
    }

    // SLTIU also sign-extends its 16-bit immediate before treating it as unsigned.
    static constexpr bool lessThanUnsignedImmediate(
        std::uint64_t lhs, std::uint16_t immediate) noexcept {
        return lessThanUnsigned(lhs, signExtendImmediate(immediate));
    }

    static constexpr std::uint64_t bitAnd(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs & rhs;
    }

    static constexpr std::uint64_t bitOr(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs | rhs;
    }

    static constexpr std::uint64_t bitXor(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs ^ rhs;
    }

    static constexpr std::uint64_t bitNor(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return ~(lhs | rhs);
    }

    static constexpr std::uint64_t addImmediateUnsigned(
        std::uint64_t lhs, std::uint16_t immediate) noexcept {
        return lhs + signExtendImmediate(immediate);
    }

    static constexpr std::uint64_t andImmediate(
        std::uint64_t lhs, std::uint16_t immediate) noexcept {
        return lhs & static_cast<std::uint64_t>(immediate);
    }

    static constexpr std::uint64_t orImmediate(
        std::uint64_t lhs, std::uint16_t immediate) noexcept {
        return lhs | static_cast<std::uint64_t>(immediate);
    }

    static constexpr std::uint64_t xorImmediate(
        std::uint64_t lhs, std::uint16_t immediate) noexcept {
        return lhs ^ static_cast<std::uint64_t>(immediate);
    }

    static constexpr std::uint64_t loadUpperImmediate(
        std::uint16_t immediate) noexcept {
        const std::uint32_t shifted =
            static_cast<std::uint32_t>(immediate) << 16U;
        return (shifted & 0x80000000U) != 0U
            ? (0xFFFFFFFF00000000ULL | shifted)
            : static_cast<std::uint64_t>(shifted);
    }
};

} // namespace droidsx2::core::ps2
