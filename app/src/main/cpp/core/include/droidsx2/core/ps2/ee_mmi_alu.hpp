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

    // Result layout for one 32-bit packed lane's HI/LO side effects.
    // The low/high qwords model LO.SD[dd] and HI.SD[dd]; gpr is the
    // optional 64-bit value written to the corresponding destination lane.
    struct HiLoWordResult final {
        std::uint64_t lo = 0U;
        std::uint64_t hi = 0U;
        std::uint64_t gpr = 0U;
    };

    static constexpr std::uint64_t signExtendWordToQword(
        std::uint32_t value) noexcept {
        return (value & 0x80000000U) != 0U
            ? (0xFFFFFFFF00000000ULL | static_cast<std::uint64_t>(value))
            : static_cast<std::uint64_t>(value);
    }

    static constexpr std::int64_t signedWordValue(
        std::uint32_t value) noexcept {
        return (value & 0x80000000U) != 0U
            ? static_cast<std::int64_t>(value) - 0x100000000LL
            : static_cast<std::int64_t>(value);
    }

    static constexpr HiLoWordResult packWordResult(
        std::uint64_t value) noexcept {
        const std::uint32_t lowWord = static_cast<std::uint32_t>(value);
        const std::uint32_t highWord = static_cast<std::uint32_t>(value >> 32U);
        return {
            signExtendWordToQword(lowWord),
            signExtendWordToQword(highWord),
            static_cast<std::uint64_t>(lowWord) |
                (static_cast<std::uint64_t>(highWord) << 32U)
        };
    }

    static constexpr HiLoWordResult multiplyAccumulateSignedWord(
        std::uint32_t rs, std::uint32_t rt,
        std::uint32_t accumulatorLow,
        std::uint32_t accumulatorHigh) noexcept {
        const std::int64_t product =
            signedWordValue(rs) * signedWordValue(rt);
        const std::uint64_t accumulator =
            static_cast<std::uint64_t>(accumulatorLow) |
            (static_cast<std::uint64_t>(accumulatorHigh) << 32U);
        return packWordResult(
            accumulator + static_cast<std::uint64_t>(product));
    }

    static constexpr HiLoWordResult multiplySubtractSignedWord(
        std::uint32_t rs, std::uint32_t rt,
        std::uint32_t accumulatorLow,
        std::uint32_t accumulatorHigh) noexcept {
        const std::int64_t product =
            signedWordValue(rs) * signedWordValue(rt);
        const std::uint64_t accumulator =
            static_cast<std::uint64_t>(accumulatorLow) |
            (static_cast<std::uint64_t>(accumulatorHigh) << 32U);
        return packWordResult(
            accumulator - static_cast<std::uint64_t>(product));
    }

    static constexpr HiLoWordResult multiplySignedWord(
        std::uint32_t rs, std::uint32_t rt) noexcept {
        const std::int64_t product =
            signedWordValue(rs) * signedWordValue(rt);
        return packWordResult(static_cast<std::uint64_t>(product));
    }

    static constexpr HiLoWordResult divideSignedWord(
        std::uint32_t rs, std::uint32_t rt) noexcept {
        const std::int64_t dividend = signedWordValue(rs);
        const std::int64_t divisor = signedWordValue(rt);
        std::int64_t quotient = 0;
        std::int64_t remainder = 0;

        if (divisor == 0) {
            quotient = dividend < 0 ? 1 : -1;
            remainder = dividend;
        } else if (dividend == -0x80000000LL && divisor == -1) {
            // R5900 behavior is the wrapped 32-bit quotient, not C++ overflow.
            quotient = -0x80000000LL;
        } else {
            quotient = dividend / divisor;
            remainder = dividend % divisor;
        }

        const auto quotientWord = static_cast<std::uint32_t>(quotient);
        const auto remainderWord = static_cast<std::uint32_t>(remainder);
        return {
            signExtendWordToQword(quotientWord),
            signExtendWordToQword(remainderWord),
            0U
        };
    }

    static constexpr HiLoWordResult multiplyAccumulateUnsignedWord(
        std::uint32_t rs, std::uint32_t rt,
        std::uint32_t accumulatorLow,
        std::uint32_t accumulatorHigh) noexcept {
        const std::uint64_t accumulator =
            static_cast<std::uint64_t>(accumulatorLow) |
            (static_cast<std::uint64_t>(accumulatorHigh) << 32U);
        const std::uint64_t product =
            static_cast<std::uint64_t>(rs) * static_cast<std::uint64_t>(rt);
        return packWordResult(accumulator + product);
    }

    static constexpr HiLoWordResult multiplyUnsignedWord(
        std::uint32_t rs, std::uint32_t rt) noexcept {
        const std::uint64_t product =
            static_cast<std::uint64_t>(rs) * static_cast<std::uint64_t>(rt);
        return packWordResult(product);
    }

    static constexpr HiLoWordResult divideUnsignedWord(
        std::uint32_t rs, std::uint32_t rt) noexcept {
        if (rt == 0U) {
            return {
                0xFFFFFFFFFFFFFFFFULL,
                signExtendWordToQword(rs),
                0U
            };
        }

        const std::uint32_t quotient = rs / rt;
        const std::uint32_t remainder = rs % rt;
        return {
            signExtendWordToQword(quotient),
            signExtendWordToQword(remainder),
            0U
        };
    }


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

    // PEXT* interleave source lanes into alternating Rt/Rs destination lanes.

    struct HiLoWords final {
        std::uint32_t lo[4]{};
        std::uint32_t hi[4]{};
    };

    struct PmfhlResult final {
        QwordPair value{};
        bool writes = false;
    };

    struct PmthlWriteback final {
        std::uint32_t lo0 = 0U;
        std::uint32_t hi0 = 0U;
        std::uint32_t lo2 = 0U;
        std::uint32_t hi2 = 0U;
    };

    // PMFHL formats the shared HI/LO banks according to SA.
    // Unsupported SA encodings leave the destination GPR untouched.
    static constexpr PmfhlResult formatHiLo(
        std::uint32_t mode, const HiLoWords& source) noexcept {
        switch (mode) {
            case 0U: // LW: interleave low words from LO and HI.
                return {packWords128(
                    source.lo[0], source.hi[0],
                    source.lo[2], source.hi[2]), true};
            case 1U: // UW: interleave upper words from LO and HI.
                return {packWords128(
                    source.lo[1], source.hi[1],
                    source.lo[3], source.hi[3]), true};
            case 2U: // SLW: signed 64-bit HI:LO values, saturated to signed words.
                return {{
                    clampSignedHiLoToWord(source.hi[0], source.lo[0]),
                    clampSignedHiLoToWord(source.hi[2], source.lo[2])
                }, true};
            case 3U: // LH: select the low halfword from alternating words.
                return {packHalfwords128(
                    static_cast<std::uint16_t>(source.lo[0]),
                    static_cast<std::uint16_t>(source.lo[1]),
                    static_cast<std::uint16_t>(source.hi[0]),
                    static_cast<std::uint16_t>(source.hi[1]),
                    static_cast<std::uint16_t>(source.lo[2]),
                    static_cast<std::uint16_t>(source.lo[3]),
                    static_cast<std::uint16_t>(source.hi[2]),
                    static_cast<std::uint16_t>(source.hi[3])), true};
            case 4U: // SH: clamp signed words to signed halfwords.
                return {packHalfwords128(
                    clampSignedWordToHalfword(source.lo[0]),
                    clampSignedWordToHalfword(source.lo[1]),
                    clampSignedWordToHalfword(source.hi[0]),
                    clampSignedWordToHalfword(source.hi[1]),
                    clampSignedWordToHalfword(source.lo[2]),
                    clampSignedWordToHalfword(source.lo[3]),
                    clampSignedWordToHalfword(source.hi[2]),
                    clampSignedWordToHalfword(source.hi[3])), true};
            default:
                return {};
        }
    }

    // PMTHL copies the four GPR words into the architecturally selected
    // low/high word positions of the shared HI and LO register banks.
    static constexpr PmthlWriteback distributePmthlWords(
        std::uint64_t sourceLow, std::uint64_t sourceHigh) noexcept {
        return {
            static_cast<std::uint32_t>(sourceLow),
            static_cast<std::uint32_t>(sourceLow >> 32U),
            static_cast<std::uint32_t>(sourceHigh),
            static_cast<std::uint32_t>(sourceHigh >> 32U)
        };
    }

    static constexpr QwordPair interleaveLowWords128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return interleaveLanes128(rsLow, rsHigh, rtLow, rtHigh, 32U, 0U);
    }

    static constexpr QwordPair interleaveHighWords128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return interleaveLanes128(rsLow, rsHigh, rtLow, rtHigh, 32U, 2U);
    }

    static constexpr QwordPair packEvenWords128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return packEvenLanes128(rsLow, rsHigh, rtLow, rtHigh, 32U);
    }

    static constexpr QwordPair interleaveLowHalfwords128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return interleaveLanes128(rsLow, rsHigh, rtLow, rtHigh, 16U, 0U);
    }

    static constexpr QwordPair interleaveHighHalfwords128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return interleaveLanes128(rsLow, rsHigh, rtLow, rtHigh, 16U, 4U);
    }

    static constexpr QwordPair packEvenHalfwords128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return packEvenLanes128(rsLow, rsHigh, rtLow, rtHigh, 16U);
    }

    static constexpr QwordPair interleaveLowBytes128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return interleaveLanes128(rsLow, rsHigh, rtLow, rtHigh, 8U, 0U);
    }

    static constexpr QwordPair interleaveHighBytes128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return interleaveLanes128(rsLow, rsHigh, rtLow, rtHigh, 8U, 8U);
    }

    static constexpr QwordPair packEvenBytes128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) noexcept {
        return packEvenLanes128(rsLow, rsHigh, rtLow, rtHigh, 8U);
    }


    // PS2 PEXT5/PPAC5 convert packed RGBA5551 colors and their
    // 32-bit expanded representation. Unused source bits are ignored.
    static constexpr std::uint32_t expandRgba5551ToRgba8888(
        std::uint32_t value) noexcept {
        return ((value & 0x0000001FU) << 3U) |
               ((value & 0x000003E0U) << 6U) |
               ((value & 0x00007C00U) << 9U) |
               ((value & 0x00008000U) << 16U);
    }

    static constexpr std::uint32_t packRgba8888ToRgba5551(
        std::uint32_t value) noexcept {
        return ((value >> 3U) & 0x0000001FU) |
               ((value >> 6U) & 0x000003E0U) |
               ((value >> 9U) & 0x00007C00U) |
               ((value >> 16U) & 0x00008000U);
    }


    // PINTH/PINTEH interleave four selected halfwords from each source.
    // The output order is Rt lane, Rs lane for each selected index.
    static constexpr QwordPair interleaveHalfwords128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh,
        std::uint32_t rsLaneStart, std::uint32_t rtLaneStart,
        std::uint32_t laneStride) noexcept {
        if (rsLaneStart > 7U || rtLaneStart > 7U || laneStride == 0U ||
            laneStride > 7U || rsLaneStart + 3U * laneStride >= 8U ||
            rtLaneStart + 3U * laneStride >= 8U) {
            return {};
        }

        std::uint64_t output[2] = {0U, 0U};
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            const std::uint32_t selectedRtLane = rtLaneStart + lane * laneStride;
            const std::uint32_t selectedRsLane = rsLaneStart + lane * laneStride;
            writeLane128(output, 16U, lane * 2U,
                readLane128(rtLow, rtHigh, 16U, selectedRtLane));
            writeLane128(output, 16U, lane * 2U + 1U,
                readLane128(rsLow, rsHigh, 16U, selectedRsLane));
        }
        return {output[0], output[1]};
    }


    // PCPYLD copies the low qword of each input: Rt -> output low, Rs -> high.
    static constexpr QwordPair copyLowQwords128(
        std::uint64_t rsLow, std::uint64_t rtLow) noexcept {
        return {rtLow, rsLow};
    }

    // PCPYUD copies the upper qwords: Rs -> output low, Rt -> high.
    static constexpr QwordPair copyHighQwords128(
        std::uint64_t rsHigh, std::uint64_t rtHigh) noexcept {
        return {rsHigh, rtHigh};
    }



    // HI/LO transfer instructions move complete 128-bit banks without
    // lane conversion. The caller retains ownership of the source/destination.
    static constexpr QwordPair transferHiToGpr128(
        std::uint64_t hiLow, std::uint64_t hiHigh) noexcept {
        return {hiLow, hiHigh};
    }

    static constexpr QwordPair transferLoToGpr128(
        std::uint64_t loLow, std::uint64_t loHigh) noexcept {
        return {loLow, loHigh};
    }

    static constexpr QwordPair transferGprToHi128(
        std::uint64_t gprLow, std::uint64_t gprHigh) noexcept {
        return {gprLow, gprHigh};
    }

    static constexpr QwordPair transferGprToLo128(
        std::uint64_t gprLow, std::uint64_t gprHigh) noexcept {
        return {gprLow, gprHigh};
    }



    // QFSRV funnels bits from Rt into Rs, shifting the 128-bit window
    // right by SA bytes. MTSAB/MTSAH constrain SA to 0..15.
    static constexpr QwordPair funnelShiftRight128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh,
        std::uint32_t shiftBits) noexcept {
        if (shiftBits == 0U) return {rtLow, rtHigh};
        if (shiftBits >= 128U) return {};

        if (shiftBits < 64U) {
            return {
                (rtLow >> shiftBits) | (rtHigh << (64U - shiftBits)),
                (rtHigh >> shiftBits) | (rsLow << (64U - shiftBits))
            };
        }

        const std::uint32_t upperShift = shiftBits - 64U;
        if (upperShift == 0U) return {rtHigh, rsLow};
        return {
            (rtHigh >> upperShift) | (rsLow << (64U - upperShift)),
            (rsLow >> upperShift) | (rsHigh << (64U - upperShift))
        };
    }


    // Eight signed halfword operations used by the packed multiply family.
    // The four-word LO/HI banks are kept explicit so the runtime can preserve
    // its authoritative register storage and exact lane write ordering.
    struct PackedHalfwordHiLoResult final {
        std::uint32_t lo[4] = {0U, 0U, 0U, 0U};
        std::uint32_t hi[4] = {0U, 0U, 0U, 0U};
        std::uint32_t gpr[4] = {0U, 0U, 0U, 0U};
    };

    static constexpr PackedHalfwordHiLoResult multiplyPackedHalfwords(
        const std::uint16_t rs[8], const std::uint16_t rt[8]) noexcept {
        PackedHalfwordHiLoResult result{};
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            const std::uint32_t product = static_cast<std::uint32_t>(
                signedHalfwordValue(rs[lane]) * signedHalfwordValue(rt[lane]));
            const std::uint32_t destinationWord =
                (lane / 4U) * 2U + (lane & 1U);
            const bool writesHi =
                (lane >= 2U && lane < 4U) || lane >= 6U;
            if (writesHi) result.hi[destinationWord] = product;
            else result.lo[destinationWord] = product;
        }
        result.gpr[0] = result.lo[0];
        result.gpr[1] = result.hi[0];
        result.gpr[2] = result.lo[2];
        result.gpr[3] = result.hi[2];
        return result;
    }

    static constexpr PackedHalfwordHiLoResult addPackedHalfwordProducts(
        const std::uint32_t accumulatorLo[4],
        const std::uint32_t accumulatorHi[4],
        const std::uint16_t rs[8], const std::uint16_t rt[8]) noexcept {
        PackedHalfwordHiLoResult result{};
        for (std::uint32_t i = 0U; i < 4U; ++i) {
            result.lo[i] = accumulatorLo[i];
            result.hi[i] = accumulatorHi[i];
        }
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            const std::uint32_t product = static_cast<std::uint32_t>(
                signedHalfwordValue(rs[lane]) * signedHalfwordValue(rt[lane]));
            const std::uint32_t destinationWord =
                (lane / 4U) * 2U + (lane & 1U);
            const bool writesHi =
                (lane >= 2U && lane < 4U) || lane >= 6U;
            if (writesHi) result.hi[destinationWord] += product;
            else result.lo[destinationWord] += product;
        }
        result.gpr[0] = result.lo[0];
        result.gpr[1] = result.hi[0];
        result.gpr[2] = result.lo[2];
        result.gpr[3] = result.hi[2];
        return result;
    }

    static constexpr PackedHalfwordHiLoResult subtractPackedHalfwordProducts(
        const std::uint32_t accumulatorLo[4],
        const std::uint32_t accumulatorHi[4],
        const std::uint16_t rs[8], const std::uint16_t rt[8]) noexcept {
        PackedHalfwordHiLoResult result{};
        for (std::uint32_t i = 0U; i < 4U; ++i) {
            result.lo[i] = accumulatorLo[i];
            result.hi[i] = accumulatorHi[i];
        }
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            const std::uint32_t product = static_cast<std::uint32_t>(
                signedHalfwordValue(rs[lane]) * signedHalfwordValue(rt[lane]));
            const std::uint32_t destinationWord =
                (lane / 4U) * 2U + (lane & 1U);
            const bool writesHi =
                (lane >= 2U && lane < 4U) || lane >= 6U;
            if (writesHi) result.hi[destinationWord] -= product;
            else result.lo[destinationWord] -= product;
        }
        result.gpr[0] = result.lo[0];
        result.gpr[1] = result.hi[0];
        result.gpr[2] = result.lo[2];
        result.gpr[3] = result.hi[2];
        return result;
    }

    // PHMADH adds adjacent signed products; PHMSBH subtracts the even
    // product from the odd product and preserves the observed complemented
    // odd-product word in the adjacent HI/LO slot.
    static constexpr PackedHalfwordHiLoResult pairedHalfwordMultiply(
        const std::uint16_t rs[8], const std::uint16_t rt[8],
        bool subtractAndComplement) noexcept {
        PackedHalfwordHiLoResult result{};
        for (std::uint32_t pair = 0U; pair < 4U; ++pair) {
            const std::uint32_t evenProduct = static_cast<std::uint32_t>(
                signedHalfwordValue(rs[pair * 2U]) *
                signedHalfwordValue(rt[pair * 2U]));
            const std::uint32_t oddProduct = static_cast<std::uint32_t>(
                signedHalfwordValue(rs[pair * 2U + 1U]) *
                signedHalfwordValue(rt[pair * 2U + 1U]));
            const std::uint32_t combined = subtractAndComplement
                ? oddProduct - evenProduct
                : oddProduct + evenProduct;
            const std::uint32_t adjacent = subtractAndComplement
                ? ~oddProduct : oddProduct;
            if (pair == 0U) {
                result.lo[0] = combined; result.lo[1] = adjacent;
            } else if (pair == 1U) {
                result.hi[0] = combined; result.hi[1] = adjacent;
            } else if (pair == 2U) {
                result.lo[2] = combined; result.lo[3] = adjacent;
            } else {
                result.hi[2] = combined; result.hi[3] = adjacent;
            }
        }
        result.gpr[0] = result.lo[0];
        result.gpr[1] = result.hi[0];
        result.gpr[2] = result.lo[2];
        result.gpr[3] = result.hi[2];
        return result;
    }

    struct PackedWordDivisionResult final {
        std::uint32_t quotient[4] = {0U, 0U, 0U, 0U};
        std::uint32_t remainder[4] = {0U, 0U, 0U, 0U};
    };

    static constexpr PackedWordDivisionResult dividePackedWordsByHalfword(
        const std::uint32_t dividends[4], std::uint16_t divisorBits) noexcept {
        PackedWordDivisionResult result{};
        const std::int64_t divisor = signedHalfwordValue(divisorBits);
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            const std::int64_t dividend = (dividends[lane] & 0x80000000U) != 0U
                ? static_cast<std::int64_t>(dividends[lane]) - 0x100000000LL
                : static_cast<std::int64_t>(dividends[lane]);
            std::int64_t quotient = 0;
            std::int64_t remainder = 0;
            if (divisor == 0) {
                quotient = dividend < 0 ? 1 : -1;
                remainder = dividend;
            } else if (dividend == -0x80000000LL && divisor == -1) {
                quotient = -0x80000000LL;
            } else {
                quotient = dividend / divisor;
                remainder = dividend % divisor;
            }
            result.quotient[lane] = static_cast<std::uint32_t>(quotient);
            result.remainder[lane] = static_cast<std::uint32_t>(remainder);
        }
        return result;
    }

