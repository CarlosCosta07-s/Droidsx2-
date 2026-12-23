#include "droidsx2/core/ps2/ee_interpreter.hpp"
#include "droidsx2/core/ps2/ee_integer_alu.hpp"

#include <cstdint>
#include <cstddef>
#include <cmath>
#include <limits>

#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kOpcodeMask = 0x3FU;
constexpr std::uint32_t kRegisterMask = 0x1FU;

constexpr std::uint32_t kFpuFcr0 = 0x00002E00U;
constexpr std::uint32_t kFpuFcr31FixedBits = 0x01000001U;
constexpr std::uint32_t kFpuFcr31Condition = 1U << 23U;
constexpr std::uint32_t kFpuFcr31CauseMask = 0x0003C000U;
constexpr std::uint32_t kFpuFcr31StickyMask = 0x00000078U;
constexpr std::uint32_t kFpuCauseInvalid = 1U << 17U;
constexpr std::uint32_t kFpuCauseDivideByZero = 1U << 16U;
constexpr std::uint32_t kFpuCauseOverflow = 1U << 15U;
constexpr std::uint32_t kFpuCauseUnderflow = 1U << 14U;
constexpr std::uint32_t kFpuStickyInvalid = 1U << 6U;
constexpr std::uint32_t kFpuStickyDivideByZero = 1U << 5U;
constexpr std::uint32_t kFpuStickyOverflow = 1U << 4U;
constexpr std::uint32_t kFpuStickyUnderflow = 1U << 3U;
constexpr std::uint32_t kFpuFcr31WritableMask =
    kFpuFcr31Condition | kFpuFcr31StickyMask;
constexpr std::uint32_t kStatusCoprocessor1Usable = 1U << 29U;
constexpr long double kFpuSignificandScale = 8388608.0L;
constexpr EeGpr128 kVu0Vf00{0U, 0x3F80000000000000ULL};
constexpr std::uint32_t kFpuFractionMask = 0x007FFFFFU;
constexpr std::uint32_t kFpuSignMask = 0x80000000U;
constexpr std::uint32_t kFpuMaximumFinite = 0x7FFFFFFFU;

long double decodeEeSingle(std::uint32_t bits) noexcept {
    const bool negative = (bits & kFpuSignMask) != 0U;
    const std::uint32_t exponent = (bits >> 23U) & 0xFFU;
    if (exponent == 0U) {
        return negative ? -0.0L : 0.0L;
    }

    // The EE does not use IEEE-754 special exponent encodings: exponent 255
    // is a normal finite value, while exponent 0 is flushed to signed zero.
    const long double significand =
        1.0L + static_cast<long double>(bits & kFpuFractionMask) /
                   kFpuSignificandScale;
    const long double magnitude =
        std::ldexp(significand, static_cast<int>(exponent) - 127);
    return negative ? -magnitude : magnitude;
}

std::uint32_t encodeEeSingle(long double value,
                             std::uint32_t& causes) noexcept {
    const bool negative = std::signbit(value);
    const std::uint32_t sign = negative ? kFpuSignMask : 0U;
    const long double magnitude = std::fabs(value);
    if (magnitude == 0.0L) {
        return sign;
    }

    int binaryExponent = 0;
    const long double fraction = std::frexp(magnitude, &binaryExponent);
    const int storedExponent = binaryExponent + 126;
    if (storedExponent <= 0) {
        causes |= kFpuCauseUnderflow;
        return sign;
    }
    if (storedExponent > 255) {
        causes |= kFpuCauseOverflow;
        return sign | kFpuMaximumFinite;
    }

    // The R5900's supported rounding mode truncates the significand.
    const long double normalized = fraction * 2.0L;
    const long double fractionalPart =
        (normalized - 1.0L) * kFpuSignificandScale;
    const std::uint32_t mantissa = static_cast<std::uint32_t>(
        fractionalPart < 0.0L ? 0.0L :
        (fractionalPart > static_cast<long double>(kFpuFractionMask)
            ? static_cast<long double>(kFpuFractionMask)
            : fractionalPart));
    return sign | (static_cast<std::uint32_t>(storedExponent) << 23U) |
           mantissa;
}

void recordEeFpuCauses(std::uint32_t& fcr31,
                       std::uint32_t causes) noexcept {
    fcr31 &= ~kFpuFcr31CauseMask;
    fcr31 |= causes & kFpuFcr31CauseMask;
    if ((causes & kFpuCauseInvalid) != 0U) {
        fcr31 |= kFpuStickyInvalid;
    }
    if ((causes & kFpuCauseDivideByZero) != 0U) {
        fcr31 |= kFpuStickyDivideByZero;
    }
    if ((causes & kFpuCauseOverflow) != 0U) {
        fcr31 |= kFpuStickyOverflow;
    }
    if ((causes & kFpuCauseUnderflow) != 0U) {
        fcr31 |= kFpuStickyUnderflow;
    }
    fcr31 |= kFpuFcr31FixedBits;
}

bool coprocessor1Enabled(const EeCop0& cop0) noexcept {
    return (cop0.readRegister(EeCop0::Status) &
            kStatusCoprocessor1Usable) != 0U;
}

bool coprocessor2Enabled(const EeCop0& cop0) noexcept {
    return (cop0.readRegister(EeCop0::Status) &
            EeCop0::kStatusCoprocessor2Usable) != 0U;
}

EeGpr128 readVu0VectorRegister(const EeCpuState& state,
                               std::uint32_t index) noexcept {
    const std::uint32_t selected = index & kRegisterMask;
    return selected == 0U ? kVu0Vf00 : state.vu0.vectorRegisters[selected];
}

std::uint16_t readVu0IntegerRegister(const EeCpuState& state,
                                     std::uint32_t index) noexcept {
    const std::uint32_t selected = index & 0x0FU;
    return selected == 0U ? 0U : state.vu0.integerRegisters[selected];
}

std::uint32_t signedMaximumForFpu(bool negative) noexcept {
    return (negative ? kFpuSignMask : 0U) | kFpuMaximumFinite;
}


constexpr std::uint64_t signExtend32(std::uint32_t value) noexcept {
    return (value & 0x80000000U) != 0U ?
        (0xFFFFFFFF00000000ULL | value) : value;
}

constexpr std::uint64_t signExtend16(std::uint16_t value) noexcept {
    return (value & 0x8000U) != 0U ?
        (0xFFFFFFFFFFFF0000ULL | value) : value;
}

constexpr std::uint64_t signExtend8(std::uint8_t value) noexcept {
    return (value & 0x80U) != 0U ?
        (0xFFFFFFFFFFFFFF00ULL | value) : value;
}

constexpr std::uint32_t arithmeticShiftRight32(std::uint32_t value,
                                                std::uint32_t amount) noexcept {
    if (amount == 0U) return value;
    std::uint32_t result = value >> amount;
    if ((value & 0x80000000U) != 0U) {
        result |= (0xFFFFFFFFU << (32U - amount));
    }
    return result;
}

constexpr std::uint64_t arithmeticShiftRight64(std::uint64_t value,
                                                std::uint32_t amount) noexcept {
    if (amount == 0U) return value;
    std::uint64_t result = value >> amount;
    if ((value & 0x8000000000000000ULL) != 0U) {
        result |= (0xFFFFFFFFFFFFFFFFULL << (64U - amount));
    }
    return result;
}

constexpr std::int64_t signedValue64(std::uint64_t value) noexcept {
    if ((value & 0x8000000000000000ULL) == 0U) {
        return static_cast<std::int64_t>(value);
    }
    return -1 - static_cast<std::int64_t>(~value);
}

constexpr std::int16_t signedValue16(std::uint16_t value) noexcept {
    if ((value & 0x8000U) == 0U) {
        return static_cast<std::int16_t>(value);
    }
    return static_cast<std::int16_t>(
        -1 - static_cast<std::int16_t>(static_cast<std::uint16_t>(~value)));
}

constexpr std::int8_t signedValue8(std::uint8_t value) noexcept {
    if ((value & 0x80U) == 0U) {
        return static_cast<std::int8_t>(value);
    }
    return static_cast<std::int8_t>(
        -1 - static_cast<std::int8_t>(static_cast<std::uint8_t>(~value)));
}

constexpr std::int32_t signedValue32(std::uint32_t value) noexcept {
    if ((value & 0x80000000U) == 0U) {
        return static_cast<std::int32_t>(value);
    }
    return -1 - static_cast<std::int32_t>(~value);
}


constexpr std::uint32_t branchTarget(std::uint32_t nextPc,
                                     std::int16_t immediate) noexcept {
    const std::int32_t offset = static_cast<std::int32_t>(immediate) * 4;
    return nextPc + static_cast<std::uint32_t>(offset);
}

constexpr std::uint32_t effectiveAddress(std::uint64_t base,
                                         std::int16_t immediate) noexcept {
    return static_cast<std::uint32_t>(base) +
           static_cast<std::uint32_t>(static_cast<std::int32_t>(immediate));
}
constexpr std::uint32_t kLwlMask[4] = {0x00FFFFFFU,0x0000FFFFU,0x000000FFU,0x00000000U};
constexpr std::uint32_t kLwrMask[4] = {0x00000000U,0xFF000000U,0xFFFF0000U,0xFFFFFF00U};
constexpr std::uint32_t kLwlShift[4] = {24U,16U,8U,0U};
constexpr std::uint32_t kLwrShift[4] = {0U,8U,16U,24U};
constexpr std::uint32_t kSwlMask[4] = {0xFFFFFF00U,0xFFFF0000U,0xFF000000U,0x00000000U};
constexpr std::uint32_t kSwrMask[4] = {0x00000000U,0x000000FFU,0x0000FFFFU,0x00FFFFFFU};
constexpr std::uint32_t kSwlShift[4] = {24U,16U,8U,0U};
constexpr std::uint32_t kSwrShift[4] = {0U,8U,16U,24U};
constexpr std::uint64_t kLdlMask[8] = {
    0x00FFFFFFFFFFFFFFULL,0x0000FFFFFFFFFFFFULL,0x000000FFFFFFFFFFULL,0x00000000FFFFFFFFULL,
    0x0000000000FFFFFFULL,0x000000000000FFFFULL,0x00000000000000FFULL,0x0000000000000000ULL
};
constexpr std::uint64_t kLdrMask[8] = {
    0x0000000000000000ULL,0xFF00000000000000ULL,0xFFFF000000000000ULL,0xFFFFFF0000000000ULL,
    0xFFFFFFFF00000000ULL,0xFFFFFFFFFF000000ULL,0xFFFFFFFFFFFF0000ULL,0xFFFFFFFFFFFFFF00ULL
};
constexpr std::uint32_t kLdlShift[8] = {56U,48U,40U,32U,24U,16U,8U,0U};
constexpr std::uint32_t kLdrShift[8] = {0U,8U,16U,24U,32U,40U,48U,56U};
constexpr std::uint64_t kSdlMask[8] = {
    0xFFFFFFFFFFFFFF00ULL,0xFFFFFFFFFFFF0000ULL,0xFFFFFFFFFF000000ULL,0xFFFFFFFF00000000ULL,
    0xFFFFFF0000000000ULL,0xFFFF000000000000ULL,0xFF00000000000000ULL,0x0000000000000000ULL
};
constexpr std::uint64_t kSdrMask[8] = {
    0x0000000000000000ULL,0x00000000000000FFULL,0x000000000000FFFFULL,0x0000000000FFFFFFULL,
    0x00000000FFFFFFFFULL,0x000000FFFFFFFFFFULL,0x0000FFFFFFFFFFFFULL,0x00FFFFFFFFFFFFFFULL
};
constexpr std::uint32_t kSdlShift[8] = {56U,48U,40U,32U,24U,16U,8U,0U};
constexpr std::uint32_t kSdrShift[8] = {0U,8U,16U,24U,32U,40U,48U,56U};

constexpr std::uint32_t countLeadingSignBits32(std::uint32_t value) noexcept {
    const bool sign = (value & 0x80000000U) != 0U;
    std::uint32_t count = 0U;
    for (int bit = 30; bit >= 0; --bit) {
        const bool current = ((value >> static_cast<std::uint32_t>(bit)) & 1U) != 0U;
        if (current != sign) {
            break;
        }
        ++count;
    }
    return count;
}

constexpr std::uint32_t wordLane(const EeGpr128& value,
                                         std::uint32_t lane) noexcept {
    const std::uint64_t packed = lane < 2U ? value.low : value.high;
    return static_cast<std::uint32_t>(packed >> ((lane & 1U) * 32U));
}

void setWordLane(EeGpr128& value,
                 std::uint32_t lane,
                 std::uint32_t word) noexcept {
    std::uint64_t& packed = lane < 2U ? value.low : value.high;
    const std::uint32_t shift = (lane & 1U) * 32U;
    const std::uint64_t mask = 0xFFFFFFFFULL << shift;
    packed = (packed & ~mask) | (static_cast<std::uint64_t>(word) << shift);
}

constexpr std::uint16_t halfLane(const EeGpr128& value,
                                 std::uint32_t lane) noexcept {
    const std::uint64_t packed = lane < 4U ? value.low : value.high;
    return static_cast<std::uint16_t>(packed >> ((lane & 3U) * 16U));
}

void setHalfLane(EeGpr128& value, std::uint32_t lane,
                 std::uint16_t half) noexcept {
    std::uint64_t& packed = lane < 4U ? value.low : value.high;
    const std::uint32_t shift = (lane & 3U) * 16U;
    const std::uint64_t mask = 0xFFFFULL << shift;
    packed = (packed & ~mask) | (static_cast<std::uint64_t>(half) << shift);
}

constexpr std::uint8_t byteLane(const EeGpr128& value,
                                std::uint32_t lane) noexcept {
    const std::uint64_t packed = lane < 8U ? value.low : value.high;
    return static_cast<std::uint8_t>(packed >> ((lane & 7U) * 8U));
}

void setByteLane(EeGpr128& value, std::uint32_t lane,
                 std::uint8_t byte) noexcept {
    std::uint64_t& packed = lane < 8U ? value.low : value.high;
    const std::uint32_t shift = (lane & 7U) * 8U;
    const std::uint64_t mask = 0xFFULL << shift;
    packed = (packed & ~mask) | (static_cast<std::uint64_t>(byte) << shift);
}

// MMI0 extract/pack operations use architectural lane order. All source
// registers are captured before Rd is written, so aliasing is safe.
bool executeMmi0ShuffleOperation(const EeGpr128& lhs,
                                 const EeGpr128& rhs,
                                 std::uint32_t subOpcode,
                                 EeGpr128& result) noexcept {
    switch (subOpcode) {
    case 18U: // PEXTLW: interleave the low two words from Rt and Rs.
        for (std::uint32_t lane = 0U; lane < 2U; ++lane) {
            setWordLane(result, lane * 2U, wordLane(rhs, lane));
            setWordLane(result, lane * 2U + 1U, wordLane(lhs, lane));
        }
        return true;
    case 19U: // PPACW: retain even words from Rt followed by even words from Rs.
        setWordLane(result, 0U, wordLane(rhs, 0U));
        setWordLane(result, 1U, wordLane(rhs, 2U));
        setWordLane(result, 2U, wordLane(lhs, 0U));
        setWordLane(result, 3U, wordLane(lhs, 2U));
        return true;
    case 22U: // PEXTLH: interleave the low four halfwords from Rt and Rs.
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            setHalfLane(result, lane * 2U, halfLane(rhs, lane));
            setHalfLane(result, lane * 2U + 1U, halfLane(lhs, lane));
        }
        return true;
    case 23U: // PPACH: retain even halfwords from Rt, then even halfwords from Rs.
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            setHalfLane(result, lane, halfLane(rhs, lane * 2U));
            setHalfLane(result, lane + 4U, halfLane(lhs, lane * 2U));
        }
        return true;
    case 26U: // PEXTLB: interleave the low eight bytes from Rt and Rs.
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            setByteLane(result, lane * 2U, byteLane(rhs, lane));
            setByteLane(result, lane * 2U + 1U, byteLane(lhs, lane));
        }
        return true;
    case 27U: // PPACB: retain even bytes from Rt followed by even bytes from Rs.
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            setByteLane(result, lane, byteLane(rhs, lane * 2U));
            setByteLane(result, lane + 8U, byteLane(lhs, lane * 2U));
        }
        return true;
    case 30U: // PEXT5: expand packed 5:5:5:1 color components.
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            const std::uint32_t value = wordLane(rhs, lane);
            setWordLane(result, lane,
                ((value & 0x0000001FU) << 3U) |
                ((value & 0x000003E0U) << 6U) |
                ((value & 0x00007C00U) << 9U) |
                ((value & 0x00008000U) << 16U));
        }
        return true;
    case 31U: // PPAC5: pack expanded 5:5:5:1 components.
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            const std::uint32_t value = wordLane(rhs, lane);
            setWordLane(result, lane,
                ((value >> 3U) & 0x0000001FU) |
                ((value >> 6U) & 0x000003E0U) |
                ((value >> 9U) & 0x00007C00U) |
                ((value >> 16U) & 0x00008000U));
        }
        return true;
    default:
        return false;
    }
}

