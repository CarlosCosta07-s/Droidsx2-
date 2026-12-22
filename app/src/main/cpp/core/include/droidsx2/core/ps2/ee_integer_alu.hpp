#pragma once
#include <cstdint>
namespace droidsx2::core::ps2 {
class EeIntegerAlu final {
public:
    static constexpr std::uint64_t addUnsigned(std::uint64_t lhs,std::uint64_t rhs) noexcept { return lhs+rhs; }
    static constexpr std::uint64_t subtractUnsigned(std::uint64_t lhs,std::uint64_t rhs) noexcept { return lhs-rhs; }
    static constexpr std::uint64_t bitAnd(std::uint64_t lhs,std::uint64_t rhs) noexcept { return lhs&rhs; }
    static constexpr std::uint64_t bitOr(std::uint64_t lhs,std::uint64_t rhs) noexcept { return lhs|rhs; }
    static constexpr std::uint64_t bitXor(std::uint64_t lhs,std::uint64_t rhs) noexcept { return lhs^rhs; }
    static constexpr std::uint64_t bitNor(std::uint64_t lhs,std::uint64_t rhs) noexcept { return ~(lhs|rhs); }
    static constexpr std::uint64_t addImmediateUnsigned(std::uint64_t lhs,std::uint16_t immediate) noexcept {
        const std::uint64_t extended=(immediate&0x8000U)!=0U?(0xFFFFFFFFFFFF0000ULL|immediate):static_cast<std::uint64_t>(immediate);
        return lhs+extended;
    }
    static constexpr std::uint64_t andImmediate(std::uint64_t lhs,std::uint16_t immediate) noexcept { return lhs&static_cast<std::uint64_t>(immediate); }
    static constexpr std::uint64_t orImmediate(std::uint64_t lhs,std::uint16_t immediate) noexcept { return lhs|static_cast<std::uint64_t>(immediate); }
    static constexpr std::uint64_t xorImmediate(std::uint64_t lhs,std::uint16_t immediate) noexcept { return lhs^static_cast<std::uint64_t>(immediate); }
    static constexpr std::uint64_t loadUpperImmediate(std::uint16_t immediate) noexcept {
        const std::uint32_t shifted=static_cast<std::uint32_t>(immediate)<<16U;
        return (shifted&0x80000000U)!=0U?(0xFFFFFFFF00000000ULL|shifted):static_cast<std::uint64_t>(shifted);
    }
};
} // namespace droidsx2::core::ps2