private:


    static constexpr QwordPair packWords128(
        std::uint32_t word0, std::uint32_t word1,
        std::uint32_t word2, std::uint32_t word3) noexcept {
        return {
            static_cast<std::uint64_t>(word0) |
                (static_cast<std::uint64_t>(word1) << 32U),
            static_cast<std::uint64_t>(word2) |
                (static_cast<std::uint64_t>(word3) << 32U)
        };
    }

    static constexpr QwordPair packHalfwords128(
        std::uint16_t lane0, std::uint16_t lane1,
        std::uint16_t lane2, std::uint16_t lane3,
        std::uint16_t lane4, std::uint16_t lane5,
        std::uint16_t lane6, std::uint16_t lane7) noexcept {
        return {
            static_cast<std::uint64_t>(lane0) |
                (static_cast<std::uint64_t>(lane1) << 16U) |
                (static_cast<std::uint64_t>(lane2) << 32U) |
                (static_cast<std::uint64_t>(lane3) << 48U),
            static_cast<std::uint64_t>(lane4) |
                (static_cast<std::uint64_t>(lane5) << 16U) |
                (static_cast<std::uint64_t>(lane6) << 32U) |
                (static_cast<std::uint64_t>(lane7) << 48U)
        };
    }

    static constexpr std::uint64_t clampSignedHiLoToWord(
        std::uint32_t high, std::uint32_t low) noexcept {
        if (high == 0U && low <= 0x7FFFFFFFU)
            return static_cast<std::uint64_t>(low);
        if (high == 0xFFFFFFFFU && low >= 0x80000000U)
            return 0xFFFFFFFF00000000ULL | low;

        return (high & 0x80000000U) != 0U
            ? 0xFFFFFFFF80000000ULL
            : 0x000000007FFFFFFFULL;
    }

    static constexpr std::uint16_t clampSignedWordToHalfword(
        std::uint32_t value) noexcept {
        const std::int64_t signedValue = (value & 0x80000000U) != 0U
            ? static_cast<std::int64_t>(value) - 0x100000000LL
            : static_cast<std::int64_t>(value);
        if (signedValue > 32767LL) return 0x7FFFU;
        if (signedValue < -32768LL) return 0x8000U;
        return static_cast<std::uint16_t>(signedValue);
    }

    static constexpr std::uint64_t readLane128(
        std::uint64_t low, std::uint64_t high,
        std::uint32_t laneBits, std::uint32_t laneIndex) noexcept {
        const std::uint32_t lanesPerQword = 64U / laneBits;
        const std::uint32_t shift = (laneIndex % lanesPerQword) * laneBits;
        const std::uint64_t source = laneIndex < lanesPerQword ? low : high;
        const std::uint64_t mask = (1ULL << laneBits) - 1ULL;
        return (source >> shift) & mask;
    }

    static constexpr void writeLane128(
        std::uint64_t output[2], std::uint32_t laneBits,
        std::uint32_t laneIndex, std::uint64_t value) noexcept {
        const std::uint32_t lanesPerQword = 64U / laneBits;
        const std::uint32_t qwordIndex = laneIndex / lanesPerQword;
        const std::uint32_t shift = (laneIndex % lanesPerQword) * laneBits;
        const std::uint64_t mask = (1ULL << laneBits) - 1ULL;
        output[qwordIndex] |= (value & mask) << shift;
    }

    static constexpr QwordPair interleaveLanes128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh,
        std::uint32_t laneBits, std::uint32_t sourceLaneStart) noexcept {
        std::uint64_t output[2] = {0U, 0U};
        const std::uint32_t selectedLanes = 64U / laneBits;
        for (std::uint32_t lane = 0U; lane < selectedLanes; ++lane) {
            writeLane128(output, laneBits, lane * 2U,
                readLane128(rtLow, rtHigh, laneBits, sourceLaneStart + lane));
            writeLane128(output, laneBits, lane * 2U + 1U,
                readLane128(rsLow, rsHigh, laneBits, sourceLaneStart + lane));
        }
        return {output[0], output[1]};
    }

    static constexpr QwordPair packEvenLanes128(
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh,
        std::uint32_t laneBits) noexcept {
        std::uint64_t output[2] = {0U, 0U};
        const std::uint32_t selectedLanes = 64U / laneBits;
        for (std::uint32_t lane = 0U; lane < selectedLanes; ++lane) {
            writeLane128(output, laneBits, lane,
                readLane128(rtLow, rtHigh, laneBits, lane * 2U));
            writeLane128(output, laneBits, selectedLanes + lane,
                readLane128(rsLow, rsHigh, laneBits, lane * 2U));
        }
        return {output[0], output[1]};
    }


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