#if defined(__aarch64__)
// ARMSX2's ARM64 MMI backend is the performance reference for processing
// R5900 packed lanes as native NEON vectors. This adapter uses the Droidsx2
// EeGpr128 state; the scalar implementation below remains the behavior oracle.
uint32x4_t packWordLanes(const EeGpr128& value) noexcept {
    const uint64x2_t packed = vcombine_u64(
        vcreate_u64(value.low), vcreate_u64(value.high));
    return vreinterpretq_u32_u64(packed);
}

EeGpr128 unpackWordLanes(uint32x4_t lanes) noexcept {
    const uint64x2_t packed = vreinterpretq_u64_u32(lanes);
    return {
        vgetq_lane_u64(packed, 0),
        vgetq_lane_u64(packed, 1)
    };
}

uint16x8_t packHalfLanes(const EeGpr128& value) noexcept {
    const uint64x2_t packed = vcombine_u64(
        vcreate_u64(value.low), vcreate_u64(value.high));
    return vreinterpretq_u16_u64(packed);
}

EeGpr128 unpackHalfLanes(uint16x8_t lanes) noexcept {
    const uint64x2_t packed = vreinterpretq_u64_u16(lanes);
    return {
        vgetq_lane_u64(packed, 0),
        vgetq_lane_u64(packed, 1)
    };
}

uint8x16_t packByteLanes(const EeGpr128& value) noexcept {
    const uint64x2_t packed = vcombine_u64(
        vcreate_u64(value.low), vcreate_u64(value.high));
    return vreinterpretq_u8_u64(packed);
}

EeGpr128 unpackByteLanes(uint8x16_t lanes) noexcept {
    const uint64x2_t packed = vreinterpretq_u64_u8(lanes);
    return {
        vgetq_lane_u64(packed, 0),
        vgetq_lane_u64(packed, 1)
    };
}

bool executeMmi0WordOperationNeon(const EeGpr128& lhs,
                                  const EeGpr128& rhs,
                                  std::uint32_t subOpcode,
                                  EeGpr128& result) noexcept {
    const uint32x4_t left = packWordLanes(lhs);
    const uint32x4_t right = packWordLanes(rhs);
    const int32x4_t signedLeft = vreinterpretq_s32_u32(left);
    const int32x4_t signedRight = vreinterpretq_s32_u32(right);
    const uint16x8_t leftHalf = packHalfLanes(lhs);
    const uint16x8_t rightHalf = packHalfLanes(rhs);
    const int16x8_t signedLeftHalf = vreinterpretq_s16_u16(leftHalf);
    const int16x8_t signedRightHalf = vreinterpretq_s16_u16(rightHalf);
    const uint8x16_t leftByte = packByteLanes(lhs);
    const uint8x16_t rightByte = packByteLanes(rhs);
    const int8x16_t signedLeftByte = vreinterpretq_s8_u8(leftByte);
    const int8x16_t signedRightByte = vreinterpretq_s8_u8(rightByte);

    switch (subOpcode) {
    case 4U: // PADDH: wrapping 16-bit lane addition.
        result = unpackHalfLanes(vaddq_u16(leftHalf, rightHalf));
        return true;
    case 5U: // PSUBH: wrapping 16-bit lane subtraction.
        result = unpackHalfLanes(vsubq_u16(leftHalf, rightHalf));
        return true;
    case 6U: // PCGTH: signed 16-bit lane comparison.
        result = unpackHalfLanes(
            vreinterpretq_u16_s16(vcgtq_s16(signedLeftHalf, signedRightHalf)));
        return true;
    case 7U: // PMAXH: signed 16-bit lane maximum.
        result = unpackHalfLanes(
            vreinterpretq_u16_s16(vmaxq_s16(signedLeftHalf, signedRightHalf)));
        return true;
    case 8U: // PADDB: wrapping byte lane addition.
        result = unpackByteLanes(vaddq_u8(leftByte, rightByte));
        return true;
    case 9U: // PSUBB: wrapping byte lane subtraction.
        result = unpackByteLanes(vsubq_u8(leftByte, rightByte));
        return true;
    case 10U: // PCGTB: signed byte lane comparison.
        result = unpackByteLanes(
            vreinterpretq_u8_s8(vcgtq_s8(signedLeftByte, signedRightByte)));
        return true;
    case 0U: // PADDW: wrapping unsigned lane addition.
        result = unpackWordLanes(vaddq_u32(left, right));
        return true;
    case 1U: // PSUBW: wrapping unsigned lane subtraction.
        result = unpackWordLanes(vsubq_u32(left, right));
        return true;
    case 2U: // PCGTW: signed lane comparison.
        result = unpackWordLanes(
            vreinterpretq_u32_s32(vcgtq_s32(signedLeft, signedRight)));
        return true;
    case 3U: // PMAXW: signed lane maximum.
        result = unpackWordLanes(
            vreinterpretq_u32_s32(vmaxq_s32(signedLeft, signedRight)));
        return true;
    case 16U: // PADDSW: signed saturating lane addition.
        result = unpackWordLanes(
            vreinterpretq_u32_s32(vqaddq_s32(signedLeft, signedRight)));
        return true;
    case 17U: // PSUBSW: signed saturating lane subtraction.
        result = unpackWordLanes(
            vreinterpretq_u32_s32(vqsubq_s32(signedLeft, signedRight)));
        return true;
    case 20U: // PADDSH: signed saturating halfword addition.
        result = unpackHalfLanes(vreinterpretq_u16_s16(
            vqaddq_s16(signedLeftHalf, signedRightHalf)));
        return true;
    case 21U: // PSUBSH: signed saturating halfword subtraction.
        result = unpackHalfLanes(vreinterpretq_u16_s16(
            vqsubq_s16(signedLeftHalf, signedRightHalf)));
        return true;
    case 24U: // PADDSB: signed saturating byte addition.
        result = unpackByteLanes(vreinterpretq_u8_s8(
            vqaddq_s8(signedLeftByte, signedRightByte)));
        return true;
    case 25U: // PSUBSB: signed saturating byte subtraction.
        result = unpackByteLanes(vreinterpretq_u8_s8(
            vqsubq_s8(signedLeftByte, signedRightByte)));
        return true;
    default:
        return false;
    }
}
#endif

bool executeMmi0WordOperation(const EeGpr128& lhs,
                              const EeGpr128& rhs,
                              std::uint32_t subOpcode,
                              EeGpr128& result) noexcept {
    if (subOpcode == 18U || subOpcode == 19U || subOpcode == 22U ||
        subOpcode == 23U || subOpcode == 26U || subOpcode == 27U ||
        subOpcode == 30U || subOpcode == 31U) {
        return executeMmi0ShuffleOperation(lhs, rhs, subOpcode, result);
    }
#if defined(__aarch64__)
    if (executeMmi0WordOperationNeon(lhs, rhs, subOpcode, result)) {
        return true;
    }
#endif
    if ((subOpcode >= 4U && subOpcode <= 7U) ||
        subOpcode == 20U || subOpcode == 21U) {
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            const std::uint16_t left = halfLane(lhs, lane);
            const std::uint16_t right = halfLane(rhs, lane);
            std::uint16_t output = 0U;
            switch (subOpcode) {
            case 4U: output = static_cast<std::uint16_t>(left + right); break; // PADDH
            case 5U: output = static_cast<std::uint16_t>(left - right); break; // PSUBH
            case 6U: output = signedValue16(left) > signedValue16(right)
                ? 0xFFFFU : 0U; break; // PCGTH
            case 7U: output = signedValue16(left) > signedValue16(right)
                ? left : right; break; // PMAXH
            case 20U: { // PADDSH
                const std::int32_t sum =
                    static_cast<std::int32_t>(signedValue16(left)) +
                    static_cast<std::int32_t>(signedValue16(right));
                output = static_cast<std::uint16_t>(
                    sum > 32767 ? 32767 : (sum < -32768 ? -32768 : sum));
                break;
            }
            case 21U: { // PSUBSH
                const std::int32_t difference =
                    static_cast<std::int32_t>(signedValue16(left)) -
                    static_cast<std::int32_t>(signedValue16(right));
                output = static_cast<std::uint16_t>(
                    difference > 32767 ? 32767 :
                    (difference < -32768 ? -32768 : difference));
                break;
            }
            default: return false;
            }
            setHalfLane(result, lane, output);
        }
        return true;
    }
    if ((subOpcode >= 8U && subOpcode <= 10U) ||
        subOpcode == 24U || subOpcode == 25U) {
        for (std::uint32_t lane = 0U; lane < 16U; ++lane) {
            const std::uint8_t left = byteLane(lhs, lane);
            const std::uint8_t right = byteLane(rhs, lane);
            std::uint8_t output = 0U;
            switch (subOpcode) {
            case 8U: output = static_cast<std::uint8_t>(left + right); break; // PADDB
            case 9U: output = static_cast<std::uint8_t>(left - right); break; // PSUBB
            case 10U: output = signedValue8(left) > signedValue8(right)
                ? 0xFFU : 0U; break; // PCGTB
            case 24U: { // PADDSB
                const std::int32_t sum =
                    static_cast<std::int32_t>(signedValue8(left)) +
                    static_cast<std::int32_t>(signedValue8(right));
                output = static_cast<std::uint8_t>(
                    sum > 127 ? 127 : (sum < -128 ? -128 : sum));
                break;
            }
            case 25U: { // PSUBSB
                const std::int32_t difference =
                    static_cast<std::int32_t>(signedValue8(left)) -
                    static_cast<std::int32_t>(signedValue8(right));
                output = static_cast<std::uint8_t>(
                    difference > 127 ? 127 :
                    (difference < -128 ? -128 : difference));
                break;
            }
            default: return false;
            }
            setByteLane(result, lane, output);
        }
        return true;
    }
    for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
        const std::uint32_t left = wordLane(lhs, lane);
        const std::uint32_t right = wordLane(rhs, lane);
        std::uint32_t output = 0U;
        switch (subOpcode) {
        case 0U: // PADDW: independent wrapping 32-bit additions.
            output = left + right;
            break;
        case 1U: // PSUBW: independent wrapping 32-bit subtractions.
            output = left - right;
            break;
        case 2U: // PCGTW: signed greater-than, producing all-one masks.
            output = signedValue32(left) > signedValue32(right)
                ? 0xFFFFFFFFU : 0U;
            break;
        case 3U: // PMAXW: signed maximum.
            output = signedValue32(left) > signedValue32(right)
                ? left : right;
            break;
        case 16U: { // PADDSW: signed saturating addition.
            const std::int64_t sum =
                static_cast<std::int64_t>(signedValue32(left)) +
                static_cast<std::int64_t>(signedValue32(right));
            const std::int64_t clamped =
                sum > 0x7FFFFFFFLL ? 0x7FFFFFFFLL :
                (sum < -0x80000000LL ? -0x80000000LL : sum);
            output = static_cast<std::uint32_t>(clamped);
            break;
        }
        case 17U: { // PSUBSW: signed saturating subtraction.
            const std::int64_t difference =
                static_cast<std::int64_t>(signedValue32(left)) -
                static_cast<std::int64_t>(signedValue32(right));
            const std::int64_t clamped =
                difference > 0x7FFFFFFFLL ? 0x7FFFFFFFLL :
                (difference < -0x80000000LL ? -0x80000000LL : difference);
            output = static_cast<std::uint32_t>(clamped);
            break;
        }
        default:
            return false;
        }
        setWordLane(result, lane, output);
    }
    return true;
}

bool executeMmi1PackedOperation(const EeGpr128& lhs,
                                const EeGpr128& rhs,
                                std::uint32_t subOpcode,
                                EeGpr128& result) noexcept {
#if defined(__aarch64__)
    const uint32x4_t left = packWordLanes(lhs);
    const uint32x4_t right = packWordLanes(rhs);
    const int32x4_t signedLeft = vreinterpretq_s32_u32(left);
    const int32x4_t signedRight = vreinterpretq_s32_u32(right);
    const uint16x8_t leftHalf = packHalfLanes(lhs);
    const uint16x8_t rightHalf = packHalfLanes(rhs);
    const int16x8_t signedLeftHalf = vreinterpretq_s16_u16(leftHalf);
    const int16x8_t signedRightHalf = vreinterpretq_s16_u16(rightHalf);
    const uint8x16_t leftByte = packByteLanes(lhs);
    const uint8x16_t rightByte = packByteLanes(rhs);

    switch (subOpcode) {
    case 1U: // PABSW: saturating absolute value of RT.
        result = unpackWordLanes(vreinterpretq_u32_s32(
            vqabsq_s32(vreinterpretq_s32_u32(right))));
        return true;
    case 2U: // PCEQW
        result = unpackWordLanes(vceqq_u32(left, right));
        return true;
    case 3U: // PMINW: signed minimum.
        result = unpackWordLanes(
            vreinterpretq_u32_s32(vminq_s32(signedLeft, signedRight)));
        return true;
    case 4U: // PADSBH: subtract low halfwords, add high halfwords.
        result = unpackHalfLanes(vcombine_u16(
            vsub_u16(vget_low_u16(leftHalf), vget_low_u16(rightHalf)),
            vadd_u16(vget_high_u16(leftHalf), vget_high_u16(rightHalf))));
        return true;
    case 5U: // PABSH: saturating absolute value of RT.
        result = unpackHalfLanes(vreinterpretq_u16_s16(
            vqabsq_s16(vreinterpretq_s16_u16(rightHalf))));
        return true;
    case 6U: // PCEQH
        result = unpackHalfLanes(vceqq_u16(leftHalf, rightHalf));
        return true;
    case 7U: // PMINH: signed minimum.
        result = unpackHalfLanes(
            vreinterpretq_u16_s16(vminq_s16(signedLeftHalf, signedRightHalf)));
        return true;
    case 10U: // PCEQB
        result = unpackByteLanes(vceqq_u8(leftByte, rightByte));
        return true;
    case 17U: // PSUBUW: unsigned saturating word subtraction.
        result = unpackWordLanes(vqsubq_u32(left, right));
        return true;
    case 20U: // PADDUH: unsigned saturating halfword addition.
        result = unpackHalfLanes(vqaddq_u16(leftHalf, rightHalf));
        return true;
    case 21U: // PSUBUH: unsigned saturating halfword subtraction.
        result = unpackHalfLanes(vqsubq_u16(leftHalf, rightHalf));
        return true;
    case 24U: // PADDUB: unsigned saturating byte addition.
        result = unpackByteLanes(vqaddq_u8(leftByte, rightByte));
        return true;
    case 25U: // PSUBUB: unsigned saturating byte subtraction.
        result = unpackByteLanes(vqsubq_u8(leftByte, rightByte));
        return true;
    default:
        return false;
    }
#else
    if (subOpcode == 1U || subOpcode == 2U || subOpcode == 3U ||
        subOpcode == 17U) {
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            const std::uint32_t left = wordLane(lhs, lane);
            const std::uint32_t rightWord = wordLane(rhs, lane);
            std::uint32_t output = 0U;
            switch (subOpcode) {
            case 1U: {
                const std::int32_t value = signedValue32(rightWord);
                output = value == std::numeric_limits<std::int32_t>::min()
                    ? 0x7FFFFFFFU
                    : static_cast<std::uint32_t>(value < 0 ? -value : value);
                break;
            }
            case 2U:
                output = left == rightWord ? 0xFFFFFFFFU : 0U;
                break;
            case 3U:
                output = signedValue32(left) < signedValue32(rightWord)
                    ? left : rightWord;
                break;
            case 17U:
                output = left > rightWord ? left - rightWord : 0U;
                break;
            default:
                return false;
            }
            setWordLane(result, lane, output);
        }
        return true;
    }
    if (subOpcode == 4U || subOpcode == 5U || subOpcode == 6U ||
        subOpcode == 7U || subOpcode == 20U || subOpcode == 21U) {
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            const std::uint16_t left = halfLane(lhs, lane);
            const std::uint16_t rightHalf = halfLane(rhs, lane);
            std::uint16_t output = 0U;
            switch (subOpcode) {
            case 4U:
                output = lane < 4U
                    ? static_cast<std::uint16_t>(left - rightHalf)
                    : static_cast<std::uint16_t>(left + rightHalf);
                break;
            case 5U: {
                const std::int16_t value = signedValue16(rightHalf);
                output = value == std::numeric_limits<std::int16_t>::min()
                    ? 0x7FFFU
                    : static_cast<std::uint16_t>(value < 0 ? -value : value);
                break;
            }
            case 6U:
                output = left == rightHalf ? 0xFFFFU : 0U;
                break;
            case 7U:
                output = signedValue16(left) < signedValue16(rightHalf)
                    ? left : rightHalf;
                break;
            case 20U: {
                const std::uint32_t sum =
                    static_cast<std::uint32_t>(left) + rightHalf;
                output = static_cast<std::uint16_t>(
                    sum > 0xFFFFU ? 0xFFFFU : sum);
                break;
            }
            case 21U:
                output = left > rightHalf
                    ? static_cast<std::uint16_t>(left - rightHalf) : 0U;
                break;
            default:
                return false;
            }
            setHalfLane(result, lane, output);
        }
        return true;
    }
    if (subOpcode == 10U || subOpcode == 24U || subOpcode == 25U) {
        for (std::uint32_t lane = 0U; lane < 16U; ++lane) {
            const std::uint8_t left = byteLane(lhs, lane);
            const std::uint8_t rightByte = byteLane(rhs, lane);
            std::uint8_t output = 0U;
            switch (subOpcode) {
            case 10U:
                output = left == rightByte ? 0xFFU : 0U;
                break;
            case 24U: {
                const std::uint16_t sum =
                    static_cast<std::uint16_t>(left) + rightByte;
                output = static_cast<std::uint8_t>(
                    sum > 0xFFU ? 0xFFU : sum);
                break;
            }
            case 25U:
                output = left > rightByte
                    ? static_cast<std::uint8_t>(left - rightByte) : 0U;
                break;
            default:
                return false;
            }
            setByteLane(result, lane, output);
        }
        return true;
    }
    return false;
