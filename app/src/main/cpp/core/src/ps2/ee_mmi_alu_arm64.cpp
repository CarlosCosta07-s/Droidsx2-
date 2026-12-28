#include "droidsx2/core/ps2/ee_mmi_alu_arm64.hpp"

#if defined(__aarch64__)
#include <arm_neon.h>

namespace droidsx2::core::ps2 {
namespace {
uint32x4_t packWordLanes(const EeGpr128& value) noexcept {
    const uint64x2_t packed = vcombine_u64(vcreate_u64(value.low), vcreate_u64(value.high));
    return vreinterpretq_u32_u64(packed);
}
EeGpr128 unpackWordLanes(uint32x4_t lanes) noexcept {
    const uint64x2_t packed = vreinterpretq_u64_u32(lanes);
    return {vgetq_lane_u64(packed, 0), vgetq_lane_u64(packed, 1)};
}
uint16x8_t packHalfLanes(const EeGpr128& value) noexcept {
    const uint64x2_t packed = vcombine_u64(vcreate_u64(value.low), vcreate_u64(value.high));
    return vreinterpretq_u16_u64(packed);
}
EeGpr128 unpackHalfLanes(uint16x8_t lanes) noexcept {
    const uint64x2_t packed = vreinterpretq_u64_u16(lanes);
    return {vgetq_lane_u64(packed, 0), vgetq_lane_u64(packed, 1)};
}
uint8x16_t packByteLanes(const EeGpr128& value) noexcept {
    const uint64x2_t packed = vcombine_u64(vcreate_u64(value.low), vcreate_u64(value.high));
    return vreinterpretq_u8_u64(packed);
}
EeGpr128 unpackByteLanes(uint8x16_t lanes) noexcept {
    const uint64x2_t packed = vreinterpretq_u64_u8(lanes);
    return {vgetq_lane_u64(packed, 0), vgetq_lane_u64(packed, 1)};
}
} // namespace

bool EeMmiAluArm64::executeMmi0Packed(const EeGpr128& lhs, const EeGpr128& rhs,
                                      std::uint32_t subOpcode, EeGpr128& result) noexcept {
    const uint32x4_t left = packWordLanes(lhs), right = packWordLanes(rhs);
    const int32x4_t signedLeft = vreinterpretq_s32_u32(left);
    const int32x4_t signedRight = vreinterpretq_s32_u32(right);
    const uint16x8_t leftHalf = packHalfLanes(lhs), rightHalf = packHalfLanes(rhs);
    const int16x8_t signedLeftHalf = vreinterpretq_s16_u16(leftHalf);
    const int16x8_t signedRightHalf = vreinterpretq_s16_u16(rightHalf);
    const uint8x16_t leftByte = packByteLanes(lhs), rightByte = packByteLanes(rhs);
    const int8x16_t signedLeftByte = vreinterpretq_s8_u8(leftByte);
    const int8x16_t signedRightByte = vreinterpretq_s8_u8(rightByte);
    switch (subOpcode) {
    case 4U: result = unpackHalfLanes(vaddq_u16(leftHalf, rightHalf)); return true; // PADDH
    case 5U: result = unpackHalfLanes(vsubq_u16(leftHalf, rightHalf)); return true; // PSUBH
    case 6U: result = unpackHalfLanes(vreinterpretq_u16_s16(vcgtq_s16(signedLeftHalf, signedRightHalf))); return true; // PCGTH
    case 7U: result = unpackHalfLanes(vreinterpretq_u16_s16(vmaxq_s16(signedLeftHalf, signedRightHalf))); return true; // PMAXH
    case 8U: result = unpackByteLanes(vaddq_u8(leftByte, rightByte)); return true; // PADDB
    case 9U: result = unpackByteLanes(vsubq_u8(leftByte, rightByte)); return true; // PSUBB
    case 10U: result = unpackByteLanes(vreinterpretq_u8_s8(vcgtq_s8(signedLeftByte, signedRightByte))); return true; // PCGTB
    case 0U: result = unpackWordLanes(vaddq_u32(left, right)); return true; // PADDW
    case 1U: result = unpackWordLanes(vsubq_u32(left, right)); return true; // PSUBW
    case 2U: result = unpackWordLanes(vreinterpretq_u32_s32(vcgtq_s32(signedLeft, signedRight))); return true; // PCGTW
    case 3U: result = unpackWordLanes(vreinterpretq_u32_s32(vmaxq_s32(signedLeft, signedRight))); return true; // PMAXW
    case 16U: result = unpackWordLanes(vreinterpretq_u32_s32(vqaddq_s32(signedLeft, signedRight))); return true; // PADDSW
    case 17U: result = unpackWordLanes(vreinterpretq_u32_s32(vqsubq_s32(signedLeft, signedRight))); return true; // PSUBSW
    case 20U: result = unpackHalfLanes(vreinterpretq_u16_s16(vqaddq_s16(signedLeftHalf, signedRightHalf))); return true; // PADDSH
    case 21U: result = unpackHalfLanes(vreinterpretq_u16_s16(vqsubq_s16(signedLeftHalf, signedRightHalf))); return true; // PSUBSH
    case 24U: result = unpackByteLanes(vreinterpretq_u8_s8(vqaddq_s8(signedLeftByte, signedRightByte))); return true; // PADDSB
    case 25U: result = unpackByteLanes(vreinterpretq_u8_s8(vqsubq_s8(signedLeftByte, signedRightByte))); return true; // PSUBSB
    default: return false;
    }
}

bool EeMmiAluArm64::executeMmi1Packed(const EeGpr128& lhs, const EeGpr128& rhs,
                                      std::uint32_t subOpcode, EeGpr128& result) noexcept {
    const uint32x4_t left = packWordLanes(lhs), right = packWordLanes(rhs);
    const int32x4_t signedLeft = vreinterpretq_s32_u32(left);
    const int32x4_t signedRight = vreinterpretq_s32_u32(right);
    const uint16x8_t leftHalf = packHalfLanes(lhs), rightHalf = packHalfLanes(rhs);
    const int16x8_t signedLeftHalf = vreinterpretq_s16_u16(leftHalf);
    const int16x8_t signedRightHalf = vreinterpretq_s16_u16(rightHalf);
    const uint8x16_t leftByte = packByteLanes(lhs), rightByte = packByteLanes(rhs);
    switch (subOpcode) {
    case 1U: result = unpackWordLanes(vreinterpretq_u32_s32(vqabsq_s32(vreinterpretq_s32_u32(right)))); return true; // PABSW
    case 2U: result = unpackWordLanes(vceqq_u32(left, right)); return true; // PCEQW
    case 3U: result = unpackWordLanes(vreinterpretq_u32_s32(vminq_s32(signedLeft, signedRight))); return true; // PMINW
    case 4U: result = unpackHalfLanes(vcombine_u16(vsub_u16(vget_low_u16(leftHalf), vget_low_u16(rightHalf)), vadd_u16(vget_high_u16(leftHalf), vget_high_u16(rightHalf)))); return true; // PADSBH
    case 5U: result = unpackHalfLanes(vreinterpretq_u16_s16(vqabsq_s16(vreinterpretq_s16_u16(rightHalf)))); return true; // PABSH
    case 6U: result = unpackHalfLanes(vceqq_u16(leftHalf, rightHalf)); return true; // PCEQH
    case 7U: result = unpackHalfLanes(vreinterpretq_u16_s16(vminq_s16(signedLeftHalf, signedRightHalf))); return true; // PMINH
    case 10U: result = unpackByteLanes(vceqq_u8(leftByte, rightByte)); return true; // PCEQB
    case 17U: result = unpackWordLanes(vqsubq_u32(left, right)); return true; // PSUBUW
    case 20U: result = unpackHalfLanes(vqaddq_u16(leftHalf, rightHalf)); return true; // PADDUH
    case 21U: result = unpackHalfLanes(vqsubq_u16(leftHalf, rightHalf)); return true; // PSUBUH
    case 24U: result = unpackByteLanes(vqaddq_u8(leftByte, rightByte)); return true; // PADDUB
    case 25U: result = unpackByteLanes(vqsubq_u8(leftByte, rightByte)); return true; // PSUBUB
    default: return false;
    }
}

bool EeMmiAluArm64::executeLogical(const EeGpr128& lhs, const EeGpr128& rhs,
                                   std::uint32_t operation, EeGpr128& result) noexcept {
    const uint64x2_t left = vcombine_u64(vcreate_u64(lhs.low), vcreate_u64(lhs.high));
    const uint64x2_t right = vcombine_u64(vcreate_u64(rhs.low), vcreate_u64(rhs.high));
    uint64x2_t output{};
    switch (operation) {
    case 18U: output = vandq_u64(left, right); break; // PAND
    case 19U: output = veorq_u64(left, right); break; // PXOR
    case 20U: output = veorq_u64(vorrq_u64(left, right), vdupq_n_u64(~std::uint64_t{0})); break; // PNOR
    case 21U: output = vorrq_u64(left, right); break; // POR
    default: return false;
    }
    result.low = vgetq_lane_u64(output, 0);
    result.high = vgetq_lane_u64(output, 1);
    return true;
}

EeGpr128 EeMmiAluArm64::addUnsignedSaturatingWords(const EeGpr128& lhs,
                                                    const EeGpr128& rhs) noexcept {
    const uint64x2_t lhsPacked = vcombine_u64(vcreate_u64(lhs.low), vcreate_u64(lhs.high));
    const uint64x2_t rhsPacked = vcombine_u64(vcreate_u64(rhs.low), vcreate_u64(rhs.high));
    const uint32x4_t sum = vqaddq_u32(vreinterpretq_u32_u64(lhsPacked), vreinterpretq_u32_u64(rhsPacked));
    const uint64x2_t packedResult = vreinterpretq_u64_u32(sum);
    return {vgetq_lane_u64(packedResult, 0), vgetq_lane_u64(packedResult, 1)};
}

} // namespace droidsx2::core::ps2
#endif
