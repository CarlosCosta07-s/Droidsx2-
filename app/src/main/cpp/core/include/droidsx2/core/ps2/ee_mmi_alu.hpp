#pragma once

#include <cstdint>

namespace droidsx2::core::ps2 {

// Scalar lane operations used by the R5900 MMI packed-integer instruction
// family. The caller owns the 128-bit GPR storage and lane dispatch.
class EeMmiAlu final {
public:
    struct QwordPair final {
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
    };

    static constexpr std::uint32_t addWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return lhs + rhs;
    }

    static constexpr std::uint32_t subtractWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return lhs - rhs;
    }

    static constexpr std::uint32_t shiftLeftWord(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return amount < 32U ? static_cast<std::uint32_t>(value << amount) : 0U;
    }

    static constexpr std::uint32_t shiftRightLogicalWord(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return amount < 32U ? value >> amount : 0U;
    }

    static constexpr std::uint32_t shiftRightArithmeticWord(
        std::uint32_t value, std::uint32_t amount) noexcept {
        const bool negative = (value & 0x80000000U) != 0U;
        if (amount >= 32U) return negative ? 0xFFFFFFFFU : 0U;
        if (amount == 0U) return value;

        std::uint32_t result = value >> amount;
        if (negative) result |= 0xFFFFFFFFU << (32U - amount);
        return result;
    }

    static constexpr std::uint64_t signExtendShiftWord(std::uint32_t value) noexcept {
        return (value & 0x80000000U) != 0U
            ? (0xFFFFFFFF00000000ULL | value)
            : static_cast<std::uint64_t>(value);
    }

    // Packed variable shifts use Rs lane bits [4:0], then sign-extend
    // each 32-bit result into its 64-bit destination lane.
    static constexpr std::uint64_t shiftLeftVariableWord(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return signExtendShiftWord(shiftLeftWord(value, amount & 0x1FU));
    }

    static constexpr std::uint64_t shiftRightLogicalVariableWord(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return signExtendShiftWord(shiftRightLogicalWord(value, amount & 0x1FU));
    }

    static constexpr std::uint64_t shiftRightArithmeticVariableWord(
        std::uint32_t value, std::uint32_t amount) noexcept {
        return signExtendShiftWord(shiftRightArithmeticWord(value, amount & 0x1FU));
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

    static constexpr std::uint32_t minSignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return greaterThanSignedWord(lhs, rhs) ? rhs : lhs;
    }

    static constexpr std::uint32_t countLeadingSignBitsMinusOne(
        std::uint32_t value) noexcept {
        const bool negative = (value & 0x80000000U) != 0U;
        std::uint32_t normalized = negative ? ~value : value;
        if (normalized == 0U) return 31U;

        std::uint32_t leadingZeros = 0U;
        while ((normalized & 0x80000000U) == 0U) {
            ++leadingZeros;
            normalized <<= 1U;
        }
        return leadingZeros - 1U;
    }

    static constexpr std::uint64_t bitwiseAnd64(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs & rhs;
    }

    static constexpr std::uint64_t bitwiseOr64(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs | rhs;
    }

    static constexpr std::uint64_t bitwiseXor64(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return lhs ^ rhs;
    }

    static constexpr std::uint64_t bitwiseNor64(
        std::uint64_t lhs, std::uint64_t rhs) noexcept {
        return ~(lhs | rhs);
    }

    // PEXCH lane order: [0, 2, 1, 3] within each 64-bit half.
    static constexpr std::uint64_t exchangeMiddleHalfwords64(
        std::uint64_t value) noexcept {
        return (value & 0xFFFF00000000FFFFULL) |
               ((value & 0x00000000FFFF0000ULL) << 16U) |
               ((value & 0x0000FFFF00000000ULL) >> 16U);
    }

    // PEXEH lane order: [2, 1, 0, 3] within each 64-bit half.
    static constexpr std::uint64_t exchangeOuterHalfwords64(
        std::uint64_t value) noexcept {
        return (value & 0xFFFF0000FFFF0000ULL) |
               ((value & 0x0000FFFF00000000ULL) >> 32U) |
               ((value & 0x000000000000FFFFULL) << 32U);
    }

    static constexpr std::uint64_t reverseHalfwords64(
        std::uint64_t value) noexcept {
        return ((value & 0x000000000000FFFFULL) << 48U) |
               ((value & 0x00000000FFFF0000ULL) << 16U) |
               ((value & 0x0000FFFF00000000ULL) >> 16U) |
               ((value & 0xFFFF000000000000ULL) >> 48U);
    }

    static constexpr QwordPair reverseHalfwords128(
        std::uint64_t low, std::uint64_t high) noexcept {
        return {reverseHalfwords64(low), reverseHalfwords64(high)};
    }

    static constexpr QwordPair repeatFirstHalfword128(
        std::uint64_t low, std::uint64_t high) noexcept {
        const std::uint64_t lowLane = low & 0xFFFFULL;
        const std::uint64_t highLane = high & 0xFFFFULL;
        const auto repeat = [](std::uint64_t lane) constexpr noexcept {
            return lane | (lane << 16U) | (lane << 32U) | (lane << 48U);
        };
        return {repeat(lowLane), repeat(highLane)};
    }

    // PEXCW lane order [0,2,1,3], applied to the full 128-bit GPR.
    static constexpr QwordPair exchangeMiddleWords128(
        std::uint64_t low, std::uint64_t high) noexcept {
        constexpr std::uint64_t kWordMask = 0xFFFFFFFFULL;
        return {
            (low & kWordMask) | ((high & kWordMask) << 32U),
            ((low >> 32U) & kWordMask) | (high & 0xFFFFFFFF00000000ULL)
        };
    }

    // PEXEW lane order [2,1,0,3], applied to the full 128-bit GPR.
    static constexpr QwordPair exchangeOuterWords128(
        std::uint64_t low, std::uint64_t high) noexcept {
        constexpr std::uint64_t kWordMask = 0xFFFFFFFFULL;
        return {
            (high & kWordMask) | (low & 0xFFFFFFFF00000000ULL),
            (low & kWordMask) | (high & 0xFFFFFFFF00000000ULL)
        };
    }

    // PROT3W lane order [1,2,0,3], applied to the full 128-bit GPR.
    static constexpr QwordPair rotateThreeWords128(
        std::uint64_t low, std::uint64_t high) noexcept {
        constexpr std::uint64_t kWordMask = 0xFFFFFFFFULL;
        return {
            ((low >> 32U) & kWordMask) | ((high & kWordMask) << 32U),
            (low & kWordMask) | (high & 0xFFFFFFFF00000000ULL)
        };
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

    static constexpr std::uint16_t shiftLeftHalfword(
        std::uint16_t value, std::uint32_t amount) noexcept {
        return amount < 16U
            ? static_cast<std::uint16_t>(static_cast<std::uint32_t>(value) << amount)
            : 0U;
    }

    static constexpr std::uint16_t shiftRightLogicalHalfword(
        std::uint16_t value, std::uint32_t amount) noexcept {
        return amount < 16U ? static_cast<std::uint16_t>(value >> amount) : 0U;
    }

    static constexpr std::uint16_t shiftRightArithmeticHalfword(
        std::uint16_t value, std::uint32_t amount) noexcept {
        const bool negative = (value & 0x8000U) != 0U;
        if (amount >= 16U) return negative ? 0xFFFFU : 0U;
        if (amount == 0U) return value;

        std::uint16_t result = static_cast<std::uint16_t>(value >> amount);
        if (negative) {
            const std::uint32_t fill = 0xFFFFU << (16U - amount);
            result = static_cast<std::uint16_t>(result | fill);
        }
        return result;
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

    static constexpr std::uint16_t minSignedHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        return greaterThanSignedHalfword(lhs, rhs) ? rhs : lhs;
    }

    static constexpr std::uint16_t equalHalfwordMask(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        return lhs == rhs ? 0xFFFFU : 0U;
    }

    static constexpr std::uint32_t equalWordMask(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return lhs == rhs ? 0xFFFFFFFFU : 0U;
    }

    static constexpr std::uint16_t addSaturatingSignedHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        const int result = signedHalfwordValue(lhs) + signedHalfwordValue(rhs);
        return encodeSignedHalfword(clampSignedHalfword(result));
    }

    static constexpr std::uint16_t subtractSaturatingSignedHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        const int result = signedHalfwordValue(lhs) - signedHalfwordValue(rhs);
        return encodeSignedHalfword(clampSignedHalfword(result));
    }

    static constexpr std::uint16_t addSaturatingUnsignedHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        const std::uint32_t result = static_cast<std::uint32_t>(lhs) + rhs;
        return static_cast<std::uint16_t>(
            result > 0xFFFFU ? 0xFFFFU : result);
    }

    static constexpr std::uint16_t subtractSaturatingUnsignedHalfword(
        std::uint16_t lhs, std::uint16_t rhs) noexcept {
        return lhs > rhs ? static_cast<std::uint16_t>(lhs - rhs) : 0U;
    }

    static constexpr std::uint32_t addSaturatingUnsignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        const std::uint64_t result =
            static_cast<std::uint64_t>(lhs) + rhs;
        return result > 0xFFFFFFFFULL
            ? 0xFFFFFFFFU
            : static_cast<std::uint32_t>(result);
    }

    static constexpr std::uint32_t subtractSaturatingUnsignedWord(
        std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return lhs > rhs ? lhs - rhs : 0U;
    }

    static constexpr std::uint16_t absoluteSaturatingHalfword(
        std::uint16_t value) noexcept {
        if (value == 0x8000U) return 0x7FFFU;
        return (value & 0x8000U) != 0U
            ? static_cast<std::uint16_t>(0U - value)
            : value;
    }

    static constexpr std::uint32_t absoluteSaturatingWord(
        std::uint32_t value) noexcept {
        if (value == 0x80000000U) return 0x7FFFFFFFU;
        return (value & 0x80000000U) != 0U ? 0U - value : value;
    }

    static constexpr std::uint8_t addByte(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        return static_cast<std::uint8_t>(
            static_cast<std::uint16_t>(lhs) + rhs);
    }

    static constexpr std::uint8_t subtractByte(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        return static_cast<std::uint8_t>(
            static_cast<std::uint16_t>(lhs) - rhs);
    }

    static constexpr bool greaterThanSignedByte(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        const bool lhsNegative = (lhs & 0x80U) != 0U;
        const bool rhsNegative = (rhs & 0x80U) != 0U;
        return lhsNegative != rhsNegative ? !lhsNegative : lhs > rhs;
    }

    static constexpr std::uint8_t equalByteMask(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        return lhs == rhs ? 0xFFU : 0U;
    }

    static constexpr std::uint8_t addSaturatingSignedByte(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        const int result = signedByteValue(lhs) + signedByteValue(rhs);
        return encodeSignedByte(clampSignedByte(result));
    }

    static constexpr std::uint8_t subtractSaturatingSignedByte(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        const int result = signedByteValue(lhs) - signedByteValue(rhs);
        return encodeSignedByte(clampSignedByte(result));
    }

    static constexpr std::uint8_t addSaturatingUnsignedByte(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        const unsigned int result = static_cast<unsigned int>(lhs) + rhs;
        return static_cast<std::uint8_t>(result > 0xFFU ? 0xFFU : result);
    }

    static constexpr std::uint8_t subtractSaturatingUnsignedByte(
        std::uint8_t lhs, std::uint8_t rhs) noexcept {
        return lhs > rhs ? static_cast<std::uint8_t>(lhs - rhs) : 0U;
    }

private:
    static constexpr int signedHalfwordValue(std::uint16_t value) noexcept {
        return (value & 0x8000U) != 0U
            ? static_cast<int>(value) - 0x10000
            : static_cast<int>(value);
    }

    static constexpr int clampSignedHalfword(int value) noexcept {
        return value < -32768 ? -32768 : (value > 32767 ? 32767 : value);
    }

    static constexpr std::uint16_t encodeSignedHalfword(int value) noexcept {
        return static_cast<std::uint16_t>(value);
    }

    static constexpr int signedByteValue(std::uint8_t value) noexcept {
        return (value & 0x80U) != 0U
            ? static_cast<int>(value) - 0x100
            : static_cast<int>(value);
    }

    static constexpr int clampSignedByte(int value) noexcept {
        return value < -128 ? -128 : (value > 127 ? 127 : value);
    }

    static constexpr std::uint8_t encodeSignedByte(int value) noexcept {
        return static_cast<std::uint8_t>(value);
    }
};

} // namespace droidsx2::core::ps2