#endif
}

// MMI2/MMI3 logical instructions operate on the complete 128-bit GPR.
// The NEON path handles both 64-bit halves together; the scalar path is the
// portable reference used by host tests.
bool executeMmiLogicalOperation(const EeGpr128& lhs,
                                const EeGpr128& rhs,
                                std::uint32_t operation,
                                EeGpr128& result) noexcept {
#if defined(__aarch64__)
    const uint64x2_t left = vcombine_u64(
        vcreate_u64(lhs.low), vcreate_u64(lhs.high));
    const uint64x2_t right = vcombine_u64(
        vcreate_u64(rhs.low), vcreate_u64(rhs.high));
    uint64x2_t output{};
    switch (operation) {
    case 18U: // PAND
        output = vandq_u64(left, right);
        break;
    case 19U: // PXOR
        output = veorq_u64(left, right);
        break;
    case 20U: // PNOR
        output = veorq_u64(vorrq_u64(left, right), vdupq_n_u64(~std::uint64_t{0}));
        break;
    case 21U: // POR
        output = vorrq_u64(left, right);
        break;
    default:
        return false;
    }
    result.low = vgetq_lane_u64(output, 0);
    result.high = vgetq_lane_u64(output, 1);
    return true;
#else
    switch (operation) {
    case 18U: // PAND
        result.low = lhs.low & rhs.low;
        result.high = lhs.high & rhs.high;
        return true;
    case 19U: // PXOR
        result.low = lhs.low ^ rhs.low;
        result.high = lhs.high ^ rhs.high;
        return true;
    case 20U: // PNOR
        result.low = ~(lhs.low | rhs.low);
        result.high = ~(lhs.high | rhs.high);
        return true;
    case 21U: // POR
        result.low = lhs.low | rhs.low;
        result.high = lhs.high | rhs.high;
        return true;
    default:
        return false;
    }
#endif
}

// QFSRV shifts the 256-bit concatenation Rt:Rs right by SA*8 bits,
// returning the low 128 bits. Explicit boundary cases avoid shifts by 64.
void executeMmi1Qfsrv(const EeGpr128& lhs,
                      const EeGpr128& rhs,
                      std::uint32_t sa,
                      EeGpr128& result) noexcept {
    const std::uint32_t shiftBits = (sa & 0x0FU) << 3U;
    if (shiftBits == 0U) {
        result = rhs;
    } else if (shiftBits < 64U) {
        result.low = (rhs.low >> shiftBits) |
                     (rhs.high << (64U - shiftBits));
        result.high = (rhs.high >> shiftBits) |
                      (lhs.low << (64U - shiftBits));
    } else if (shiftBits == 64U) {
        result.low = rhs.high;
        result.high = lhs.low;
    } else {
        const std::uint32_t laneShift = shiftBits - 64U;
        const std::uint32_t carryShift = 64U - laneShift;
        result.low = (rhs.high >> laneShift) |
                     (lhs.low << carryShift);
        result.high = (lhs.low >> laneShift) |
                      (lhs.high << carryShift);
    }
}

// MMI1 extraction instructions interleave the upper lanes of Rt and Rs.
// Inputs are captured before Rd is written, so Rd may alias either source.
bool executeMmi1Extraction(const EeGpr128& lhs,
                           const EeGpr128& rhs,
                           std::uint32_t subOpcode,
                           EeGpr128& result) noexcept {
    switch (subOpcode) {
    case 18U: // PEXTUW: interleave words 2 and 3.
        setWordLane(result, 0U, wordLane(rhs, 2U));
        setWordLane(result, 1U, wordLane(lhs, 2U));
        setWordLane(result, 2U, wordLane(rhs, 3U));
        setWordLane(result, 3U, wordLane(lhs, 3U));
        return true;
    case 22U: // PEXTUH: interleave halfwords 4 through 7.
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            setHalfLane(result, lane * 2U, halfLane(rhs, lane + 4U));
            setHalfLane(result, lane * 2U + 1U, halfLane(lhs, lane + 4U));
        }
        return true;
    case 26U: // PEXTUB: interleave bytes 8 through 15.
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            setByteLane(result, lane * 2U, byteLane(rhs, lane + 8U));
            setByteLane(result, lane * 2U + 1U, byteLane(lhs, lane + 8U));
        }
        return true;
    default:
        return false;
    }
}

// MMI2/MMI3 packed data rearrangement. Inputs are snapshotted by the caller,
// so these lane selections are safe when Rd aliases Rs or Rt.
// The word multiply/divide family uses the even 32-bit lanes (0 and 2).
// Results occupy the two 64-bit halves of HI/LO; multiply also writes Rd.
void executeMmiWordMultiply(const EeGpr128& lhs,
                            const EeGpr128& rhs,
                            bool signedOperands,
                            EeGpr128& hi,
                            EeGpr128& lo,
                            EeGpr128& result) noexcept {
    for (std::uint32_t outputLane = 0U; outputLane < 2U; ++outputLane) {
        const std::uint32_t sourceLane = outputLane * 2U;
        const std::uint32_t leftWord = wordLane(lhs, sourceLane);
        const std::uint32_t rightWord = wordLane(rhs, sourceLane);
        std::uint64_t product = 0U;
        if (signedOperands) {
            const std::int64_t left = signedValue32(leftWord);
            const std::int64_t right = signedValue32(rightWord);
            product = static_cast<std::uint64_t>(left * right);
        } else {
            product = static_cast<std::uint64_t>(leftWord) *
                      static_cast<std::uint64_t>(rightWord);
        }

        const std::uint32_t lowWord = static_cast<std::uint32_t>(product);
        const std::uint32_t highWord = static_cast<std::uint32_t>(product >> 32U);
        const std::uint64_t lowResult = signExtend32(lowWord);
        const std::uint64_t highResult = signExtend32(highWord);
        if (outputLane == 0U) {
            result.low = product;
            lo.low = lowResult;
            hi.low = highResult;
        } else {
            result.high = product;
            lo.high = lowResult;
            hi.high = highResult;
        }
    }
}

void executeMmiWordDivide(const EeGpr128& lhs,
                          const EeGpr128& rhs,
                          bool signedOperands,
                          EeGpr128& hi,
                          EeGpr128& lo) noexcept {
    for (std::uint32_t outputLane = 0U; outputLane < 2U; ++outputLane) {
        const std::uint32_t sourceLane = outputLane * 2U;
        const std::uint32_t dividend = wordLane(lhs, sourceLane);
        const std::uint32_t divisor = wordLane(rhs, sourceLane);
        std::uint32_t quotient = 0U;
        std::uint32_t remainder = 0U;

        if (signedOperands) {
            if (dividend == 0x80000000U && divisor == 0xFFFFFFFFU) {
                quotient = 0x80000000U;
                remainder = 0U;
            } else {
                const std::int32_t signedDividend = signedValue32(dividend);
                const std::int32_t signedDivisor = signedValue32(divisor);
                if (signedDivisor != 0) {
                    quotient = static_cast<std::uint32_t>(
                        signedDividend / signedDivisor);
                    remainder = static_cast<std::uint32_t>(
                        signedDividend % signedDivisor);
                } else {
                    quotient = signedDividend < 0 ? 1U : 0xFFFFFFFFU;
                    remainder = dividend;
                }
            }
        } else if (divisor != 0U) {
            quotient = dividend / divisor;
            remainder = dividend % divisor;
        } else {
            quotient = 0xFFFFFFFFU;
            // The EE exposes the signed interpretation of Rs in HI on /0.
            remainder = dividend;
        }

        const std::uint64_t quotientResult = signExtend32(quotient);
        const std::uint64_t remainderResult = signExtend32(remainder);
        if (outputLane == 0U) {
            lo.low = quotientResult;
            hi.low = remainderResult;
        } else {
            lo.high = quotientResult;
            hi.high = remainderResult;
        }
    }
}

// PMADDW/PMSUBW operate on the even word lanes, accumulate into the
// paired HI/LO 64-bit slots, and return the interleaved low/high words in Rd.
// The MADD form preserves the R5900 correction observed in the reference
// implementation for its first word lane.
void executeMmiSignedWordMultiplyAccumulate(const EeGpr128& lhs,
                                             const EeGpr128& rhs,
                                             bool subtract,
                                             EeGpr128& hi,
                                             EeGpr128& lo,
                                             EeGpr128& result) noexcept {
    constexpr std::int64_t kR5900MultiplyCorrectionDivisor = 4294967295LL;
    for (std::uint32_t outputLane = 0U; outputLane < 2U; ++outputLane) {
        const std::uint32_t sourceLane = outputLane * 2U;
        const std::uint32_t leftWord = wordLane(lhs, sourceLane);
        const std::uint32_t rightWord = wordLane(rhs, sourceLane);
        const std::int64_t signedProduct =
            signedValue32(leftWord) * signedValue32(rightWord);
        const std::uint64_t productBits = static_cast<std::uint64_t>(signedProduct);
        const std::uint64_t hiContribution =
            static_cast<std::uint64_t>(
                signedValue32(wordLane(hi, sourceLane)) * 4294967296LL);
        std::uint64_t adjustedHigh = subtract
            ? hiContribution - productBits
            : hiContribution + productBits;

        if (!subtract && outputLane == 0U &&
            (((rightWord & 0x7FFFFFFFU) == 0U) ||
             ((rightWord & 0x7FFFFFFFU) == 0x7FFFFFFFU)) &&
            leftWord != rightWord) {
            adjustedHigh += 0x70000000ULL;
        }

        const std::int64_t signedAdjustedHigh = signedValue64(adjustedHigh);
        const std::int64_t dividedHigh =
            signedAdjustedHigh / kR5900MultiplyCorrectionDivisor;
        const std::uint32_t highWord =
            static_cast<std::uint32_t>(dividedHigh);
        const std::uint32_t lowProduct = static_cast<std::uint32_t>(productBits);
        const std::uint32_t currentLow = wordLane(lo, sourceLane);
        const std::uint32_t lowWord = subtract
            ? currentLow - lowProduct
            : currentLow + lowProduct;

        const std::uint64_t lowSlot = signExtend32(lowWord);
        const std::uint64_t highSlot = signExtend32(highWord);
        if (outputLane == 0U) {
            lo.low = lowSlot;
            hi.low = highSlot;
        } else {
            lo.high = lowSlot;
            hi.high = highSlot;
        }
        setWordLane(result, sourceLane, lowWord);
        setWordLane(result, sourceLane + 1U, highWord);
    }
}

// PHMADH/PHMSBH perform pairwise signed halfword products. The second
// product is also exposed in the adjacent HI/LO word; PHMSBH's inverted
// second word is an observed R5900 behavior, not a generic arithmetic rule.
void executeMmiHalfwordPairMultiply(const EeGpr128& lhs,
                                    const EeGpr128& rhs,
                                    bool subtractFirst,
                                    bool invertSecond,
                                    EeGpr128& hi,
                                    EeGpr128& lo,
                                    EeGpr128& result) noexcept {
    for (std::uint32_t group = 0U; group < 4U; ++group) {
        const std::uint32_t firstLane = group * 2U;
        const std::int32_t firstProduct =
            signedValue16(halfLane(lhs, firstLane)) *
            signedValue16(halfLane(rhs, firstLane));
        const std::int32_t secondProduct =
            signedValue16(halfLane(lhs, firstLane + 1U)) *
            signedValue16(halfLane(rhs, firstLane + 1U));
        const std::uint32_t combined = static_cast<std::uint32_t>(
            subtractFirst ? secondProduct - firstProduct
                          : secondProduct + firstProduct);
        const std::uint32_t second = invertSecond
            ? ~static_cast<std::uint32_t>(secondProduct)
            : static_cast<std::uint32_t>(secondProduct);
        const bool writesHi = (group & 1U) != 0U;
        const std::uint32_t destinationWord = (group / 2U) * 2U;
        EeGpr128& destination = writesHi ? hi : lo;
        setWordLane(destination, destinationWord, combined);
        setWordLane(destination, destinationWord + 1U, second);
    }

    setWordLane(result, 0U, wordLane(lo, 0U));
    setWordLane(result, 1U, wordLane(hi, 0U));
    setWordLane(result, 2U, wordLane(lo, 2U));
    setWordLane(result, 3U, wordLane(hi, 2U));
}

// PMADDH/PMSUBH multiply all eight signed halfword lanes and accumulate
// each 32-bit product in its assigned HI or LO word lane.
void executeMmiHalfwordMultiplyAccumulate(const EeGpr128& lhs,
                                          const EeGpr128& rhs,
                                          bool subtract,
                                          EeGpr128& hi,
                                          EeGpr128& lo,
                                          EeGpr128& result) noexcept {
    for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
        const std::int32_t left = signedValue16(halfLane(lhs, lane));
        const std::int32_t right = signedValue16(halfLane(rhs, lane));
        const std::uint32_t product = static_cast<std::uint32_t>(left * right);
        const bool writesHi = (lane >= 2U && lane < 4U) || lane >= 6U;
        const std::uint32_t destinationWord =
            (lane / 4U) * 2U + (lane & 1U);
        EeGpr128& destination = writesHi ? hi : lo;
        const std::uint32_t accumulator = wordLane(destination, destinationWord);
        const std::uint32_t accumulated = subtract
            ? accumulator - product
            : accumulator + product;
        setWordLane(destination, destinationWord, accumulated);
    }

    setWordLane(result, 0U, wordLane(lo, 0U));
    setWordLane(result, 1U, wordLane(hi, 0U));
    setWordLane(result, 2U, wordLane(lo, 2U));
    setWordLane(result, 3U, wordLane(hi, 2U));
}

// PMADDUW accumulates two unsigned 32x32 products in the paired
// 64-bit HI/LO lanes. The architectural 32-bit HI/LO halves are sign-extended
// into their 64-bit slots, while Rd receives the complete 64-bit sums.
void executeMmiUnsignedWordMultiplyAccumulate(const EeGpr128& lhs,
                                              const EeGpr128& rhs,
                                              EeGpr128& hi,
                                              EeGpr128& lo,
                                              EeGpr128& result) noexcept {
    for (std::uint32_t outputLane = 0U; outputLane < 2U; ++outputLane) {
        const std::uint32_t sourceLane = outputLane * 2U;
        const std::uint64_t accumulator =
            static_cast<std::uint64_t>(wordLane(lo, sourceLane)) |
            (static_cast<std::uint64_t>(wordLane(hi, sourceLane)) << 32U);
        const std::uint64_t product =
            static_cast<std::uint64_t>(wordLane(lhs, sourceLane)) *
            static_cast<std::uint64_t>(wordLane(rhs, sourceLane));
        const std::uint64_t sum = accumulator + product;
        const std::uint32_t lowWord = static_cast<std::uint32_t>(sum);
        const std::uint32_t highWord = static_cast<std::uint32_t>(sum >> 32U);
        if (outputLane == 0U) {
            result.low = sum;
            lo.low = signExtend32(lowWord);
            hi.low = signExtend32(highWord);
        } else {
            result.high = sum;
            lo.high = signExtend32(lowWord);
            hi.high = signExtend32(highWord);
        }
    }
}

// PMULTH multiplies all eight signed halfword lanes. Product lanes are
// distributed between HI/LO exactly as the R5900 packed arithmetic unit
// exposes them; Rd receives the even products from LO/HI.
void executeMmiHalfwordMultiply(const EeGpr128& lhs,
                                const EeGpr128& rhs,
                                EeGpr128& hi,
                                EeGpr128& lo,
                                EeGpr128& result) noexcept {
    for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
        const std::int32_t left = signedValue16(halfLane(lhs, lane));
        const std::int32_t right = signedValue16(halfLane(rhs, lane));
        const std::uint32_t product = static_cast<std::uint32_t>(left * right);
        const bool writesHi = (lane >= 2U && lane < 4U) || lane >= 6U;
        const std::uint32_t destinationWord = (lane / 4U) * 2U + (lane & 1U);
        setWordLane(writesHi ? hi : lo, destinationWord, product);
    }

    setWordLane(result, 0U, wordLane(lo, 0U));
    setWordLane(result, 1U, wordLane(hi, 0U));
    setWordLane(result, 2U, wordLane(lo, 2U));
    setWordLane(result, 3U, wordLane(hi, 2U));
}

// PDIVBW divides each of four signed words by Rt.halfword[0].
void executeMmiWordByHalfwordDivide(const EeGpr128& lhs,
                                    const EeGpr128& rhs,
                                    EeGpr128& hi,
                                    EeGpr128& lo) noexcept {
    const std::int32_t divisor = signedValue16(halfLane(rhs, 0U));
    for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
        const std::uint32_t dividendBits = wordLane(lhs, lane);
        const std::int32_t dividend = signedValue32(dividendBits);
        std::uint32_t quotient = 0U;
        std::uint32_t remainder = 0U;

        if (dividendBits == 0x80000000U && divisor == -1) {
            quotient = 0x80000000U;
        } else if (divisor != 0) {
            quotient = static_cast<std::uint32_t>(dividend / divisor);
            remainder = static_cast<std::uint32_t>(dividend % divisor);
        } else {
            quotient = dividend < 0 ? 1U : 0xFFFFFFFFU;
            remainder = dividendBits;
        }
        setWordLane(lo, lane, quotient);
        setWordLane(hi, lane, remainder);
    }
}

// PSLLVW/PSRLVW/PSRAVW act on the even 32-bit lanes and sign-extend
// each result into one 64-bit half of the EE's 128-bit destination.
bool executeMmiVariableWordShift(const EeGpr128& shiftCounts,
                                 const EeGpr128& values,
                                 std::uint32_t operation,
                                 EeGpr128& result) noexcept {
    for (std::uint32_t outputLane = 0U; outputLane < 2U; ++outputLane) {
        const std::uint32_t sourceLane = outputLane * 2U;
        const std::uint32_t amount = wordLane(shiftCounts, sourceLane) & 0x1FU;
        const std::uint32_t value = wordLane(values, sourceLane);
        std::uint32_t shifted = 0U;
        switch (operation) {
        case 2U: // PSLLVW
            shifted = value << amount;
            break;
        case 3U: // PSRLVW
            shifted = value >> amount;
            break;
        case 4U: // PSRAVW
            shifted = arithmeticShiftRight32(value, amount);
            break;
        default:
            return false;
        }
        const std::uint64_t extended = signExtend32(shifted);
        if (outputLane == 0U) {
            result.low = extended;
        } else {
            result.high = extended;
        }
    }
    return true;
}

bool executeMmi2ShuffleOperation(const EeGpr128& lhs,
                                 const EeGpr128& rhs,
                                 std::uint32_t subOpcode,
                                 EeGpr128& result) noexcept {
    switch (subOpcode) {
    case 10U: // PINTH: interleave Rt lower halfwords with Rs upper halfwords.
        for (std::uint32_t lane=0U; lane<8U; ++lane) {
            const std::uint16_t value = (lane & 1U) == 0U
                ? halfLane(rhs, lane / 2U)
                : halfLane(lhs, 4U + lane / 2U);
            setHalfLane(result, lane, value);
        }
        return true;
    case 14U: // PCPYLD: {Rs.low, Rt.low}.
        result.low=rhs.low;
        result.high=lhs.low;
        return true;
    case 26U: { // PEXEH: reverse the first three halfwords in each 64-bit half.
        constexpr std::uint32_t indices[8]={2U,1U,0U,3U,6U,5U,4U,7U};
        for(std::uint32_t lane=0U;lane<8U;++lane) {
            setHalfLane(result,lane,halfLane(rhs,indices[lane]));
        }
        return true;
    }
    case 27U: { // PREVH: reverse halfwords independently in each 64-bit half.
        constexpr std::uint32_t indices[8]={3U,2U,1U,0U,7U,6U,5U,4U};
        for(std::uint32_t lane=0U;lane<8U;++lane) {
            setHalfLane(result,lane,halfLane(rhs,indices[lane]));
        }
        return true;
    }
    case 30U: { // PEXEW: [w2,w1,w0,w3].
        constexpr std::uint32_t indices[4]={2U,1U,0U,3U};
        for(std::uint32_t lane=0U;lane<4U;++lane) {
            setWordLane(result,lane,wordLane(rhs,indices[lane]));
        }
        return true;
    }
    case 31U: { // PROT3W: [w1,w2,w0,w3].
        constexpr std::uint32_t indices[4]={1U,2U,0U,3U};
        for(std::uint32_t lane=0U;lane<4U;++lane) {
            setWordLane(result,lane,wordLane(rhs,indices[lane]));
        }
        return true;
    }
    default:
        return false;
    }
}

bool executeMmi3ShuffleOperation(const EeGpr128& lhs,
                                 const EeGpr128& rhs,
                                 std::uint32_t subOpcode,
                                 EeGpr128& result) noexcept {
    switch (subOpcode) {
    case 10U: // PINTEH: interleave even halfwords from Rt and Rs.
        for(std::uint32_t lane=0U;lane<8U;++lane) {
            const std::uint16_t value = (lane & 1U) == 0U
                ? halfLane(rhs,lane)
                : halfLane(lhs,lane-1U);
            setHalfLane(result,lane,value);
        }
        return true;
    case 14U: // PCPYUD: {Rt.high, Rs.high}.
        result.low=lhs.high;
        result.high=rhs.high;
        return true;
    case 26U: { // PEXCH: swap halfwords 1 and 2 in each 64-bit half.
        constexpr std::uint32_t indices[8]={0U,2U,1U,3U,4U,6U,5U,7U};
        for(std::uint32_t lane=0U;lane<8U;++lane) {
            setHalfLane(result,lane,halfLane(rhs,indices[lane]));
        }
        return true;
    }
    case 27U: // PCPYH: replicate the first halfword of each 64-bit half.
        for(std::uint32_t lane=0U;lane<8U;++lane) {
            setHalfLane(result,lane,halfLane(rhs,(lane/4U)*4U));
        }
        return true;
    case 28U: { // PEXCW: [w0,w2,w1,w3].
        constexpr std::uint32_t indices[4]={0U,2U,1U,3U};
        for(std::uint32_t lane=0U;lane<4U;++lane) {
            setWordLane(result,lane,wordLane(rhs,indices[lane]));
        }
        return true;
    }
    default:
        return false;
    }
}

// MMI1 PADDUW is four independent unsigned 32-bit saturating additions.
// AArch64 NEON performs all four lanes in one instruction; the scalar path
// remains the executable reference for host tests and non-ARM builds.
EeGpr128 addUnsignedSaturatingWords(const EeGpr128& lhs,
                                    const EeGpr128& rhs) noexcept {
#if defined(__aarch64__)
    const uint64x2_t lhsPacked = vcombine_u64(
        vcreate_u64(lhs.low), vcreate_u64(lhs.high));
    const uint64x2_t rhsPacked = vcombine_u64(
        vcreate_u64(rhs.low), vcreate_u64(rhs.high));
    const uint32x4_t sum = vqaddq_u32(
        vreinterpretq_u32_u64(lhsPacked),
        vreinterpretq_u32_u64(rhsPacked));
    const uint64x2_t packedResult = vreinterpretq_u64_u32(sum);
    return {
        vgetq_lane_u64(packedResult, 0),
        vgetq_lane_u64(packedResult, 1)
    };
#else
    const std::uint32_t lhsLanes[4] = {
        static_cast<std::uint32_t>(lhs.low),
        static_cast<std::uint32_t>(lhs.low >> 32U),
        static_cast<std::uint32_t>(lhs.high),
        static_cast<std::uint32_t>(lhs.high >> 32U)
    };
    const std::uint32_t rhsLanes[4] = {
        static_cast<std::uint32_t>(rhs.low),
        static_cast<std::uint32_t>(rhs.low >> 32U),
        static_cast<std::uint32_t>(rhs.high),
        static_cast<std::uint32_t>(rhs.high >> 32U)
    };
    std::uint32_t resultLanes[4]{};
    for (std::size_t lane = 0U; lane < 4U; ++lane) {
        const std::uint64_t sum =
            static_cast<std::uint64_t>(lhsLanes[lane]) + rhsLanes[lane];
        resultLanes[lane] = sum > 0xFFFFFFFFULL
            ? 0xFFFFFFFFU
            : static_cast<std::uint32_t>(sum);
    }
    return {
        static_cast<std::uint64_t>(resultLanes[0]) |
            (static_cast<std::uint64_t>(resultLanes[1]) << 32U),
        static_cast<std::uint64_t>(resultLanes[2]) |
            (static_cast<std::uint64_t>(resultLanes[3]) << 32U)
    };
#endif
}

} // namespace

bool EeInterpreter::shouldTakeCop0Branch(bool condition,
                                          bool branchOnTrue) noexcept {
    return condition == branchOnTrue;
}

void EeInterpreter::reset() noexcept {
    state_ = EeCpuState{};
    state_.pc = 0xBFC00000U;
    state_.vu0.vectorRegisters[0] = kVu0Vf00;
}

std::uint64_t EeInterpreter::readGpr(const EeCpuState& state,
                                     std::uint32_t index) noexcept {
    return index == 0U ? 0U : state.gpr[index & kRegisterMask].low;
}

void EeInterpreter::writeGpr(EeCpuState& state,
                             std::uint32_t index,
                             std::uint64_t value) noexcept {
    if (index != 0U) {
        // Integer instructions update the low 64-bit lane. The upper 64-bit
        // lane remains available for the later MMI/vector implementation.
        state.gpr[index & kRegisterMask].low = value;
    }
}

EeStepResult EeInterpreter::raiseException(
    EeExceptionCode code,
    std::uint32_t instructionPc,
    bool inBranchDelaySlot,
    std::uint32_t instruction,
    std::uint8_t coprocessorNumber) noexcept {
    const EeExceptionResult exception = cop0_.enterException(
        code, instructionPc, inBranchDelaySlot, false, 0U, coprocessorNumber);
    state_.branchPending = false;

    EeStepResult result{};
    result.status = exception.entered ? EeStepStatus::Exception :
                    EeStepStatus::BlockedByErrorLevel;
    result.pcBefore = instructionPc;
    result.pcAfter = exception.entered ? exception.vectorAddress : instructionPc;
    result.instruction = instruction;
    result.inBranchDelaySlot = inBranchDelaySlot;
    result.exception = exception;
    state_.pc = result.pcAfter;
    return result;
}

EeStepResult EeInterpreter::raiseMemoryException(
    const EeMemoryAccessResult& accessResult,
    EeTlbAccess access,
    std::uint32_t instructionPc,
    bool inBranchDelaySlot,
    std::uint32_t instruction) noexcept {
    const EeExceptionResult exception = memoryBus_.enterExceptionForFault(
        accessResult, access, instructionPc, inBranchDelaySlot);
    state_.branchPending = false;

    EeStepResult result{};
    result.status = exception.entered ? EeStepStatus::Exception :
                    EeStepStatus::BlockedByErrorLevel;
    result.pcBefore = instructionPc;
    result.pcAfter = exception.entered ? exception.vectorAddress : instructionPc;
    result.instruction = instruction;
    result.inBranchDelaySlot = inBranchDelaySlot;
    result.memoryFault = accessResult.fault;
    result.faultVirtualAddress = accessResult.virtualAddress;
    result.faultPhysicalAddress = accessResult.physicalAddress;
    result.memoryAccessWidth = accessResult.width;
    result.memoryAccess = access;
    result.exception = exception;
    state_.pc = result.pcAfter;
    return result;
}

EeStepResult EeInterpreter::step() noexcept {
    const std::uint32_t instructionPc = state_.pc;

    // External EE interrupts are sampled at instruction boundaries. A pending
    // branch must retire its delay slot before the interrupt is taken.
    if (!state_.branchPending) {
        const std::uint32_t pendingInterrupts =
            memoryBus_.pendingCpuInterruptMask();
        if (cop0_.hardwareInterruptsEnabled(pendingInterrupts)) {
            const EeExceptionResult exception = cop0_.enterHardwareInterrupt(
                pendingInterrupts, instructionPc, false);
            state_.branchPending = false;

            EeStepResult result{};
            result.status = exception.entered ? EeStepStatus::Exception :
                            EeStepStatus::BlockedByErrorLevel;
            result.pcBefore = instructionPc;
            result.pcAfter = exception.entered ? exception.vectorAddress :
                                                 instructionPc;
            result.exception = exception;
            state_.pc = result.pcAfter;
            return result;
        }
    }

    const bool inDelaySlot = state_.branchPending;
    const std::uint32_t delayedBranchTarget = state_.branchTarget;
    state_.branchPending = false;

    std::uint32_t instruction = 0;
    const EeMemoryAccessResult fetch = memoryBus_.fetch32(instructionPc, instruction);
    if (!fetch.succeeded()) {
        return raiseMemoryException(
            fetch, EeTlbAccess::Execute, instructionPc, inDelaySlot, 0U);
    }

    const std::uint32_t opcode = instruction >> 26U;
    const std::uint32_t rs = (instruction >> 21U) & kRegisterMask;
    const std::uint32_t rt = (instruction >> 16U) & kRegisterMask;
    const std::uint32_t rd = (instruction >> 11U) & kRegisterMask;
    const std::uint32_t shift = (instruction >> 6U) & 0x1FU;
    const std::uint32_t function = instruction & kOpcodeMask;
    const auto immediate = static_cast<std::int16_t>(instruction & 0xFFFFU);
    const std::uint32_t nextPc = instructionPc + 4U;
    const std::uint64_t rsValue = readGpr(state_, rs);
    const std::uint64_t rtValue = readGpr(state_, rt);
    bool controlTransfer = false;
    std::uint32_t controlTarget = 0U;

    const auto finish = [&]() noexcept {
        if (inDelaySlot) {
            state_.pc = delayedBranchTarget;
        } else {
            state_.pc = nextPc;
        }
        ++state_.instructionsExecuted;

        EeStepResult result{};
        result.status = EeStepStatus::Executed;
        result.pcBefore = instructionPc;
        result.pcAfter = state_.pc;
        result.instruction = instruction;
        result.inBranchDelaySlot = inDelaySlot;
        return result;
    };

    const auto scheduleBranch = [&](bool taken, bool likely,
                                    std::uint32_t target) noexcept -> EeStepResult {
        if (inDelaySlot) {
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, true, instruction);
        }
        if (!taken && likely) {
            state_.pc = instructionPc + 8U;
            ++state_.instructionsExecuted;
            EeStepResult result{};
            result.status = EeStepStatus::Executed;
            result.pcBefore = instructionPc;
            result.pcAfter = state_.pc;
            result.instruction = instruction;
            return result;
        }
        state_.branchPending = true;
        state_.branchTarget = taken ? target : instructionPc + 8U;
        state_.pc = nextPc;
        ++state_.instructionsExecuted;
        EeStepResult result{};
        result.status = EeStepStatus::Executed;
        result.pcBefore = instructionPc;
        result.pcAfter = state_.pc;
        result.instruction = instruction;
        return result;
    };

    const auto memoryFailure = [&](const EeMemoryAccessResult& accessResult,
                                   EeTlbAccess access) noexcept {
        return raiseMemoryException(
            accessResult, access, instructionPc, inDelaySlot, instruction);
    };

    switch (opcode) {
    case 0x00U: { // SPECIAL
        switch (function) {
        case 0x00U: // SLL
            writeGpr(state_, rd, EeIntegerAlu::shiftLeftLogical32(
                static_cast<std::uint32_t>(rtValue), shift));
            break;
        case 0x02U: // SRL
            writeGpr(state_, rd, EeIntegerAlu::shiftRightLogical32(
                static_cast<std::uint32_t>(rtValue), shift));
            break;
        case 0x03U: // SRA
            writeGpr(state_, rd, EeIntegerAlu::shiftRightArithmetic32(
                static_cast<std::uint32_t>(rtValue), shift));
            break;
        case 0x04U: // SLLV
            writeGpr(state_, rd, EeIntegerAlu::shiftLeftLogicalVariable32(
                static_cast<std::uint32_t>(rtValue),
                static_cast<std::uint32_t>(rsValue)));
            break;
        case 0x06U: // SRLV
            writeGpr(state_, rd, EeIntegerAlu::shiftRightLogicalVariable32(
                static_cast<std::uint32_t>(rtValue),
                static_cast<std::uint32_t>(rsValue)));
            break;
        case 0x07U: // SRAV
            writeGpr(state_, rd, EeIntegerAlu::shiftRightArithmeticVariable32(
                static_cast<std::uint32_t>(rtValue),
                static_cast<std::uint32_t>(rsValue)));
            break;
        case 0x08U: // JR
            if (inDelaySlot) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, true, instruction);
            }
            controlTransfer = true;
            controlTarget = static_cast<std::uint32_t>(rsValue);
            break;
        case 0x09U: // JALR
            if (inDelaySlot) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, true, instruction);
            }
            writeGpr(state_, rd, static_cast<std::uint64_t>(instructionPc + 8U));
            controlTransfer = true;
            controlTarget = static_cast<std::uint32_t>(rsValue);
            break;
        case 0x0CU: // SYSCALL
            return raiseException(EeExceptionCode::Syscall,
                                  instructionPc, inDelaySlot, instruction);
        case 0x0DU: // BREAK
            return raiseException(EeExceptionCode::Breakpoint,
                                  instructionPc, inDelaySlot, instruction);
        case 0x0FU: // SYNC (ordering is a later cache/bus concern)
            break;
        case 0x10U: // MFHI
            writeGpr(state_, rd, state_.hi.low);
            break;
        case 0x11U: // MTHI
            state_.hi.low = rsValue;
            break;
        case 0x12U: // MFLO
            writeGpr(state_, rd, state_.lo.low);
            break;
        case 0x13U: // MTLO
            state_.lo.low = rsValue;
            break;
        case 0x0AU: // MOVZ
            if (rtValue == 0U) writeGpr(state_, rd, rsValue);
            break;
        case 0x0BU: // MOVN
            if (rtValue != 0U) writeGpr(state_, rd, rsValue);
            break;
        case 0x14U: // DSLLV
            writeGpr(state_, rd, rtValue << (static_cast<std::uint32_t>(rsValue) & 0x3FU));
            break;
        case 0x16U: // DSRLV
            writeGpr(state_, rd, rtValue >> (static_cast<std::uint32_t>(rsValue) & 0x3FU));
            break;
        case 0x17U: // DSRAV
            writeGpr(state_, rd, arithmeticShiftRight64(
                rtValue, static_cast<std::uint32_t>(rsValue) & 0x3FU));
            break;
        case 0x18U: { // MULT
            const std::int64_t lhs = signedValue32(static_cast<std::uint32_t>(rsValue));
            const std::int64_t rhs = signedValue32(static_cast<std::uint32_t>(rtValue));
            const std::uint64_t product = static_cast<std::uint64_t>(lhs * rhs);
            state_.lo.low = signExtend32(static_cast<std::uint32_t>(product));
            state_.hi.low = signExtend32(static_cast<std::uint32_t>(product >> 32U));
            break;
        }
        case 0x19U: { // MULTU
            const std::uint64_t product =
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(rsValue)) *
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(rtValue));
            state_.lo.low = signExtend32(static_cast<std::uint32_t>(product));
            state_.hi.low = signExtend32(static_cast<std::uint32_t>(product >> 32U));
            break;
        }
        case 0x1AU: { // DIV
            const std::int32_t lhs = signedValue32(static_cast<std::uint32_t>(rsValue));
            const std::int32_t rhs = signedValue32(static_cast<std::uint32_t>(rtValue));
            if (rhs == 0) {
                state_.lo.low = lhs < 0 ? 1U : 0xFFFFFFFFFFFFFFFFULL;
                state_.hi.low = signExtend32(static_cast<std::uint32_t>(lhs));
            } else if (lhs == std::numeric_limits<std::int32_t>::min() && rhs == -1) {
                state_.lo.low = signExtend32(0x80000000U);
                state_.hi.low = 0U;
            } else {
                state_.lo.low = signExtend32(static_cast<std::uint32_t>(lhs / rhs));
                state_.hi.low = signExtend32(static_cast<std::uint32_t>(lhs % rhs));
            }
            break;
        }
        case 0x1BU: { // DIVU
            const std::uint32_t lhs = static_cast<std::uint32_t>(rsValue);
            const std::uint32_t rhs = static_cast<std::uint32_t>(rtValue);
            if (rhs == 0U) {
                state_.lo.low = 0xFFFFFFFFFFFFFFFFULL;
                state_.hi.low = signExtend32(lhs);
            } else {
                state_.lo.low = signExtend32(lhs / rhs);
                state_.hi.low = signExtend32(lhs % rhs);
            }
            break;
        }
        case 0x1CU: // MADD
        case 0x1DU: { // MADDU
            const std::uint32_t lhs = static_cast<std::uint32_t>(rsValue);
            const std::uint32_t rhs = static_cast<std::uint32_t>(rtValue);
            const std::uint64_t accumulator =
                (static_cast<std::uint64_t>(wordLane(state_.hi, 0U)) << 32U) |
                wordLane(state_.lo, 0U);
            std::uint64_t product = 0U;
            if (function == 0x1CU) {
                const std::int64_t signedLhs = signedValue32(lhs);
                const std::int64_t signedRhs = signedValue32(rhs);
                product = static_cast<std::uint64_t>(signedLhs * signedRhs);
            } else {
                product = static_cast<std::uint64_t>(lhs) *
                          static_cast<std::uint64_t>(rhs);
            }
            const std::uint64_t accumulated = accumulator + product;
            const std::uint32_t lowWord = static_cast<std::uint32_t>(accumulated);
            const std::uint32_t highWord =
                static_cast<std::uint32_t>(accumulated >> 32U);
            state_.lo.low = signExtend32(lowWord);
            state_.hi.low = signExtend32(highWord);
            if (rd != 0U) {
                // SPECIAL MADD/MADDU write only the low 64-bit GPR lane.
                state_.gpr[rd].low = state_.lo.low;
            }
            break;
        }
        case 0x20U: { // ADD
            const auto sum = EeIntegerAlu::addSigned32(
                static_cast<std::uint32_t>(rsValue),
                static_cast<std::uint32_t>(rtValue));
            if (sum.overflow) {
                return raiseException(EeExceptionCode::Overflow,
                                      instructionPc, inDelaySlot, instruction);
            }
            writeGpr(state_, rd, sum.value);
            break;
        }
        case 0x21U: // ADDU
            writeGpr(state_, rd, EeIntegerAlu::addUnsigned32(
                static_cast<std::uint32_t>(rsValue),
                static_cast<std::uint32_t>(rtValue)));
            break;
        case 0x22U: { // SUB
            const auto difference = EeIntegerAlu::subtractSigned32(
                static_cast<std::uint32_t>(rsValue),
                static_cast<std::uint32_t>(rtValue));
            if (difference.overflow) {
                return raiseException(EeExceptionCode::Overflow,
                                      instructionPc, inDelaySlot, instruction);
            }
            writeGpr(state_, rd, difference.value);
            break;
        }
        case 0x23U: // SUBU
            writeGpr(state_, rd, EeIntegerAlu::subtractUnsigned32(
                static_cast<std::uint32_t>(rsValue),
                static_cast<std::uint32_t>(rtValue)));
            break;
        case 0x24U: writeGpr(state_, rd, EeIntegerAlu::bitAnd(rsValue, rtValue)); break; // AND
        case 0x25U: writeGpr(state_, rd, EeIntegerAlu::bitOr(rsValue, rtValue)); break; // OR
        case 0x26U: writeGpr(state_, rd, EeIntegerAlu::bitXor(rsValue, rtValue)); break; // XOR
        case 0x27U: writeGpr(state_, rd, EeIntegerAlu::bitNor(rsValue, rtValue)); break; // NOR
        case 0x28U: writeGpr(state_, rd, state_.sa); break; // MFSA
        case 0x29U: state_.sa = static_cast<std::uint32_t>(rsValue) & 0x0FU; break; // MTSA
        case 0x2AU: writeGpr(state_, rd, EeIntegerAlu::lessThanSigned(rsValue, rtValue)); break; // SLT
        case 0x2BU: writeGpr(state_, rd, EeIntegerAlu::lessThanUnsigned(rsValue, rtValue)); break; // SLTU
        case 0x30U: // TGE
            if (signedValue64(rsValue) >= signedValue64(rtValue))
                return raiseException(EeExceptionCode::Trap, instructionPc, inDelaySlot, instruction);
            break;
        case 0x31U: // TGEU
            if (rsValue >= rtValue)
                return raiseException(EeExceptionCode::Trap, instructionPc, inDelaySlot, instruction);
            break;
        case 0x32U: // TLT
            if (signedValue64(rsValue) < signedValue64(rtValue))
                return raiseException(EeExceptionCode::Trap, instructionPc, inDelaySlot, instruction);
            break;
        case 0x33U: // TLTU
            if (rsValue < rtValue)
                return raiseException(EeExceptionCode::Trap, instructionPc, inDelaySlot, instruction);
            break;
        case 0x34U: // TEQ
            if (rsValue == rtValue)
                return raiseException(EeExceptionCode::Trap, instructionPc, inDelaySlot, instruction);
            break;
        case 0x36U: // TNE
            if (rsValue != rtValue)
                return raiseException(EeExceptionCode::Trap, instructionPc, inDelaySlot, instruction);
            break;
        case 0x2CU: // DADD
        case 0x2DU: { // DADDU
            const auto sum = EeIntegerAlu::addSigned(rsValue, rtValue);
            if (function == 0x2CU && sum.overflow) {
                return raiseException(EeExceptionCode::Overflow,
                                      instructionPc, inDelaySlot, instruction);
            }
            writeGpr(state_, rd, sum.value);
            break;
        }
        case 0x2EU: // DSUB
        case 0x2FU: { // DSUBU
            const auto difference = EeIntegerAlu::subtractSigned(rsValue, rtValue);
            if (function == 0x2EU && difference.overflow) {
                return raiseException(EeExceptionCode::Overflow,
                                      instructionPc, inDelaySlot, instruction);
            }
            writeGpr(state_, rd, difference.value);
            break;
        }
        case 0x14U: // DSLLV
            writeGpr(state_, rd, EeIntegerAlu::shiftLeftLogicalVariable64(
                rtValue, static_cast<std::uint32_t>(rsValue)));
            break;
        case 0x16U: // DSRLV
            writeGpr(state_, rd, EeIntegerAlu::shiftRightLogicalVariable64(
                rtValue, static_cast<std::uint32_t>(rsValue)));
            break;
        case 0x17U: // DSRAV
            writeGpr(state_, rd, EeIntegerAlu::shiftRightArithmeticVariable64(
                rtValue, static_cast<std::uint32_t>(rsValue)));
            break;
        case 0x38U: // DSLL
            writeGpr(state_, rd, EeIntegerAlu::shiftLeftLogical64(rtValue, shift));
            break;
        case 0x3AU: // DSRL
            writeGpr(state_, rd, EeIntegerAlu::shiftRightLogical64(rtValue, shift));
            break;
        case 0x3BU: // DSRA
            writeGpr(state_, rd, EeIntegerAlu::shiftRightArithmetic64(rtValue, shift));
            break;
        case 0x3CU: // DSLL32
            writeGpr(state_, rd, EeIntegerAlu::shiftLeftLogical64(rtValue, shift + 32U));
            break;
        case 0x3EU: // DSRL32
            writeGpr(state_, rd, EeIntegerAlu::shiftRightLogical64(rtValue, shift + 32U));
            break;
        case 0x3FU: // DSRA32
            writeGpr(state_, rd, EeIntegerAlu::shiftRightArithmetic64(rtValue, shift + 32U));
            break;
        default:
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        break;
    }

    case 0x01U: { // REGIMM
        if (rt == 0x18U) { // MTSAB
            state_.sa = (static_cast<std::uint32_t>(rsValue) & 0x0FU) ^
                        (static_cast<std::uint32_t>(immediate) & 0x0FU);
            break;
        }
        if (rt == 0x19U) { // MTSAH
            state_.sa = ((static_cast<std::uint32_t>(rsValue) & 0x07U) ^
                         (static_cast<std::uint32_t>(immediate) & 0x07U)) << 1U;
            break;
        }
        const bool negative = signedValue64(rsValue) < 0;
        bool supported = true;
        bool taken = false;
        bool likely = false;
        bool link = false;
        bool trapInstruction = false;
        const std::uint64_t signExtendedImmediate =
            static_cast<std::uint64_t>(static_cast<std::int64_t>(immediate));
        switch (rt) {
        case 0x00U: taken = negative; break; // BLTZ
        case 0x01U: taken = !negative; break; // BGEZ
        case 0x02U: taken = negative; likely = true; break; // BLTZL
        case 0x03U: taken = !negative; likely = true; break; // BGEZL
        case 0x08U: trapInstruction = true; taken = signedValue64(rsValue) >= immediate; break; // TGEI
        case 0x09U: trapInstruction = true; taken = rsValue >= signExtendedImmediate; break; // TGEIU
        case 0x0AU: trapInstruction = true; taken = signedValue64(rsValue) < immediate; break; // TLTI
        case 0x0BU: trapInstruction = true; taken = rsValue < signExtendedImmediate; break; // TLTIU
        case 0x0CU: trapInstruction = true; taken = rsValue == signExtendedImmediate; break; // TEQI
        case 0x0EU: trapInstruction = true; taken = rsValue != signExtendedImmediate; break; // TNEI
        case 0x10U: taken = negative; link = true; break; // BLTZAL
        case 0x11U: taken = !negative; link = true; break; // BGEZAL
        case 0x12U: taken = negative; likely = true; link = true; break; // BLTZALL
        case 0x13U: taken = !negative; likely = true; link = true; break; // BGEZALL
        default: supported = false; break;
        }
        if (!supported) {
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        if (trapInstruction) {
            if (taken) {
                return raiseException(EeExceptionCode::Trap,
                                      instructionPc, inDelaySlot, instruction);
            }
            break;
        }
        if (link && taken) {
            writeGpr(state_, 31U, static_cast<std::uint64_t>(instructionPc + 8U));
        }
        return scheduleBranch(taken, likely, branchTarget(nextPc, immediate));
    }

    case 0x02U: // J
    case 0x03U: { // JAL
        if (inDelaySlot) {
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, true, instruction);
        }
        if (opcode == 0x03U) {
            writeGpr(state_, 31U, static_cast<std::uint64_t>(instructionPc + 8U));
        }
        const std::uint32_t target =
            (nextPc & 0xF0000000U) | ((instruction & 0x03FFFFFFU) << 2U);
        return scheduleBranch(true, false, target);
    }

    case 0x04U: return scheduleBranch(rsValue == rtValue, false, branchTarget(nextPc, immediate)); // BEQ
    case 0x05U: return scheduleBranch(rsValue != rtValue, false, branchTarget(nextPc, immediate)); // BNE
    case 0x06U: return scheduleBranch(signedValue64(rsValue) <= 0, false, branchTarget(nextPc, immediate)); // BLEZ
    case 0x07U: return scheduleBranch(signedValue64(rsValue) > 0, false, branchTarget(nextPc, immediate)); // BGTZ
    case 0x08U: { // ADDI
        const auto sum = EeIntegerAlu::addSigned32Immediate(
            static_cast<std::uint32_t>(rsValue),
            static_cast<std::uint16_t>(instruction));
        if (sum.overflow) {
            return raiseException(EeExceptionCode::Overflow,
                                  instructionPc, inDelaySlot, instruction);
        }
        writeGpr(state_, rt, sum.value);
        break;
    }
    case 0x09U: { // ADDIU
        writeGpr(state_, rt, EeIntegerAlu::addImmediateUnsigned32(
            static_cast<std::uint32_t>(rsValue),
            static_cast<std::uint16_t>(instruction)));
        break;
    }
    case 0x0AU: // SLTI
        writeGpr(state_, rt, EeIntegerAlu::lessThanSignedImmediate(
            rsValue, static_cast<std::uint16_t>(instruction)));
        break;
    case 0x0BU: // SLTIU
        writeGpr(state_, rt, EeIntegerAlu::lessThanUnsignedImmediate(
            rsValue, static_cast<std::uint16_t>(instruction)));
        break;
    case 0x0CU: writeGpr(state_, rt, EeIntegerAlu::andImmediate(rsValue, static_cast<std::uint16_t>(instruction))); break; // ANDI
    case 0x0DU: writeGpr(state_, rt, EeIntegerAlu::orImmediate(rsValue, static_cast<std::uint16_t>(instruction))); break; // ORI
    case 0x0EU: writeGpr(state_, rt, EeIntegerAlu::xorImmediate(rsValue, static_cast<std::uint16_t>(instruction))); break; // XORI
    case 0x0FU: writeGpr(state_, rt, EeIntegerAlu::loadUpperImmediate(static_cast<std::uint16_t>(instruction))); break; // LUI
    case 0x10U: { // COP0
        const std::uint8_t cop0Register = static_cast<std::uint8_t>(rd);
        if (rs == 0x00U) { // MFC0
            // The reference only performs reads with Rt != 0, except Count:
            // MFC0 Count must materialize its timer even when Rt is $zero.
            if (rt == 0U && cop0Register != EeCop0::Count) break;
            // The reference breakpoint/debug register (rd=24) is a no-op:
            // it neither exposes a value nor overwrites Rt.
            if (cop0Register == 24U) break;
            std::uint32_t value = cop0Register == EeCop0::PerfCnt
                ? cop0_.readPerformanceRegister(static_cast<std::uint8_t>(shift))
                : cop0_.readRegisterForCpu(cop0Register);
            if (cop0Register == EeCop0::Status) value &= 0xF0C79C1FU;
            writeGpr(state_, rt, signExtend32(value));
            break;
        }
        if (rs == 0x04U) { // MTC0
            // Writes to the reference breakpoint/debug register are ignored.
            if (cop0Register == 24U) break;
            if (cop0Register == EeCop0::PerfCnt) {
                cop0_.writePerformanceRegister(
                    static_cast<std::uint8_t>(shift),
                    static_cast<std::uint32_t>(rtValue));
            } else {
                cop0_.writeRegister(cop0Register, static_cast<std::uint32_t>(rtValue));
            }
            break;
        }
        if (rs == 0x08U) { // BC0F/T/FL/TL: EE DMAC completion condition
            if ((rt & 0x1CU) != 0U) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            const bool condition = memoryBus_.dmacUnit().cop0Condition0();
            const bool branchOnTrue = (rt & 1U) != 0U;
            const bool likely = (rt & 2U) != 0U;
            return scheduleBranch(
                shouldTakeCop0Branch(condition, branchOnTrue), likely,
                branchTarget(nextPc, immediate));
        }
        if (rs != 0x10U) {
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        switch (function) {
        case 0x01U: cop0_.tlbRead(); break; // TLBR
        case 0x02U: cop0_.tlbWriteIndexed(); break; // TLBWI
        case 0x06U: cop0_.tlbWriteRandom(); break; // TLBWR
        case 0x08U: cop0_.tlbProbe(); break; // TLBP
        case 0x38U: cop0_.setExtendedInterruptEnable(true); break; // EI
        case 0x39U: cop0_.setExtendedInterruptEnable(false); break; // DI
        case 0x18U: { // ERET
            if (inDelaySlot) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, true, instruction);
            }
            const EeEretResult result = cop0_.returnFromException();
            state_.pc = result.targetAddress;
            state_.branchPending = false;
            ++state_.instructionsExecuted;
            EeStepResult stepResult{};
            stepResult.status = EeStepStatus::Executed;
            stepResult.pcBefore = instructionPc;
            stepResult.pcAfter = state_.pc;
            stepResult.instruction = instruction;
            return stepResult;
        }
        default:
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        break;
    }

    case 0x11U: { // COP1 — R5900 single-precision FPU
        if (!coprocessor1Enabled(cop0_)) {
            return raiseException(EeExceptionCode::CoprocessorUnusable,
                                  instructionPc, inDelaySlot, instruction, 1U);
        }

        const std::uint32_t fs = rd;
        const std::uint32_t ft = rt;
        const std::uint32_t fd = shift;

        if (rs == 0x00U) { // MFC1
            writeGpr(state_, rt, signExtend32(state_.fpr[fs]));
            break;
        }
        if (rs == 0x02U) { // CFC1
            std::uint32_t value = 0U;
            if (fs == 0U) {
                value = kFpuFcr0;
            } else if (fs == 31U) {
                value = state_.fcr31 | kFpuFcr31FixedBits;
            } else {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            writeGpr(state_, rt, signExtend32(value));
            break;
        }
        if (rs == 0x04U) { // MTC1
            state_.fpr[fs] = static_cast<std::uint32_t>(rtValue);
            break;
        }
        if (rs == 0x06U) { // CTC1
            if (fs == 0U) {
                // FCR0 is the read-only implementation/revision register.
                break;
            }
            if (fs != 31U) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            state_.fcr31 = kFpuFcr31FixedBits |
                (state_.fcr31 & kFpuFcr31CauseMask) |
                (static_cast<std::uint32_t>(rtValue) & kFpuFcr31WritableMask);
            break;
        }
        if (rs == 0x08U) { // BC1F/T/FL/TL, condition code zero
            if ((rt & 0x1CU) != 0U) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            const bool condition =
                (state_.fcr31 & kFpuFcr31Condition) != 0U;
            const bool branchOnTrue = (rt & 1U) != 0U;
            const bool likely = (rt & 2U) != 0U;
            return scheduleBranch(
                condition == branchOnTrue, likely,
                branchTarget(nextPc, immediate));
        }

        if (rs == 0x10U) { // S format: all 32 FPRs contain raw EE single values
            const std::uint32_t fsBits = state_.fpr[fs];
            const std::uint32_t ftBits = state_.fpr[ft];
            const long double lhs = decodeEeSingle(fsBits);
            const long double rhs = decodeEeSingle(ftBits);
            std::uint32_t causes = 0U;
            std::uint32_t resultBits = 0U;
            bool writesFpr = true;
            bool writesAccumulator = false;

            switch (function) {
            case 0x00U: resultBits = encodeEeSingle(lhs + rhs, causes); break; // ADD.S
            case 0x01U: resultBits = encodeEeSingle(lhs - rhs, causes); break; // SUB.S
            case 0x02U: resultBits = encodeEeSingle(lhs * rhs, causes); break; // MUL.S
            case 0x03U: { // DIV.S
                const bool negative =
                    ((fsBits ^ ftBits) & kFpuSignMask) != 0U;
                if (rhs == 0.0L) {
                    causes |= lhs == 0.0L
                        ? kFpuCauseInvalid : kFpuCauseDivideByZero;
                    resultBits = signedMaximumForFpu(negative);
                } else {
                    resultBits = encodeEeSingle(lhs / rhs, causes);
                }
                break;
            }
            case 0x04U: { // SQRT.S — negative inputs produce sqrt(abs(x)) + I
                if (lhs < 0.0L) {
                    causes |= kFpuCauseInvalid;
                    resultBits = encodeEeSingle(std::sqrt(-lhs), causes);
                } else {
                    resultBits = encodeEeSingle(std::sqrt(lhs), causes);
                }
                break;
            }
            case 0x05U: resultBits = fsBits & ~kFpuSignMask; break; // ABS.S
            case 0x06U: resultBits = fsBits; break; // MOV.S
            case 0x07U: resultBits = fsBits ^ kFpuSignMask; break; // NEG.S
            case 0x16U: { // RSQRT.S = fs / sqrt(ft)
                long double denominator = rhs;
                if (denominator < 0.0L) {
                    causes |= kFpuCauseInvalid;
                    denominator = -denominator;
                }
                denominator = std::sqrt(denominator);
                if (denominator == 0.0L) {
                    causes |= lhs == 0.0L
                        ? kFpuCauseInvalid : kFpuCauseDivideByZero;
                    resultBits = signedMaximumForFpu(
                        (fsBits & kFpuSignMask) != 0U);
                } else {
                    resultBits = encodeEeSingle(lhs / denominator, causes);
                }
                break;
            }
            case 0x18U: // ADDA.S
                resultBits = encodeEeSingle(lhs + rhs, causes);
                writesFpr = false;
                writesAccumulator = true;
                break;
            case 0x19U: // SUBA.S
                resultBits = encodeEeSingle(lhs - rhs, causes);
                writesFpr = false;
                writesAccumulator = true;
                break;
            case 0x1AU: // MULA.S
                resultBits = encodeEeSingle(lhs * rhs, causes);
                writesFpr = false;
                writesAccumulator = true;
                break;
            case 0x1CU: // MADD.S = ACC + fs*ft
                resultBits = encodeEeSingle(
                    decodeEeSingle(state_.fpuAccumulator) + lhs * rhs, causes);
                break;
            case 0x1DU: // MSUB.S = ACC - fs*ft
                resultBits = encodeEeSingle(
                    decodeEeSingle(state_.fpuAccumulator) - lhs * rhs, causes);
                break;
            case 0x1EU: // MADDA.S
                resultBits = encodeEeSingle(
                    decodeEeSingle(state_.fpuAccumulator) + lhs * rhs, causes);
                writesFpr = false;
                writesAccumulator = true;
                break;
            case 0x1FU: // MSUBA.S
                resultBits = encodeEeSingle(
                    decodeEeSingle(state_.fpuAccumulator) - lhs * rhs, causes);
                writesFpr = false;
                writesAccumulator = true;
                break;
            case 0x24U: { // CVT.W.S — truncation toward zero
                const long double truncated = std::trunc(lhs);
                if (truncated > static_cast<long double>(
                                    std::numeric_limits<std::int32_t>::max())) {
                    resultBits = 0x7FFFFFFFU;
                } else if (truncated < static_cast<long double>(
                                           std::numeric_limits<std::int32_t>::min())) {
                    resultBits = 0x80000000U;
                } else {
                    resultBits = static_cast<std::uint32_t>(
                        static_cast<std::int32_t>(truncated));
                }
                break;
            }
            case 0x28U: // MAX.S
                resultBits = encodeEeSingle(std::fmax(lhs, rhs), causes);
                break;
            case 0x29U: // MIN.S
                resultBits = encodeEeSingle(std::fmin(lhs, rhs), causes);
                break;
            case 0x30U: // C.F.S
                writesFpr = false;
                state_.fcr31 &= ~kFpuFcr31Condition;
                state_.fcr31 |= kFpuFcr31FixedBits;
                break;
            case 0x32U: // C.EQ.S
            case 0x34U: // C.LT.S
            case 0x36U: { // C.LE.S
                const bool condition = function == 0x32U ? lhs == rhs :
                    (function == 0x34U ? lhs < rhs : lhs <= rhs);
                writesFpr = false;
                state_.fcr31 = (state_.fcr31 & ~kFpuFcr31Condition) |
                    (condition ? kFpuFcr31Condition : 0U) |
                    kFpuFcr31FixedBits;
                break;
            }
            default:
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }

            if (writesFpr) {
                state_.fpr[fd] = resultBits;
            }
            if (writesAccumulator) {
                state_.fpuAccumulator = resultBits;
            }
            if (function != 0x05U && function != 0x06U &&
                function != 0x07U && function != 0x30U &&
                function != 0x32U && function != 0x34U &&
                function != 0x36U) {
                recordEeFpuCauses(state_.fcr31, causes);
            }
            break;
        }

        if (rs == 0x14U && function == 0x20U) { // CVT.S.W
            const std::int32_t integer = signedValue32(state_.fpr[fs]);
            std::uint32_t causes = 0U;
            state_.fpr[fd] = encodeEeSingle(
                static_cast<long double>(integer), causes);
            recordEeFpuCauses(state_.fcr31, causes);
            break;
        }

        return raiseException(EeExceptionCode::ReservedInstruction,
                              instructionPc, inDelaySlot, instruction);
    }
    case 0x12U: { // COP2 — first VU0 macro-mode register-transfer slice.
        if (!coprocessor2Enabled(cop0_)) {
            return raiseException(EeExceptionCode::CoprocessorUnusable,
                                  instructionPc, inDelaySlot, instruction, 2U);
        }

        switch (rs) {
        case 0x01U: // QMFC2: copy a complete 128-bit VF register to a GPR.
            if (rt != 0U) {
                state_.gpr[rt] = readVu0VectorRegister(state_, rd);
            }
            break;
        case 0x02U: { // CFC2: read the VU0 integer or control register bank.
            if (rd < 16U) {
                writeGpr(state_, rt, readVu0IntegerRegister(state_, rd));
                break;
            }

            std::uint32_t value = 0U;
            if (rd == 20U) {
                // The hardware exposes only the 23-bit mantissa of the R register.
                value = state_.vu0.controlRegisters[4U] & 0x007FFFFFU;
            } else if (rd == 29U) {
                value = state_.vu0.vpuStatus;
            } else {
                value = state_.vu0.controlRegisters[rd - 16U];
            }
            writeGpr(state_, rt, signExtend32(value));
            break;
        }
        case 0x05U: // QMTC2: write a complete 128-bit GPR to a VF register.
            if (rd != 0U) {
                state_.vu0.vectorRegisters[rd] =
                    rt == 0U ? EeGpr128{} : state_.gpr[rt];
            }
            break;
        case 0x06U: { // CTC2: apply VU0 control-register write masks.
            const std::uint32_t value = static_cast<std::uint32_t>(rtValue);
            if (rd < 16U) {
                if (rd != 0U) {
                    state_.vu0.integerRegisters[rd] =
                        static_cast<std::uint16_t>(value);
                }
                break;
            }

            switch (rd) {
            case 16U: // STATUS: lower flags are read-only; sticky bits are writable.
                state_.vu0.controlRegisters[0U] =
                    (state_.vu0.controlRegisters[0U] & 0x0000003FU) |
                    (value & 0x00000FC0U);
                break;
            case 17U: // MAC flag is read-only.
            case 26U: // TPC is read-only until a VU microprogram engine exists.
            case 29U: // VPU_STAT is hardware status, not a software latch.
                break;
            case 18U: // CLIP flag.
                state_.vu0.controlRegisters[2U] = value;
                break;
            case 20U: // R: exponent is fixed to 1.0, only mantissa is writable.
                state_.vu0.controlRegisters[4U] =
                    (value & 0x007FFFFFU) | 0x3F800000U;
                break;
            case 28U: { // FBRST configuration bits and the VU0 register-reset strobe.
                state_.vu0.controlRegisters[12U] = value & 0x00000C0CU;
                if ((value & 0x00000002U) != 0U) {
                    // The reset stops VU0 and clears its low status/command byte.
                    // It does not emulate a pending microprogram or VIF0 handshake.
                    state_.vu0.vpuStatus &= ~0x000000FFU;
                    state_.vu0.controlRegisters[12U] &= ~0x000000FFU;
                }
                break;
            }
            case 31U:
                // CMSAR1 starts a VU1 microprogram; VU1 is not implemented yet.
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            default:
                // Scalar control state such as I, Q and CMSAR0 can be retained,
                // but no vector pipeline or microprogram is started here.
                state_.vu0.controlRegisters[rd - 16U] = value;
                break;
            }
            break;
        }
        case 0x08U: { // BC2F/T/FL/TL: test VU0 VPU_STAT condition bit 8.
            if ((rt & 0x1CU) != 0U) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            const bool condition = (state_.vu0.vpuStatus & (1U << 8U)) != 0U;
            const bool branchOnTrue = (rt & 1U) != 0U;
            const bool likely = (rt & 2U) != 0U;
            return scheduleBranch(
                condition == branchOnTrue, likely,
                branchTarget(nextPc, immediate));
        }
        default: {
            // COP2 rs=0x10..0x1F selects the VU0 macro-mode instruction table.
            // The five integer VI operations below do not depend on the FMAC
            // pipeline or on VU microprogram execution.
            if (rs >= 0x10U) {
                const std::uint32_t viSourceS = rd & 0x0FU;
                const std::uint32_t viSourceT = rt & 0x0FU;
                const std::uint32_t viDest = shift & 0x0FU;

                if (function >= 0x3CU) {
                    // SPECIAL2 selects its secondary opcode from SA[4:0]
                    // and the low two bits of the primary function.
                    const std::uint32_t secondaryOpcode =
                        (instruction & 0x03U) |
                        ((instruction >> 4U) & 0x7CU);
                    const std::uint32_t componentMask = rs & 0x0FU;

                    switch (secondaryOpcode) {
                    case 29U: { // VABS: clear the sign bit of selected VF components.
                        if (rt != 0U) {
                            const EeGpr128 source =
                                readVu0VectorRegister(state_, rd);
                            EeGpr128 result = state_.vu0.vectorRegisters[rt];
                            for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
                                const std::uint32_t maskBit = 1U << (3U - lane);
                                if ((componentMask & maskBit) != 0U) {
                                    setWordLane(result, lane,
                                        wordLane(source, lane) & 0x7FFFFFFFU);
                                }
                            }
                            state_.vu0.vectorRegisters[rt] = result;
                        }
                        break;
                    }
                    case 48U: { // VMOVE: copy selected VF components without arithmetic.
                        if (rt != 0U) {
                            const EeGpr128 source =
                                readVu0VectorRegister(state_, rd);
                            EeGpr128 result = state_.vu0.vectorRegisters[rt];
                            for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
                                const std::uint32_t maskBit = 1U << (3U - lane);
                                if ((componentMask & maskBit) != 0U) {
                                    setWordLane(result, lane, wordLane(source, lane));
                                }
                            }
                            state_.vu0.vectorRegisters[rt] = result;
                        }
                        break;
                    }
                    case 49U: { // VMR32: rotate source components X<-Y, Y<-Z, Z<-W, W<-X.
                        if (rt != 0U) {
                            const EeGpr128 source =
                                readVu0VectorRegister(state_, rd);
                            EeGpr128 result = state_.vu0.vectorRegisters[rt];
                            for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
                                const std::uint32_t maskBit = 1U << (3U - lane);
                                if ((componentMask & maskBit) != 0U) {
                                    const std::uint32_t sourceLane = (lane + 1U) & 3U;
                                    setWordLane(result, lane,
                                        wordLane(source, sourceLane));
                                }
                            }
                            state_.vu0.vectorRegisters[rt] = result;
                        }
                        break;
                    }
                    case 47U: // VNOP: valid vector no-op; no architectural state changes.
                        break;
                    case 60U: { // VMTIR: copy the low halfword of one VF component to VI.
                        const std::uint32_t viDestination = rt & 0x0FU;
                        const std::uint32_t sourceComponent = rs & 0x03U;
                        if (viDestination != 0U) {
                            const EeGpr128 source =
                                readVu0VectorRegister(state_, rd);
                            state_.vu0.integerRegisters[viDestination] =
                                static_cast<std::uint16_t>(
                                    wordLane(source, sourceComponent));
                        }
                        break;
                    }
                    case 61U: { // VMFIR: sign-extend VI into the selected VF components.
                        if (rt != 0U) {
                            const std::uint16_t sourceValue =
                                readVu0IntegerRegister(state_, rd);
                            const std::uint32_t extendedValue =
                                static_cast<std::uint32_t>(
                                    static_cast<std::int32_t>(
                                        signedValue16(sourceValue)));
                            EeGpr128 result = state_.vu0.vectorRegisters[rt];
                            for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
                                const std::uint32_t maskBit = 1U << (3U - lane);
                                if ((componentMask & maskBit) != 0U) {
                                    setWordLane(result, lane, extendedValue);
                                }
                            }
                            state_.vu0.vectorRegisters[rt] = result;
                        }
                        break;
                    }
                    default:
                        return raiseException(EeExceptionCode::ReservedInstruction,
                                              instructionPc, inDelaySlot, instruction);
                    }
                    break;
                }

                switch (function) {
                case 0x30U: { // VIADD: signed 16-bit addition with 16-bit wrap.
                    if (viDest != 0U) {
                        const std::uint32_t sum =
                            static_cast<std::uint32_t>(
                                readVu0IntegerRegister(state_, viSourceS)) +
                            static_cast<std::uint32_t>(
                                readVu0IntegerRegister(state_, viSourceT));
                        state_.vu0.integerRegisters[viDest] =
                            static_cast<std::uint16_t>(sum);
                    }
                    break;
                }
                case 0x31U: { // VISUB: signed 16-bit subtraction with 16-bit wrap.
                    if (viDest != 0U) {
                        const std::uint32_t difference =
                            static_cast<std::uint32_t>(
                                readVu0IntegerRegister(state_, viSourceS)) -
                            static_cast<std::uint32_t>(
                                readVu0IntegerRegister(state_, viSourceT));
                        state_.vu0.integerRegisters[viDest] =
                            static_cast<std::uint16_t>(difference);
                    }
                    break;
                }
                case 0x32U: { // VIADDI: add signed five-bit immediate to VI[Is].
                    const std::uint32_t immediateBits = shift & 0x1FU;
                    const std::int32_t immediateValue =
                        (immediateBits & 0x10U) != 0U
                            ? static_cast<std::int32_t>(immediateBits) - 32
                            : static_cast<std::int32_t>(immediateBits);
                    const std::uint32_t viDestFromRt = rt & 0x0FU;
                    if (viDestFromRt != 0U) {
                        const std::int32_t sum =
                            static_cast<std::int32_t>(
                                readVu0IntegerRegister(state_, viSourceS)) +
                            immediateValue;
                        state_.vu0.integerRegisters[viDestFromRt] =
                            static_cast<std::uint16_t>(sum);
                    }
                    break;
                }
                case 0x34U: // VIAND: 16-bit logical AND.
                    if (viDest != 0U) {
                        state_.vu0.integerRegisters[viDest] =
                            static_cast<std::uint16_t>(
                                readVu0IntegerRegister(state_, viSourceS) &
                                readVu0IntegerRegister(state_, viSourceT));
                    }
                    break;
                case 0x35U: // VIOR: 16-bit logical OR.
                    if (viDest != 0U) {
                        state_.vu0.integerRegisters[viDest] =
                            static_cast<std::uint16_t>(
                                readVu0IntegerRegister(state_, viSourceS) |
                                readVu0IntegerRegister(state_, viSourceT));
                    }
                    break;
                default:
                    return raiseException(EeExceptionCode::ReservedInstruction,
                                          instructionPc, inDelaySlot, instruction);
                }
                break;
            }

            // Scalar transfers and branches outside the implemented set remain reserved.
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        }
        break;
    }

    case 0x14U: return scheduleBranch(rsValue == rtValue, true, branchTarget(nextPc, immediate)); // BEQL
    case 0x15U: return scheduleBranch(rsValue != rtValue, true, branchTarget(nextPc, immediate)); // BNEL
    case 0x16U: return scheduleBranch(signedValue64(rsValue) <= 0, true, branchTarget(nextPc, immediate)); // BLEZL
    case 0x17U: return scheduleBranch(signedValue64(rsValue) > 0, true, branchTarget(nextPc, immediate)); // BGTZL
    case 0x1CU: { // MMI primary opcode; operation is selected by funct.
        const auto secondaryMultiplyResult = [&](std::uint64_t product) noexcept {
            const std::uint32_t lowWord = static_cast<std::uint32_t>(product);
            const std::uint32_t highWord = static_cast<std::uint32_t>(product >> 32U);
            state_.lo.high = signExtend32(lowWord);
            state_.hi.high = signExtend32(highWord);
            if (rd != 0U) writeGpr(state_, rd, state_.lo.high);
        };

        const auto secondaryDivideResult = [&](std::uint32_t quotient,
                                                std::uint32_t remainder) noexcept {
            state_.lo.high = signExtend32(quotient);
            state_.hi.high = signExtend32(remainder);
        };

        switch (function) {
        case 0x04U: { // PLZCW: count leading sign bits in the first two words.
            const EeGpr128 source = rs == 0U ? EeGpr128{} : state_.gpr[rs];
            if (rd != 0U) {
                // The hardware instruction only writes words 0 and 1; preserve
                // the destination's remaining 64 bits.
                EeGpr128 result = state_.gpr[rd];
                setWordLane(result, 0U,
                            countLeadingSignBits32(wordLane(source, 0U)));
                setWordLane(result, 1U,
                            countLeadingSignBits32(wordLane(source, 1U)));
                state_.gpr[rd] = result;
            }
            break;
        }
        case 0x30U: { // PMFHL: move selected HI/LO lanes to the GPR file.
            if (rd == 0U) {
                break;
            }
            EeGpr128 result{};
            switch (shift) {
            case 0U: // PMFHL.LW
                setWordLane(result, 0U, wordLane(state_.lo, 0U));
                setWordLane(result, 1U, wordLane(state_.hi, 0U));
                setWordLane(result, 2U, wordLane(state_.lo, 2U));
                setWordLane(result, 3U, wordLane(state_.hi, 2U));
                break;
            case 1U: // PMFHL.UW
                setWordLane(result, 0U, wordLane(state_.lo, 1U));
                setWordLane(result, 1U, wordLane(state_.hi, 1U));
                setWordLane(result, 2U, wordLane(state_.lo, 3U));
                setWordLane(result, 3U, wordLane(state_.hi, 3U));
                break;
            case 2U: { // PMFHL.SLW: saturate two signed 64-bit HI:LO pairs to signed words.
                const auto saturatePair = [](std::uint32_t low,
                                             std::uint32_t high) noexcept {
                    const std::uint64_t bits =
                        (static_cast<std::uint64_t>(high) << 32U) | low;
                    const std::int64_t value = signedValue64(bits);
                    if (value > std::numeric_limits<std::int32_t>::max()) {
                        return std::uint32_t{0x7FFFFFFFU};
                    }
                    if (value < std::numeric_limits<std::int32_t>::min()) {
                        return std::uint32_t{0x80000000U};
                    }
                    return static_cast<std::uint32_t>(
                        static_cast<std::int32_t>(value));
                };
                result.low = signExtend32(saturatePair(
                    wordLane(state_.lo, 0U), wordLane(state_.hi, 0U)));
                result.high = signExtend32(saturatePair(
                    wordLane(state_.lo, 2U), wordLane(state_.hi, 2U)));
                break;
            }
            case 3U: // PMFHL.LH
                setHalfLane(result, 0U, halfLane(state_.lo, 0U));
                setHalfLane(result, 1U, halfLane(state_.lo, 2U));
                setHalfLane(result, 2U, halfLane(state_.hi, 0U));
                setHalfLane(result, 3U, halfLane(state_.hi, 2U));
                setHalfLane(result, 4U, halfLane(state_.lo, 4U));
                setHalfLane(result, 5U, halfLane(state_.lo, 6U));
                setHalfLane(result, 6U, halfLane(state_.hi, 4U));
                setHalfLane(result, 7U, halfLane(state_.hi, 6U));
                break;
            case 4U: { // PMFHL.SH: clamp the eight signed word lanes to signed halfwords.
                const auto clampSignedWord = [](std::uint32_t word) noexcept {
                    const std::int64_t value = signedValue32(word);
                    if (value > std::numeric_limits<std::int16_t>::max()) {
                        return std::uint16_t{0x7FFFU};
                    }
                    if (value < std::numeric_limits<std::int16_t>::min()) {
                        return std::uint16_t{0x8000U};
                    }
                    return static_cast<std::uint16_t>(
                        static_cast<std::int16_t>(value));
                };
                const std::uint32_t sources[8] = {
                    wordLane(state_.lo, 0U), wordLane(state_.lo, 1U),
                    wordLane(state_.hi, 0U), wordLane(state_.hi, 1U),
                    wordLane(state_.lo, 2U), wordLane(state_.lo, 3U),
                    wordLane(state_.hi, 2U), wordLane(state_.hi, 3U)
                };
                for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
                    setHalfLane(result, lane, clampSignedWord(sources[lane]));
                }
                break;
            }
            default:
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            state_.gpr[rd] = result;
            break;
        }
        case 0x31U: { // PMTHL.LW: transfer four source words into HI/LO word lanes 0 and 2.
            if (shift == 0U) {
                const EeGpr128 source = rs == 0U ? EeGpr128{} : state_.gpr[rs];
                setWordLane(state_.lo, 0U, wordLane(source, 0U));
                setWordLane(state_.hi, 0U, wordLane(source, 1U));
                setWordLane(state_.lo, 2U, wordLane(source, 2U));
                setWordLane(state_.hi, 2U, wordLane(source, 3U));
            }
            break;
        }
        case 0x34U: // PSLLH
        case 0x36U: // PSRLH
        case 0x37U: { // PSRAH
            const EeGpr128 source = rt == 0U ? EeGpr128{} : state_.gpr[rt];
            EeGpr128 result{};
            const std::uint32_t amount = shift & 0x0FU;
            for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
                const std::uint32_t value = halfLane(source, lane);
                std::uint32_t shifted = 0U;
                if (function == 0x34U) {
                    shifted = (value << amount) & 0xFFFFU;
                } else if (function == 0x36U) {
                    shifted = value >> amount;
                } else {
                    shifted = value >> amount;
                    if (amount != 0U && (value & 0x8000U) != 0U) {
                        shifted |= 0xFFFFU << (16U - amount);
                    }
                }
                setHalfLane(result, lane, static_cast<std::uint16_t>(shifted));
            }
            if (rd != 0U) {
                state_.gpr[rd] = result;
            }
            break;
        }
        case 0x3CU: // PSLLW
        case 0x3EU: // PSRLW
        case 0x3FU: { // PSRAW
            const EeGpr128 source = rt == 0U ? EeGpr128{} : state_.gpr[rt];
            EeGpr128 result{};
            for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
                const std::uint32_t value = wordLane(source, lane);
                std::uint32_t shifted = 0U;
                if (function == 0x3CU) {
                    shifted = value << shift;
                } else if (function == 0x3EU) {
                    shifted = value >> shift;
                } else {
                    shifted = value >> shift;
                    if (shift != 0U && (value & 0x80000000U) != 0U) {
                        shifted |= 0xFFFFFFFFU << (32U - shift);
                    }
                }
                setWordLane(result, lane, shifted);
            }
            if (rd != 0U) {
                state_.gpr[rd] = result;
            }
            break;
        }
        case 0x08U: { // MMI0 subtable, indexed by SA.
            const EeGpr128 lhs = rs == 0U ? EeGpr128{} : state_.gpr[rs];
            const EeGpr128 rhs = rt == 0U ? EeGpr128{} : state_.gpr[rt];
            EeGpr128 result{};
            if (!executeMmi0WordOperation(lhs, rhs, shift, result)) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            if (rd != 0U) {
                state_.gpr[rd] = result;
            }
            break;
        }
        case 0x09U: { // MMI2 subtable
            if (shift == 8U) { // PMFHI: copy the complete 128-bit HI register.
                if (rd != 0U) {
                    state_.gpr[rd] = state_.hi;
                }
            } else if (shift == 9U) { // PMFLO: copy the complete 128-bit LO register.
                if (rd != 0U) {
                    state_.gpr[rd] = state_.lo;
                }
            } else {
                const EeGpr128 lhs = rs == 0U ? EeGpr128{} : state_.gpr[rs];
                const EeGpr128 rhs = rt == 0U ? EeGpr128{} : state_.gpr[rt];
                EeGpr128 result{};
                if (shift == 17U) { // PHMADH
                    executeMmiHalfwordPairMultiply(
                        lhs, rhs, false, false, state_.hi, state_.lo, result);
                } else if (shift == 21U) { // PHMSBH
                    executeMmiHalfwordPairMultiply(
                        lhs, rhs, true, true, state_.hi, state_.lo, result);
                } else if (shift == 16U) { // PMADDH
                    executeMmiHalfwordMultiplyAccumulate(
                        lhs, rhs, false, state_.hi, state_.lo, result);
                } else if (shift == 20U) { // PMSUBH
                    executeMmiHalfwordMultiplyAccumulate(
                        lhs, rhs, true, state_.hi, state_.lo, result);
                } else if (shift == 0U) { // PMADDW
                    executeMmiSignedWordMultiplyAccumulate(
                        lhs, rhs, false, state_.hi, state_.lo, result);
                } else if (shift == 4U) { // PMSUBW
                    executeMmiSignedWordMultiplyAccumulate(
                        lhs, rhs, true, state_.hi, state_.lo, result);
                } else if (shift == 12U) { // PMULTW
                    executeMmiWordMultiply(lhs, rhs, true, state_.hi,
                                           state_.lo, result);
                } else if (shift == 13U) { // PDIVW
                    executeMmiWordDivide(lhs, rhs, true, state_.hi, state_.lo);
                } else if (shift == 28U) { // PMULTH
                    executeMmiHalfwordMultiply(lhs, rhs, state_.hi,
                                               state_.lo, result);
                } else if (shift == 29U) { // PDIVBW
                    executeMmiWordByHalfwordDivide(lhs, rhs,
                                                   state_.hi, state_.lo);
                } else {
                    const bool handled = (shift == 2U || shift == 3U)
                        ? executeMmiVariableWordShift(lhs, rhs, shift, result)
                        : ((shift == 18U || shift == 19U)
                            ? executeMmiLogicalOperation(lhs, rhs, shift, result)
                            : executeMmi2ShuffleOperation(lhs, rhs, shift, result));
                    if (!handled) {
                        return raiseException(EeExceptionCode::ReservedInstruction,
                                              instructionPc, inDelaySlot, instruction);
                    }
                }
                if (shift != 13U && shift != 29U && rd != 0U) {
                    state_.gpr[rd] = result;
                }
            }
            break;
        }
        case 0x10U: // MFHI1
            writeGpr(state_, rd, state_.hi.high);
            break;
        case 0x11U: // MTHI1
            state_.hi.high = rsValue;
            break;
        case 0x12U: // MFLO1
            writeGpr(state_, rd, state_.lo.high);
            break;
        case 0x13U: // MTLO1
            state_.lo.high = rsValue;
            break;
        case 0x18U: { // MULT1
            const std::int64_t lhs = signedValue32(static_cast<std::uint32_t>(rsValue));
            const std::int64_t rhs = signedValue32(static_cast<std::uint32_t>(rtValue));
            secondaryMultiplyResult(static_cast<std::uint64_t>(lhs * rhs));
            break;
        }
        case 0x19U: { // MULTU1
            const std::uint64_t product =
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(rsValue)) *
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(rtValue));
            secondaryMultiplyResult(product);
            break;
        }
        case 0x1AU: { // DIV1
            const std::int32_t lhs = signedValue32(static_cast<std::uint32_t>(rsValue));
            const std::int32_t rhs = signedValue32(static_cast<std::uint32_t>(rtValue));
            if (static_cast<std::uint32_t>(lhs) == 0x80000000U &&
                static_cast<std::uint32_t>(rhs) == 0xFFFFFFFFU) {
                secondaryDivideResult(0x80000000U, 0U);
            } else if (rhs != 0) {
                secondaryDivideResult(
                    static_cast<std::uint32_t>(lhs / rhs),
                    static_cast<std::uint32_t>(lhs % rhs));
            } else {
                secondaryDivideResult(lhs < 0 ? 1U : 0xFFFFFFFFU,
                                      static_cast<std::uint32_t>(lhs));
            }
            break;
        }
        case 0x1BU: { // DIVU1
            const std::uint32_t lhs = static_cast<std::uint32_t>(rsValue);
            const std::uint32_t rhs = static_cast<std::uint32_t>(rtValue);
            if (rhs != 0U) {
                secondaryDivideResult(lhs / rhs, lhs % rhs);
            } else {
                secondaryDivideResult(0xFFFFFFFFU, lhs);
            }
            break;
        }
        case 0x20U: // MADD1
        case 0x21U: { // MADDU1
            const std::uint64_t accumulator =
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(state_.lo.high)) |
                (static_cast<std::uint64_t>(static_cast<std::uint32_t>(state_.hi.high)) << 32U);
            std::uint64_t product = 0U;
            if (function == 0x20U) {
                const std::int64_t lhs = signedValue32(static_cast<std::uint32_t>(rsValue));
                const std::int64_t rhs = signedValue32(static_cast<std::uint32_t>(rtValue));
                product = static_cast<std::uint64_t>(lhs * rhs);
            } else {
                product =
                    static_cast<std::uint64_t>(static_cast<std::uint32_t>(rsValue)) *
                    static_cast<std::uint64_t>(static_cast<std::uint32_t>(rtValue));
            }
            secondaryMultiplyResult(accumulator + product);
            break;
        }
        case 0x29U: { // MMI3 subtable
            if (shift == 8U) { // PMTHI: transfer the complete source GPR to HI.
                state_.hi = rs == 0U ? EeGpr128{} : state_.gpr[rs];
            } else if (shift == 9U) { // PMTLO: transfer the complete source GPR to LO.
                state_.lo = rs == 0U ? EeGpr128{} : state_.gpr[rs];
            } else {
                const EeGpr128 lhs = rs == 0U ? EeGpr128{} : state_.gpr[rs];
                const EeGpr128 rhs = rt == 0U ? EeGpr128{} : state_.gpr[rt];
                EeGpr128 result{};
                bool handled = false;
                if (shift == 0U) { // PMADDUW
                    executeMmiUnsignedWordMultiplyAccumulate(
                        lhs, rhs, state_.hi, state_.lo, result);
                    handled = true;
                } else if (shift == 12U) { // PMULTUW
                    executeMmiWordMultiply(lhs, rhs, false, state_.hi,
                                           state_.lo, result);
                    handled = true;
                } else if (shift == 13U) { // PDIVUW
                    executeMmiWordDivide(lhs, rhs, false, state_.hi, state_.lo);
                    handled = true;
                } else if (shift == 3U) { // PSRAVW
                    handled = executeMmiVariableWordShift(lhs, rhs, 4U, result);
                } else if (shift == 18U || shift == 19U) {
                    const std::uint32_t operation = shift == 18U ? 21U : 20U;
                    handled = executeMmiLogicalOperation(lhs, rhs, operation, result);
                } else {
                    handled = executeMmi3ShuffleOperation(lhs, rhs, shift, result);
                }
                if (!handled) {
                    return raiseException(EeExceptionCode::ReservedInstruction,
                                          instructionPc, inDelaySlot, instruction);
                }
                if (shift != 13U && rd != 0U) {
                    state_.gpr[rd] = result;
                }
            }
            break;
        }
        case 0x28U: { // MMI1 subtable
            const EeGpr128 lhs = rs == 0U ? EeGpr128{} : state_.gpr[rs];
            const EeGpr128 rhs = rt == 0U ? EeGpr128{} : state_.gpr[rt];
            EeGpr128 result{};
            bool handled = false;
            if (shift == 16U) {
                // PADDUW: four independent unsigned saturating additions.
                result = addUnsignedSaturatingWords(lhs, rhs);
                handled = true;
            } else if (shift == 18U || shift == 22U || shift == 26U) {
                handled = executeMmi1Extraction(lhs, rhs, shift, result);
            } else if (shift == 27U) { // QFSRV
                executeMmi1Qfsrv(lhs, rhs, state_.sa, result);
                handled = true;
            } else {
                handled = executeMmi1PackedOperation(lhs, rhs, shift, result);
            }
            if (!handled) {
                return raiseException(EeExceptionCode::ReservedInstruction,
                                      instructionPc, inDelaySlot, instruction);
            }
            if (rd != 0U) {
                state_.gpr[rd] = result;
            }
            break;
        }
        default:
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        break;
    }

    case 0x18U: { // DADDI
        const auto sum = EeIntegerAlu::addSignedImmediate(
            rsValue, static_cast<std::uint16_t>(instruction));
        if (sum.overflow) {
            return raiseException(EeExceptionCode::Overflow,
                                  instructionPc, inDelaySlot, instruction);
        }
        writeGpr(state_, rt, sum.value);
        break;
    }
    case 0x19U: { // DADDIU
        writeGpr(state_, rt, EeIntegerAlu::addImmediateUnsigned(
            rsValue, static_cast<std::uint16_t>(instruction)));
        break;
    }

    case 0x1AU: { // LDL
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 7U;
        std::uint64_t memoryValue = 0U;
        const auto accessResult = memoryBus_.read64(address & ~7U, memoryValue);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, (rtValue & kLdlMask[shift]) |
                              (memoryValue << kLdlShift[shift]));
        break;
    }
    case 0x1BU: { // LDR
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 7U;
        std::uint64_t memoryValue = 0U;
        const auto accessResult = memoryBus_.read64(address & ~7U, memoryValue);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, (rtValue & kLdrMask[shift]) |
                              (memoryValue >> kLdrShift[shift]));
        break;
    }
    case 0x1EU: { // LQ: quadword loads silently align down to 16 bytes.
        const std::uint32_t address = effectiveAddress(rsValue, immediate) & ~0xFU;
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        const auto accessResult = memoryBus_.read128(address, low, high);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        if (rt != 0U) {
            state_.gpr[rt].low = low;
            state_.gpr[rt].high = high;
        }
        break;
    }
    case 0x20U: { // LB
        std::uint8_t value = 0;
        const auto accessResult = memoryBus_.read8(effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, signExtend8(value));
        break;
    }
    case 0x21U: { // LH
        std::uint16_t value = 0;
        const auto accessResult = memoryBus_.read16(effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, signExtend16(value));
        break;
    }
    case 0x22U: { // LWL
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 3U;
        std::uint32_t memoryValue = 0U;
        const auto accessResult = memoryBus_.read32(address & ~3U, memoryValue);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        const std::uint32_t merged =
            (static_cast<std::uint32_t>(rtValue) & kLwlMask[shift]) |
            (memoryValue << kLwlShift[shift]);
        writeGpr(state_, rt, signExtend32(merged));
        break;
    }
    case 0x23U: { // LW
        std::uint32_t value = 0;
        const auto accessResult = memoryBus_.read32(effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, signExtend32(value));
        break;
    }
    case 0x24U: { // LBU
        std::uint8_t value = 0;
        const auto accessResult = memoryBus_.read8(effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, value);
        break;
    }
    case 0x25U: { // LHU
        std::uint16_t value = 0;
        const auto accessResult = memoryBus_.read16(effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, value);
        break;
    }
    case 0x26U: { // LWR
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 3U;
        std::uint32_t memoryValue = 0U;
        const auto accessResult = memoryBus_.read32(address & ~3U, memoryValue);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        const std::uint32_t merged =
            (static_cast<std::uint32_t>(rtValue) & kLwrMask[shift]) |
            (memoryValue >> kLwrShift[shift]);
        if (shift == 0U) {
            writeGpr(state_, rt, signExtend32(merged));
        } else if (rt != 0U) {
            state_.gpr[rt].low = (rtValue & 0xFFFFFFFF00000000ULL) | merged;
        }
        break;
    }
    case 0x27U: { // LWU
        std::uint32_t value = 0;
        const auto accessResult = memoryBus_.read32(effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, value);
        break;
    }
    case 0x31U: { // LWC1
        if (!coprocessor1Enabled(cop0_)) {
            return raiseException(EeExceptionCode::CoprocessorUnusable,
                                  instructionPc, inDelaySlot, instruction, 1U);
        }
        std::uint32_t value = 0U;
        const auto accessResult = memoryBus_.read32(
            effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) {
            return memoryFailure(accessResult, EeTlbAccess::Read);
        }
        state_.fpr[rt] = value;
        break;
    }
    case 0x36U: { // LQC2: load a quadword into a VU0 vector register.
        if (!coprocessor2Enabled(cop0_)) {
            return raiseException(EeExceptionCode::CoprocessorUnusable,
                                  instructionPc, inDelaySlot, instruction, 2U);
        }
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        const auto accessResult = memoryBus_.read128(
            effectiveAddress(rsValue, immediate), low, high);
        if (!accessResult.succeeded()) {
            return memoryFailure(accessResult, EeTlbAccess::Read);
        }
        // VF00 is hardwired; still perform the bus transaction before discarding
        // the loaded value when the destination selects register zero.
        if (rt != 0U) {
            state_.vu0.vectorRegisters[rt] = {low, high};
        }
        break;
    }
    case 0x1FU: { // SQ: quadword stores silently align down to 16 bytes.
        const std::uint32_t address = effectiveAddress(rsValue, immediate) & ~0xFU;
        const auto accessResult = memoryBus_.write128(
            address, rtValue, rt == 0U ? 0U : state_.gpr[rt].high);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Write);
        break;
    }
    case 0x28U: { // SB
        const auto accessResult = memoryBus_.write8(
            effectiveAddress(rsValue, immediate), static_cast<std::uint8_t>(rtValue));
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Write);
        break;
    }
    case 0x29U: { // SH
        const auto accessResult = memoryBus_.write16(
            effectiveAddress(rsValue, immediate), static_cast<std::uint16_t>(rtValue));
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Write);
        break;
    }
    case 0x2AU: { // SWL
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 3U;
        std::uint32_t memoryValue = 0U;
        const auto readResult = memoryBus_.read32(address & ~3U, memoryValue);
        if (!readResult.succeeded()) return memoryFailure(readResult, EeTlbAccess::Read);
        const std::uint32_t merged =
            (static_cast<std::uint32_t>(rtValue) >> kSwlShift[shift]) |
            (memoryValue & kSwlMask[shift]);
        const auto writeResult = memoryBus_.write32(address & ~3U, merged);
        if (!writeResult.succeeded()) return memoryFailure(writeResult, EeTlbAccess::Write);
        break;
    }
    case 0x2BU: { // SW
        const auto accessResult = memoryBus_.write32(
            effectiveAddress(rsValue, immediate), static_cast<std::uint32_t>(rtValue));
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Write);
        break;
    }
    case 0x39U: { // SWC1
        if (!coprocessor1Enabled(cop0_)) {
            return raiseException(EeExceptionCode::CoprocessorUnusable,
                                  instructionPc, inDelaySlot, instruction, 1U);
        }
        const auto accessResult = memoryBus_.write32(
            effectiveAddress(rsValue, immediate), state_.fpr[rt]);
        if (!accessResult.succeeded()) {
            return memoryFailure(accessResult, EeTlbAccess::Write);
        }
        break;
    }
    case 0x2CU: { // SDL
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 7U;
        std::uint64_t memoryValue = 0U;
        const auto readResult = memoryBus_.read64(address & ~7U, memoryValue);
        if (!readResult.succeeded()) return memoryFailure(readResult, EeTlbAccess::Read);
        const std::uint64_t merged =
            (rtValue >> kSdlShift[shift]) | (memoryValue & kSdlMask[shift]);
        const auto writeResult = memoryBus_.write64(address & ~7U, merged);
        if (!writeResult.succeeded()) return memoryFailure(writeResult, EeTlbAccess::Write);
        break;
    }
    case 0x2DU: { // SDR
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 7U;
        std::uint64_t memoryValue = 0U;
        const auto readResult = memoryBus_.read64(address & ~7U, memoryValue);
        if (!readResult.succeeded()) return memoryFailure(readResult, EeTlbAccess::Read);
        const std::uint64_t merged =
            (rtValue << kSdrShift[shift]) | (memoryValue & kSdrMask[shift]);
        const auto writeResult = memoryBus_.write64(address & ~7U, merged);
        if (!writeResult.succeeded()) return memoryFailure(writeResult, EeTlbAccess::Write);
        break;
    }
    case 0x2EU: { // SWR
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        const std::uint32_t shift = address & 3U;
        std::uint32_t memoryValue = 0U;
        const auto readResult = memoryBus_.read32(address & ~3U, memoryValue);
        if (!readResult.succeeded()) return memoryFailure(readResult, EeTlbAccess::Read);
        const std::uint32_t merged =
            (static_cast<std::uint32_t>(rtValue) << kSwrShift[shift]) |
            (memoryValue & kSwrMask[shift]);
        const auto writeResult = memoryBus_.write32(address & ~3U, merged);
        if (!writeResult.succeeded()) return memoryFailure(writeResult, EeTlbAccess::Write);
        break;
    }
    case 0x2FU: // CACHE (cache hierarchy is not modeled yet)
    case 0x33U: // PREF (prefetch timing is not modeled yet)
        break;
    case 0x37U: { // LD
        std::uint64_t value = 0;
        const auto accessResult = memoryBus_.read64(effectiveAddress(rsValue, immediate), value);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Read);
        writeGpr(state_, rt, value);
        break;
    }
    case 0x3EU: { // SQC2: store a VU0 vector register as one quadword.
        if (!coprocessor2Enabled(cop0_)) {
            return raiseException(EeExceptionCode::CoprocessorUnusable,
                                  instructionPc, inDelaySlot, instruction, 2U);
        }
        const EeGpr128 value = readVu0VectorRegister(state_, rt);
        const auto accessResult = memoryBus_.write128(
            effectiveAddress(rsValue, immediate), value.low, value.high);
        if (!accessResult.succeeded()) {
            return memoryFailure(accessResult, EeTlbAccess::Write);
        }
        break;
    }
    case 0x3FU: { // SD
        const auto accessResult = memoryBus_.write64(
            effectiveAddress(rsValue, immediate), rtValue);
        if (!accessResult.succeeded()) return memoryFailure(accessResult, EeTlbAccess::Write);
        break;
    }
    default:
        return raiseException(EeExceptionCode::ReservedInstruction,
                              instructionPc, inDelaySlot, instruction);
    }

    if (controlTransfer) {
        if (inDelaySlot) {
            return raiseException(EeExceptionCode::ReservedInstruction,
                                  instructionPc, true, instruction);
        }
        state_.branchPending = true;
        state_.branchTarget = controlTarget;
        state_.pc = nextPc;
        ++state_.instructionsExecuted;
        EeStepResult result{};
        result.status = EeStepStatus::Executed;
        result.pcBefore = instructionPc;
        result.pcAfter = state_.pc;
        result.instruction = instruction;
        return result;
    }

    return finish();
}

} // namespace droidsx2::core::ps2
