#include "droidsx2/core/ps2/ee_mmi_alu.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {
int failures = 0;

void check(bool ok, const char* message) {
    if (!ok) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

std::uint32_t referencePlzcw(std::uint32_t value) {
    const std::uint32_t sign = value >> 31U;
    std::uint32_t count = 0U;
    for (int bit = 30; bit >= 0; --bit) {
        if (((value >> static_cast<unsigned int>(bit)) & 1U) != sign) break;
        ++count;
    }
    return count;
}

void leadingSignWordOperation() {
    using droidsx2::core::ps2::EeMmiAlu;
    constexpr std::uint32_t probes[] = {
        0x00000000U, 0x00000001U, 0x00000002U, 0x3FFFFFFFU,
        0x40000000U, 0x7FFFFFFFU, 0x80000000U, 0x80000001U,
        0xBFFFFFFFU, 0xC0000000U, 0xFFFFFFFEU, 0xFFFFFFFFU,
        0xAAAAAAAAU, 0x55555555U
    };

    bool matches = true;
    for (const auto value : probes) {
        matches &= EeMmiAlu::countLeadingSignBitsMinusOne(value) ==
            referencePlzcw(value);
    }
    for (unsigned int bit = 0U; bit < 32U; ++bit) {
        const std::uint32_t value = 1U << bit;
        matches &= EeMmiAlu::countLeadingSignBitsMinusOne(value) ==
            referencePlzcw(value);
        matches &= EeMmiAlu::countLeadingSignBitsMinusOne(~value) ==
            referencePlzcw(~value);
    }

    // Deterministic pseudo-random sweep catches mixed leading-bit patterns.
    std::uint32_t state = 0xC001D00DU;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 1664525U + 1013904223U;
        matches &= EeMmiAlu::countLeadingSignBitsMinusOne(state) ==
            referencePlzcw(state);
    }
    check(matches, "PLZCW matches the sign-run reference for edge, one-hot and 65,536 deterministic words");
}

std::uint64_t referenceHalfwordShuffle(
    std::uint64_t value, unsigned int lane0, unsigned int lane1,
    unsigned int lane2, unsigned int lane3) {
    const unsigned int sourceLanes[] = {lane0, lane1, lane2, lane3};
    std::uint64_t result = 0U;
    for (unsigned int outputLane = 0U; outputLane < 4U; ++outputLane) {
        const std::uint64_t lane =
            (value >> (sourceLanes[outputLane] * 16U)) & 0xFFFFULL;
        result |= lane << (outputLane * 16U);
    }
    return result;
}

using MmiQwordPair = droidsx2::core::ps2::EeMmiAlu::QwordPair;

std::uint32_t qwordPairWord(const MmiQwordPair& value, unsigned int index) {
    switch (index) {
    case 0U: return static_cast<std::uint32_t>(value.low);
    case 1U: return static_cast<std::uint32_t>(value.low >> 32U);
    case 2U: return static_cast<std::uint32_t>(value.high);
    default: return static_cast<std::uint32_t>(value.high >> 32U);
    }
}

MmiQwordPair referenceWordPermutation(
    const MmiQwordPair& input,
    const std::array<unsigned int, 4U>& order) {
    const std::uint64_t word0 = qwordPairWord(input, order[0]);
    const std::uint64_t word1 = qwordPairWord(input, order[1]);
    const std::uint64_t word2 = qwordPairWord(input, order[2]);
    const std::uint64_t word3 = qwordPairWord(input, order[3]);
    return {
        word0 | (word1 << 32U),
        word2 | (word3 << 32U)
    };
}

std::uint64_t referenceReverseHalfwords64(std::uint64_t input) {
    std::uint64_t result = 0U;
    for (unsigned int lane = 0U; lane < 4U; ++lane) {
        const std::uint64_t value = (input >> (lane * 16U)) & 0xFFFFULL;
        result |= value << ((3U - lane) * 16U);
    }
    return result;
}

std::uint64_t referenceRepeatFirstHalfword(std::uint64_t input) {
    const std::uint64_t lane = input & 0xFFFFULL;
    return lane | (lane << 16U) | (lane << 32U) | (lane << 48U);
}

void extendedPermutationOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    constexpr std::array<MmiQwordPair, 8U> probes{{
        {0x0000000000000000ULL, 0x0000000000000000ULL},
        {0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL},
        {0x0001000200030004ULL, 0x0005000600070008ULL},
        {0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL},
        {0xAAAAAAAAAAAAAAAAULL, 0x5555555555555555ULL},
        {0x800000007FFFFFFFULL, 0x00000001FFFFFFFFULL},
        {0xFFFF00000000FFFFULL, 0x0000FFFF0000FFFFULL},
        {0xDEADBEEFCAFEBABEULL, 0x1020304050607080ULL}
    }};
    constexpr std::array<unsigned int, 4U> pexcwOrder{{0U, 2U, 1U, 3U}};
    constexpr std::array<unsigned int, 4U> pexewOrder{{2U, 1U, 0U, 3U}};
    constexpr std::array<unsigned int, 4U> prot3wOrder{{1U, 2U, 0U, 3U}};

    bool matches = true;
    const auto checkInput = [&](const MmiQwordPair& input) {
        const auto reversed = EeMmiAlu::reverseHalfwords128(input.low, input.high);
        matches &= reversed.low == referenceReverseHalfwords64(input.low);
        matches &= reversed.high == referenceReverseHalfwords64(input.high);

        const auto copied = EeMmiAlu::repeatFirstHalfword128(input.low, input.high);
        matches &= copied.low == referenceRepeatFirstHalfword(input.low);
        matches &= copied.high == referenceRepeatFirstHalfword(input.high);

        const auto pexcw = EeMmiAlu::exchangeMiddleWords128(input.low, input.high);
        const auto pexew = EeMmiAlu::exchangeOuterWords128(input.low, input.high);
        const auto prot3w = EeMmiAlu::rotateThreeWords128(input.low, input.high);
        const auto expectedPexcw = referenceWordPermutation(input, pexcwOrder);
        const auto expectedPexew = referenceWordPermutation(input, pexewOrder);
        const auto expectedProt3w = referenceWordPermutation(input, prot3wOrder);
        matches &= pexcw.low == expectedPexcw.low && pexcw.high == expectedPexcw.high;
        matches &= pexew.low == expectedPexew.low && pexew.high == expectedPexew.high;
        matches &= prot3w.low == expectedProt3w.low && prot3w.high == expectedProt3w.high;
    };

    for (const auto& value : probes) checkInput(value);

    // Every bit position is tested in both source qwords.
    for (unsigned int bit = 0U; bit < 128U; ++bit) {
        MmiQwordPair value{};
        if (bit < 64U) value.low = 1ULL << bit;
        else value.high = 1ULL << (bit - 64U);
        checkInput(value);
    }

    // Deterministic sweep compares all five operations against independent references.
    std::uint64_t state = 0xA0761D6478BD642FULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t low = state;
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t high = state;
        checkInput({low, high});
    }
    check(matches, "PREVH/PCPYH/PEXCW/PEXEW/PROT3W match independent 128-bit lane references");
}

void halfwordShuffleOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    constexpr std::uint64_t probes[] = {
        0x0000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL,
        0x0001000200030004ULL, 0xFFF080007FFF0001ULL,
        0xAAAAAAAAAAAAAAAAULL, 0x5555555555555555ULL,
        0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL
    };

    bool matches = true;
    for (const auto value : probes) {
        matches &= EeMmiAlu::exchangeMiddleHalfwords64(value) ==
            referenceHalfwordShuffle(value, 0U, 2U, 1U, 3U);
        matches &= EeMmiAlu::exchangeOuterHalfwords64(value) ==
            referenceHalfwordShuffle(value, 2U, 1U, 0U, 3U);
    }

    // Every halfword lane is tested independently, including every bit position.
    for (unsigned int lane = 0U; lane < 4U; ++lane) {
        for (unsigned int bit = 0U; bit < 16U; ++bit) {
            const std::uint64_t value = 1ULL << (lane * 16U + bit);
            matches &= EeMmiAlu::exchangeMiddleHalfwords64(value) ==
                referenceHalfwordShuffle(value, 0U, 2U, 1U, 3U);
            matches &= EeMmiAlu::exchangeOuterHalfwords64(value) ==
                referenceHalfwordShuffle(value, 2U, 1U, 0U, 3U);
        }
    }

    std::uint64_t state = 0xD1B54A32D192ED03ULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        matches &= EeMmiAlu::exchangeMiddleHalfwords64(state) ==
            referenceHalfwordShuffle(state, 0U, 2U, 1U, 3U);
        matches &= EeMmiAlu::exchangeOuterHalfwords64(state) ==
            referenceHalfwordShuffle(state, 2U, 1U, 0U, 3U);
    }
    check(matches, "PEXCH/PEXEH match independent halfword-lane reference for edge, single-bit and 65,536 deterministic qwords");
}

void bitwiseOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    constexpr std::uint64_t probes[] = {
        0x0000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL,
        0xAAAAAAAAAAAAAAAAULL, 0x5555555555555555ULL,
        0xFFFFFFFF00000000ULL, 0x00000000FFFFFFFFULL,
        0x8000000000000000ULL, 0x0000000000000001ULL,
        0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL
    };

    bool matches = true;
    for (const auto lhs : probes) {
        for (const auto rhs : probes) {
            matches &= EeMmiAlu::bitwiseAnd64(lhs, rhs) == (lhs & rhs);
            matches &= EeMmiAlu::bitwiseOr64(lhs, rhs) == (lhs | rhs);
            matches &= EeMmiAlu::bitwiseXor64(lhs, rhs) == (lhs ^ rhs);
            matches &= EeMmiAlu::bitwiseNor64(lhs, rhs) == ~(lhs | rhs);
        }
    }

    // Deterministic 64-bit input sweep validates both halves of each GPR lane.
    std::uint64_t state = 0x9E3779B97F4A7C15ULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t lhs = state;
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t rhs = state;
        matches &= EeMmiAlu::bitwiseAnd64(lhs, rhs) == (lhs & rhs);
        matches &= EeMmiAlu::bitwiseOr64(lhs, rhs) == (lhs | rhs);
        matches &= EeMmiAlu::bitwiseXor64(lhs, rhs) == (lhs ^ rhs);
        matches &= EeMmiAlu::bitwiseNor64(lhs, rhs) == ~(lhs | rhs);
    }
    check(matches, "PAND/POR/PXOR/PNOR match bitwise reference over edge patterns and 65,536 deterministic qword pairs");
}

void equalityOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    constexpr std::uint32_t probes[] = {
        0x00000000U, 0x00000001U, 0x7FFFFFFFU, 0x80000000U,
        0xFFFFFFFFU, 0xAAAAAAAAU, 0x55555555U, 0x01234567U,
        0x89ABCDEFU
    };

    bool matches = true;
    for (const auto lhs : probes) {
        for (const auto rhs : probes) {
            const std::uint32_t expected = lhs == rhs ? 0xFFFFFFFFU : 0U;
            matches &= EeMmiAlu::equalWordMask(lhs, rhs) == expected;
        }
    }

    // Independent deterministic pair sweep covers equal and unequal word lanes.
    std::uint32_t state = 0x6D2B79F5U;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 1664525U + 1013904223U;
        const std::uint32_t lhs = state;
        state = state * 1664525U + 1013904223U;
        const std::uint32_t rhs = state;
        const std::uint32_t expected = lhs == rhs ? 0xFFFFFFFFU : 0U;
        matches &= EeMmiAlu::equalWordMask(lhs, rhs) == expected;
    }
    check(matches, "PCEQW returns full-lane masks matching independent equality for edge and 65,536 deterministic word pairs");
}

void wordOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    check(EeMmiAlu::equalWordMask(0xFFFFFFFFU, 0xFFFFFFFFU) == 0xFFFFFFFFU,
          "PCEQW returns an all-ones mask for equal words");
    check(EeMmiAlu::equalWordMask(0xFFFFFFFFU, 0U) == 0U,
          "PCEQW returns zero for unequal words");
    check(EeMmiAlu::addSaturatingUnsignedWord(0xFFFFFFFFU, 1U) ==
              0xFFFFFFFFU,
          "PADDUW clamps unsigned overflow");
    check(EeMmiAlu::addSaturatingUnsignedWord(0xFFFFFFFEU, 1U) ==
              0xFFFFFFFFU,
          "PADDUW reaches the exact unsigned maximum");
    check(EeMmiAlu::subtractSaturatingUnsignedWord(0U, 1U) == 0U,
          "PSUBUW clamps unsigned underflow");
    check(EeMmiAlu::subtractSaturatingUnsignedWord(0xFFFFFFFFU, 1U) ==
              0xFFFFFFFEU,
          "PSUBUW subtracts without underflow");
    check(EeMmiAlu::absoluteSaturatingWord(0x80000000U) == 0x7FFFFFFFU,
          "PABSW clamps signed minimum");
    check(EeMmiAlu::absoluteSaturatingWord(0xFFFFFFFFU) == 1U,
          "PABSW computes absolute value for negative one");
    check(EeMmiAlu::absoluteSaturatingWord(0x7FFFFFFFU) == 0x7FFFFFFFU,
          "PABSW preserves positive maximum");
    check(EeMmiAlu::addWord(0xFFFFFFFFU, 1U) == 0U,
          "PADDW wraps each 32-bit lane independently");
    check(EeMmiAlu::subtractWord(0U, 1U) == 0xFFFFFFFFU,
          "PSUBW wraps each 32-bit lane independently");
    check(EeMmiAlu::greaterThanSignedWord(0U, 0xFFFFFFFFU),
          "PCGTW treats zero as greater than negative one");
    check(!EeMmiAlu::greaterThanSignedWord(0x80000000U, 0x7FFFFFFFU),
          "PCGTW orders signed minimum below signed maximum");
    check(EeMmiAlu::maxSignedWord(0xFFFFFFFFU, 1U) == 1U,
          "PMAXW selects the signed maximum");
    check(EeMmiAlu::maxSignedWord(7U, 7U) == 7U,
          "PMAXW preserves equal lane values");
    check(EeMmiAlu::minSignedWord(0xFFFFFFFFU, 1U) == 0xFFFFFFFFU,
          "PMINW selects negative one over positive one");
    check(EeMmiAlu::minSignedWord(0x80000000U, 0x7FFFFFFFU) == 0x80000000U,
          "PMINW selects signed minimum at the word boundary");
    check(EeMmiAlu::minSignedWord(0x12345678U, 0x12345678U) == 0x12345678U,
          "PMINW preserves equal lanes");

    check(EeMmiAlu::addSaturatingSignedWord(0x7FFFFFFFU, 1U) == 0x7FFFFFFFU,
          "PADDSW clamps positive overflow to signed maximum");
    check(EeMmiAlu::addSaturatingSignedWord(0x80000000U, 0xFFFFFFFFU) ==
              0x80000000U,
          "PADDSW clamps negative overflow to signed minimum");
    check(EeMmiAlu::addSaturatingSignedWord(0x7FFFFFFEU, 1U) == 0x7FFFFFFFU,
          "PADDSW accepts the exact signed maximum boundary");
    check(EeMmiAlu::subtractSaturatingSignedWord(0x80000000U, 1U) ==
              0x80000000U,
          "PSUBSW clamps negative overflow to signed minimum");
    check(EeMmiAlu::subtractSaturatingSignedWord(0x7FFFFFFFU, 0xFFFFFFFFU) ==
              0x7FFFFFFFU,
          "PSUBSW clamps positive overflow to signed maximum");
    check(EeMmiAlu::subtractSaturatingSignedWord(0x80000000U, 0U) ==
              0x80000000U,
          "PSUBSW preserves the exact signed minimum boundary");
}

void byteOperations() {
    using droidsx2::core::ps2::EeMmiAlu;

    bool wrappingAddMatches = true;
    bool wrappingSubtractMatches = true;
    bool signedCompareMatches = true;
    bool equalMaskMatches = true;
    bool signedAddSaturationMatches = true;
    bool signedSubtractSaturationMatches = true;
    bool unsignedAddSaturationMatches = true;
    bool unsignedSubtractSaturationMatches = true;

    for (unsigned int lhs = 0U; lhs <= 0xFFU; ++lhs) {
        for (unsigned int rhs = 0U; rhs <= 0xFFU; ++rhs) {
            const auto a = static_cast<std::uint8_t>(lhs);
            const auto b = static_cast<std::uint8_t>(rhs);
            const int signedA = lhs >= 0x80U
                ? static_cast<int>(lhs) - 0x100 : static_cast<int>(lhs);
            const int signedB = rhs >= 0x80U
                ? static_cast<int>(rhs) - 0x100 : static_cast<int>(rhs);

            const auto expectedAdd = static_cast<std::uint8_t>(lhs + rhs);
            const auto expectedSubtract = static_cast<std::uint8_t>(
                static_cast<int>(lhs) - static_cast<int>(rhs));
            const auto expectedSignedAdd = static_cast<std::uint8_t>(
                signedA + signedB < -128 ? -128 :
                (signedA + signedB > 127 ? 127 : signedA + signedB));
            const auto expectedSignedSubtract = static_cast<std::uint8_t>(
                signedA - signedB < -128 ? -128 :
                (signedA - signedB > 127 ? 127 : signedA - signedB));
            const auto expectedUnsignedAdd = static_cast<std::uint8_t>(
                lhs + rhs > 0xFFU ? 0xFFU : lhs + rhs);
            const auto expectedUnsignedSubtract = static_cast<std::uint8_t>(
                lhs > rhs ? lhs - rhs : 0U);

            wrappingAddMatches &= EeMmiAlu::addByte(a, b) == expectedAdd;
            wrappingSubtractMatches &=
                EeMmiAlu::subtractByte(a, b) == expectedSubtract;
            signedCompareMatches &=
                EeMmiAlu::greaterThanSignedByte(a, b) == (signedA > signedB);
            equalMaskMatches &=
                EeMmiAlu::equalByteMask(a, b) == (lhs == rhs ? 0xFFU : 0U);
            signedAddSaturationMatches &=
                EeMmiAlu::addSaturatingSignedByte(a, b) == expectedSignedAdd;
            signedSubtractSaturationMatches &=
                EeMmiAlu::subtractSaturatingSignedByte(a, b) ==
                    expectedSignedSubtract;
            unsignedAddSaturationMatches &=
                EeMmiAlu::addSaturatingUnsignedByte(a, b) == expectedUnsignedAdd;
            unsignedSubtractSaturationMatches &=
                EeMmiAlu::subtractSaturatingUnsignedByte(a, b) ==
                    expectedUnsignedSubtract;
        }
    }

    check(wrappingAddMatches, "PADDB wraps every byte lane");
    check(wrappingSubtractMatches, "PSUBB wraps every byte lane");
    check(signedCompareMatches, "PCGTB compares every signed-byte pair");
    check(equalMaskMatches, "PCEQB returns FF for equal bytes and zero otherwise");
    check(signedAddSaturationMatches, "PADDSB saturates every signed-byte pair");
    check(signedSubtractSaturationMatches, "PSUBSB saturates every signed-byte pair");
    check(unsignedAddSaturationMatches, "PADDUB saturates every unsigned-byte pair");
    check(unsignedSubtractSaturationMatches, "PSUBUB saturates every unsigned-byte pair");
}

void halfwordOperations() {
    using droidsx2::core::ps2::EeMmiAlu;

    bool signedAddMatches = true;
    bool signedSubtractMatches = true;
    bool unsignedAddMatches = true;
    bool unsignedSubtractMatches = true;
    bool equalityMatches = true;
    bool absoluteMatches = true;
    bool minMatches = true;
    constexpr std::uint16_t probes[] = {
        0x0000U, 0x0001U, 0x7FFFU, 0x8000U, 0xFFFFU
    };

    for (unsigned int lhs = 0U; lhs <= 0xFFFFU; ++lhs) {
        const auto value = static_cast<std::uint16_t>(lhs);
        const int signedValue = lhs >= 0x8000U
            ? static_cast<int>(lhs) - 0x10000
            : static_cast<int>(lhs);
        const int absoluteExpected = signedValue == -32768
            ? 32767
            : (signedValue < 0 ? -signedValue : signedValue);
        absoluteMatches &=
            EeMmiAlu::absoluteSaturatingHalfword(value) ==
                static_cast<std::uint16_t>(absoluteExpected);

        for (const auto boundary : probes) {
            const int signedBoundary = boundary >= 0x8000U
                ? static_cast<int>(boundary) - 0x10000
                : static_cast<int>(boundary);
            const int signedSum = signedValue + signedBoundary;
            const int signedDifference = signedValue - signedBoundary;
            const auto expectedSignedSum = static_cast<std::uint16_t>(
                signedSum < -32768 ? -32768 :
                (signedSum > 32767 ? 32767 : signedSum));
            const auto expectedSignedDifference = static_cast<std::uint16_t>(
                signedDifference < -32768 ? -32768 :
                (signedDifference > 32767 ? 32767 : signedDifference));
            const auto expectedUnsignedSum = static_cast<std::uint16_t>(
                lhs + boundary > 0xFFFFU ? 0xFFFFU : lhs + boundary);
            const auto expectedUnsignedDifference = static_cast<std::uint16_t>(
                lhs > boundary ? lhs - boundary : 0U);
            const auto expectedMinimum = signedValue < signedBoundary
                ? value : boundary;

            minMatches &= EeMmiAlu::minSignedHalfword(value, boundary) ==
                expectedMinimum;
            signedAddMatches &=
                EeMmiAlu::addSaturatingSignedHalfword(value, boundary) ==
                    expectedSignedSum;
            signedSubtractMatches &=
                EeMmiAlu::subtractSaturatingSignedHalfword(value, boundary) ==
                    expectedSignedDifference;
            unsignedAddMatches &=
                EeMmiAlu::addSaturatingUnsignedHalfword(value, boundary) ==
                    expectedUnsignedSum;
            unsignedSubtractMatches &=
                EeMmiAlu::subtractSaturatingUnsignedHalfword(value, boundary) ==
                    expectedUnsignedDifference;
            equalityMatches &=
                EeMmiAlu::equalHalfwordMask(value, boundary) ==
                    (lhs == boundary ? 0xFFFFU : 0U);
        }

        const auto different = static_cast<std::uint16_t>(value ^ 1U);
        equalityMatches &=
            EeMmiAlu::equalHalfwordMask(value, value) == 0xFFFFU;
        equalityMatches &=
            EeMmiAlu::equalHalfwordMask(value, different) == 0U;
    }

    check(signedAddMatches, "PADDSH saturates signed halfword boundary pairs");
    check(signedSubtractMatches, "PSUBSH saturates signed halfword boundary pairs");
    check(unsignedAddMatches, "PADDUH saturates unsigned halfword boundary pairs");
    check(unsignedSubtractMatches, "PSUBUH saturates unsigned halfword boundary pairs");
    check(equalityMatches, "PCEQH returns the correct equality masks");
    check(absoluteMatches, "PABSH handles every value and clamps signed minimum");
    check(minMatches, "PMINH selects the signed minimum across all halfword values and boundary probes");

    check(EeMmiAlu::addHalfword(0xFFFFU, 1U) == 0U,
          "PADDH wraps each 16-bit lane");
    check(EeMmiAlu::subtractHalfword(0U, 1U) == 0xFFFFU,
          "PSUBH wraps each 16-bit lane");
    check(EeMmiAlu::greaterThanSignedHalfword(0U, 0xFFFFU),
          "PCGTH compares halfwords as signed values");
    check(!EeMmiAlu::greaterThanSignedHalfword(0x8000U, 0x7FFFU),
          "PCGTH handles the signed halfword boundary");
    check(EeMmiAlu::maxSignedHalfword(0xFFFFU, 1U) == 1U,
          "PMAXH selects the signed maximum");
    check(EeMmiAlu::maxSignedHalfword(0x8000U, 0x8000U) == 0x8000U,
          "PMAXH preserves equal signed-minimum lanes");
    check(EeMmiAlu::minSignedHalfword(0x8000U, 0x7FFFU) == 0x8000U,
          "PMINH selects signed minimum across the halfword boundary");
    check(EeMmiAlu::minSignedHalfword(0xFFFFU, 0xFFFFU) == 0xFFFFU,
          "PMINH preserves equal negative lanes");
}

std::uint16_t referenceArithmeticShiftHalfword(std::uint16_t value, unsigned int amount) {
    const std::int32_t signedValue = (value & 0x8000U) != 0U
        ? static_cast<std::int32_t>(value) - 0x10000
        : static_cast<std::int32_t>(value);
    if (amount >= 16U) return signedValue < 0 ? 0xFFFFU : 0U;
    const std::int32_t divisor = static_cast<std::int32_t>(1U << amount);
    const std::int32_t shifted = signedValue >= 0
        ? signedValue / divisor
        : -((-signedValue + divisor - 1) / divisor);
    return static_cast<std::uint16_t>(shifted);
}

std::uint32_t referenceArithmeticShiftWord(std::uint32_t value, unsigned int amount) {
    const std::int64_t signedValue = (value & 0x80000000U) != 0U
        ? static_cast<std::int64_t>(value) - 0x100000000LL
        : static_cast<std::int64_t>(value);
    if (amount >= 32U) return signedValue < 0 ? 0xFFFFFFFFU : 0U;
    const std::int64_t divisor = 1LL << amount;
    const std::int64_t shifted = signedValue >= 0
        ? signedValue / divisor
        : -((-signedValue + divisor - 1LL) / divisor);
    return static_cast<std::uint32_t>(shifted);
}

void mmiShiftOperations() {
    using droidsx2::core::ps2::EeMmiAlu;

    bool halfwordMatches = true;
    for (unsigned int raw = 0U; raw <= 0xFFFFU; ++raw) {
        const auto value = static_cast<std::uint16_t>(raw);
        for (unsigned int amount = 0U; amount < 16U; ++amount) {
            const auto expectedLeft = static_cast<std::uint16_t>(
                (static_cast<std::uint64_t>(value) << amount) & 0xFFFFULL);
            const auto expectedRight = static_cast<std::uint16_t>(value >> amount);
            halfwordMatches &= EeMmiAlu::shiftLeftHalfword(value, amount) == expectedLeft;
            halfwordMatches &= EeMmiAlu::shiftRightLogicalHalfword(value, amount) == expectedRight;
            halfwordMatches &= EeMmiAlu::shiftRightArithmeticHalfword(value, amount) ==
                referenceArithmeticShiftHalfword(value, amount);
        }
    }
    halfwordMatches &= EeMmiAlu::shiftLeftHalfword(0xFFFFU, 16U) == 0U;
    halfwordMatches &= EeMmiAlu::shiftRightLogicalHalfword(0xFFFFU, 16U) == 0U;
    halfwordMatches &= EeMmiAlu::shiftRightArithmeticHalfword(0x8000U, 31U) == 0xFFFFU;
    check(halfwordMatches, "PSLLH/PSRLH/PSRAH cover every halfword and shift count");

    constexpr std::uint32_t probes[] = {
        0x00000000U, 0x00000001U, 0x00000002U, 0x7FFFFFFFU,
        0x80000000U, 0x80000001U, 0xFFFFFFFFU, 0xAAAAAAAAU,
        0x55555555U, 0x01234567U, 0x89ABCDEFU
    };
    bool wordMatches = true;
    const auto checkWord = [&wordMatches](std::uint32_t value, unsigned int amount) {
        const auto expectedLeft = amount < 32U
            ? static_cast<std::uint32_t>(static_cast<std::uint64_t>(value) << amount)
            : 0U;
        const auto expectedRight = amount < 32U ? value >> amount : 0U;
        wordMatches &= EeMmiAlu::shiftLeftWord(value, amount) == expectedLeft;
        wordMatches &= EeMmiAlu::shiftRightLogicalWord(value, amount) == expectedRight;
        wordMatches &= EeMmiAlu::shiftRightArithmeticWord(value, amount) ==
            referenceArithmeticShiftWord(value, amount);
    };

    for (const auto value : probes) {
        for (unsigned int amount = 0U; amount < 32U; ++amount)
            checkWord(value, amount);
    }

    std::uint32_t state = 0xA341316CU;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 1664525U + 1013904223U;
        for (unsigned int amount = 0U; amount < 32U; ++amount)
            checkWord(state, amount);
    }
    wordMatches &= EeMmiAlu::shiftLeftWord(0xFFFFFFFFU, 32U) == 0U;
    wordMatches &= EeMmiAlu::shiftRightLogicalWord(0xFFFFFFFFU, 32U) == 0U;
    wordMatches &= EeMmiAlu::shiftRightArithmeticWord(0x80000000U, 32U) == 0xFFFFFFFFU;
    check(wordMatches, "PSLLW/PSRLW/PSRAW cover edge patterns and 65,536 deterministic words");
}

std::uint32_t referenceArithmeticVariableWord(std::uint32_t value, unsigned int amount) {
    const std::int64_t signedValue = (value & 0x80000000U) != 0U
        ? static_cast<std::int64_t>(value) - 0x100000000LL
        : static_cast<std::int64_t>(value);
    const std::int64_t divisor = 1LL << amount;
    const std::int64_t shifted = signedValue >= 0
        ? signedValue / divisor
        : -((-signedValue + divisor - 1LL) / divisor);
    return static_cast<std::uint32_t>(shifted);
}

std::uint64_t referenceSignExtendWord(std::uint32_t value) {
    return (value & 0x80000000U) != 0U
        ? (0xFFFFFFFF00000000ULL | value)
        : static_cast<std::uint64_t>(value);
}

void mmiVariableShiftOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    constexpr std::uint32_t probes[] = {
        0x00000000U, 0x00000001U, 0x00000002U, 0x7FFFFFFFU,
        0x80000000U, 0x80000001U, 0xFFFFFFFFU, 0xAAAAAAAAU,
        0x55555555U, 0x01234567U, 0x89ABCDEFU
    };

    bool matches = true;
    const auto verify = [&matches](std::uint32_t value, std::uint32_t countSource) {
        const unsigned int amount = countSource & 0x1FU;
        const std::uint32_t left = amount == 0U
            ? value
            : static_cast<std::uint32_t>(static_cast<std::uint64_t>(value) << amount);
        const std::uint32_t logical = value >> amount;
        const std::uint32_t arithmetic = referenceArithmeticVariableWord(value, amount);

        matches &= EeMmiAlu::shiftLeftVariableWord(value, countSource) ==
            referenceSignExtendWord(left);
        matches &= EeMmiAlu::shiftRightLogicalVariableWord(value, countSource) ==
            referenceSignExtendWord(logical);
        matches &= EeMmiAlu::shiftRightArithmeticVariableWord(value, countSource) ==
            referenceSignExtendWord(arithmetic);
    };

    for (const auto value : probes) {
        for (std::uint32_t count = 0U; count < 256U; ++count)
            verify(value, count);
    }

    // Vary all bits above the architectural five-bit shift count as well.
    constexpr std::uint32_t countProbes[] = {
        0x00000000U, 0x0000001FU, 0x00000020U, 0xFFFFFFE0U,
        0xFFFFFFE1U, 0xFFFFFFFFU, 0x12345617U, 0x8765432AU
    };
    for (const auto value : probes) {
        for (const auto count : countProbes)
            verify(value, count);
    }

    std::uint32_t state = 0xC001D00DU;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 1664525U + 1013904223U;
        const std::uint32_t value = state;
        state = state * 1664525U + 1013904223U;
        const std::uint32_t count = state;
        verify(value, count);
    }

    check(matches, "PSLLVW/PSRLVW/PSRAVW mask shift counts to five bits and sign-extend each word result");
}


std::uint64_t referenceLane128(
    std::uint64_t low, std::uint64_t high,
    unsigned int laneBits, unsigned int laneIndex) {
    const unsigned int lanesPerQword = 64U / laneBits;
    const unsigned int shift = (laneIndex % lanesPerQword) * laneBits;
    const std::uint64_t source = laneIndex < lanesPerQword ? low : high;
    const std::uint64_t mask = (1ULL << laneBits) - 1ULL;
    return (source >> shift) & mask;
}

droidsx2::core::ps2::EeMmiAlu::QwordPair referenceInterleave128(
    std::uint64_t rsLow, std::uint64_t rsHigh,
    std::uint64_t rtLow, std::uint64_t rtHigh,
    unsigned int laneBits, unsigned int sourceLaneStart) {
    std::array<std::uint64_t, 2> output{};
    const unsigned int selectedLanes = 64U / laneBits;
    const unsigned int lanesPerQword = 64U / laneBits;
    const std::uint64_t mask = (1ULL << laneBits) - 1ULL;
    for (unsigned int lane = 0U; lane < selectedLanes; ++lane) {
        const unsigned int rtOutputLane = lane * 2U;
        const unsigned int rsOutputLane = rtOutputLane + 1U;
        const unsigned int rtQword = rtOutputLane / lanesPerQword;
        const unsigned int rsQword = rsOutputLane / lanesPerQword;
        const unsigned int rtShift = (rtOutputLane % lanesPerQword) * laneBits;
        const unsigned int rsShift = (rsOutputLane % lanesPerQword) * laneBits;
        output[rtQword] |=
            (referenceLane128(rtLow, rtHigh, laneBits, sourceLaneStart + lane) & mask)
            << rtShift;
        output[rsQword] |=
            (referenceLane128(rsLow, rsHigh, laneBits, sourceLaneStart + lane) & mask)
            << rsShift;
    }
    return {output[0], output[1]};
}

droidsx2::core::ps2::EeMmiAlu::QwordPair referencePackEven128(
    std::uint64_t rsLow, std::uint64_t rsHigh,
    std::uint64_t rtLow, std::uint64_t rtHigh,
    unsigned int laneBits) {
    std::array<std::uint64_t, 2> output{};
    const unsigned int selectedLanes = 64U / laneBits;
    const unsigned int lanesPerQword = 64U / laneBits;
    const std::uint64_t mask = (1ULL << laneBits) - 1ULL;
    for (unsigned int lane = 0U; lane < selectedLanes; ++lane) {
        const unsigned int rtOutputLane = lane;
        const unsigned int rsOutputLane = selectedLanes + lane;
        const unsigned int rtShift = (rtOutputLane % lanesPerQword) * laneBits;
        const unsigned int rsShift = (rsOutputLane % lanesPerQword) * laneBits;
        const unsigned int rtQword = rtOutputLane / lanesPerQword;
        const unsigned int rsQword = rsOutputLane / lanesPerQword;
        output[rtQword] |=
            (referenceLane128(rtLow, rtHigh, laneBits, lane * 2U) & mask)
            << rtShift;
        output[rsQword] |=
            (referenceLane128(rsLow, rsHigh, laneBits, lane * 2U) & mask)
            << rsShift;
    }
    return {output[0], output[1]};
}

void mmiLaneExtractOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool matches = true;

    const auto verify = [&matches](
        std::uint64_t rsLow, std::uint64_t rsHigh,
        std::uint64_t rtLow, std::uint64_t rtHigh) {
        const auto compare = [&matches](
            const EeMmiAlu::QwordPair& actual,
            const EeMmiAlu::QwordPair& expected) {
            matches &= actual.low == expected.low && actual.high == expected.high;
        };

        compare(EeMmiAlu::interleaveLowWords128(rsLow, rsHigh, rtLow, rtHigh),
            referenceInterleave128(rsLow, rsHigh, rtLow, rtHigh, 32U, 0U));
        compare(EeMmiAlu::interleaveHighWords128(rsLow, rsHigh, rtLow, rtHigh),
            referenceInterleave128(rsLow, rsHigh, rtLow, rtHigh, 32U, 2U));
        compare(EeMmiAlu::packEvenWords128(rsLow, rsHigh, rtLow, rtHigh),
            referencePackEven128(rsLow, rsHigh, rtLow, rtHigh, 32U));

        compare(EeMmiAlu::interleaveLowHalfwords128(rsLow, rsHigh, rtLow, rtHigh),
            referenceInterleave128(rsLow, rsHigh, rtLow, rtHigh, 16U, 0U));
        compare(EeMmiAlu::interleaveHighHalfwords128(rsLow, rsHigh, rtLow, rtHigh),
            referenceInterleave128(rsLow, rsHigh, rtLow, rtHigh, 16U, 4U));
        compare(EeMmiAlu::packEvenHalfwords128(rsLow, rsHigh, rtLow, rtHigh),
            referencePackEven128(rsLow, rsHigh, rtLow, rtHigh, 16U));

        compare(EeMmiAlu::interleaveLowBytes128(rsLow, rsHigh, rtLow, rtHigh),
            referenceInterleave128(rsLow, rsHigh, rtLow, rtHigh, 8U, 0U));
        compare(EeMmiAlu::interleaveHighBytes128(rsLow, rsHigh, rtLow, rtHigh),
            referenceInterleave128(rsLow, rsHigh, rtLow, rtHigh, 8U, 8U));
        compare(EeMmiAlu::packEvenBytes128(rsLow, rsHigh, rtLow, rtHigh),
            referencePackEven128(rsLow, rsHigh, rtLow, rtHigh, 8U));
    };

    constexpr std::uint64_t probes[] = {
        0x0000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL,
        0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL,
        0xAAAAAAAA55555555ULL, 0x55555555AAAAAAAAULL
    };
    for (const auto rsLow : probes) {
        for (const auto rsHigh : probes) {
            for (const auto rtLow : probes) {
                verify(rsLow, rsHigh, rtLow, probes[(rtLow >> 4U) % 6U]);
            }
        }
    }

    std::uint64_t state = 0xA0761D6478BD642FULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t rsLow = state;
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t rsHigh = state;
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t rtLow = state;
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint64_t rtHigh = state;
        verify(rsLow, rsHigh, rtLow, rtHigh);
    }

    check(matches,
        "PEXT low/high word, halfword and byte interleaves plus PPAC even-lane packing match independent lane references");
}



std::int64_t referenceSignedWord(std::uint32_t value) {
    return (value & 0x80000000U) != 0U
        ? static_cast<std::int64_t>(value) - 0x100000000LL
        : static_cast<std::int64_t>(value);
}

std::uint64_t referenceSignExtendWord64(std::uint32_t value) {
    return (value & 0x80000000U) != 0U
        ? 0xFFFFFFFF00000000ULL | value
        : static_cast<std::uint64_t>(value);
}

droidsx2::core::ps2::EeMmiAlu::QwordPair referencePmfhl(
    std::uint32_t mode,
    const droidsx2::core::ps2::EeMmiAlu::HiLoWords& source,
    bool& writes) {
    using Pair = droidsx2::core::ps2::EeMmiAlu::QwordPair;
    writes = true;
    switch (mode) {
        case 0U:
            return {
                static_cast<std::uint64_t>(source.lo[0]) |
                    (static_cast<std::uint64_t>(source.hi[0]) << 32U),
                static_cast<std::uint64_t>(source.lo[2]) |
                    (static_cast<std::uint64_t>(source.hi[2]) << 32U)
            };
        case 1U:
            return {
                static_cast<std::uint64_t>(source.lo[1]) |
                    (static_cast<std::uint64_t>(source.hi[1]) << 32U),
                static_cast<std::uint64_t>(source.lo[3]) |
                    (static_cast<std::uint64_t>(source.hi[3]) << 32U)
            };
        case 2U: {
            const std::int64_t first =
                referenceSignedWord(source.hi[0]) * 0x100000000LL + source.lo[0];
            const std::int64_t second =
                referenceSignedWord(source.hi[2]) * 0x100000000LL + source.lo[2];
            const auto clamp = [](std::int64_t value) {
                if (value > 0x7FFFFFFFLL) value = 0x7FFFFFFFLL;
                if (value < -0x80000000LL) value = -0x80000000LL;
                return static_cast<std::uint64_t>(value);
            };
            return {clamp(first), clamp(second)};
        }
        case 3U: {
            const std::uint16_t lanes[8] = {
                static_cast<std::uint16_t>(source.lo[0]),
                static_cast<std::uint16_t>(source.lo[1]),
                static_cast<std::uint16_t>(source.hi[0]),
                static_cast<std::uint16_t>(source.hi[1]),
                static_cast<std::uint16_t>(source.lo[2]),
                static_cast<std::uint16_t>(source.lo[3]),
                static_cast<std::uint16_t>(source.hi[2]),
                static_cast<std::uint16_t>(source.hi[3])
            };
            return {
                static_cast<std::uint64_t>(lanes[0]) |
                    (static_cast<std::uint64_t>(lanes[1]) << 16U) |
                    (static_cast<std::uint64_t>(lanes[2]) << 32U) |
                    (static_cast<std::uint64_t>(lanes[3]) << 48U),
                static_cast<std::uint64_t>(lanes[4]) |
                    (static_cast<std::uint64_t>(lanes[5]) << 16U) |
                    (static_cast<std::uint64_t>(lanes[6]) << 32U) |
                    (static_cast<std::uint64_t>(lanes[7]) << 48U)
            };
        }
        case 4U: {
            const std::uint32_t words[8] = {
                source.lo[0], source.lo[1], source.hi[0], source.hi[1],
                source.lo[2], source.lo[3], source.hi[2], source.hi[3]
            };
            std::uint16_t lanes[8]{};
            for (unsigned int i = 0U; i < 8U; ++i) {
                const std::int64_t signedValue = referenceSignedWord(words[i]);
                const std::int64_t clamped = signedValue < -32768LL
                    ? -32768LL
                    : (signedValue > 32767LL ? 32767LL : signedValue);
                lanes[i] = static_cast<std::uint16_t>(clamped);
            }
            return {
                static_cast<std::uint64_t>(lanes[0]) |
                    (static_cast<std::uint64_t>(lanes[1]) << 16U) |
                    (static_cast<std::uint64_t>(lanes[2]) << 32U) |
                    (static_cast<std::uint64_t>(lanes[3]) << 48U),
                static_cast<std::uint64_t>(lanes[4]) |
                    (static_cast<std::uint64_t>(lanes[5]) << 16U) |
                    (static_cast<std::uint64_t>(lanes[6]) << 32U) |
                    (static_cast<std::uint64_t>(lanes[7]) << 48U)
            };
        }
        default:
            writes = false;
            return Pair{};
    }
}

void mmiHiLoFormatOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool matches = true;

    const auto verify = [&matches](const EeMmiAlu::HiLoWords& source) {
        for (std::uint32_t mode = 0U; mode < 64U; ++mode) {
            bool expectedWrites = false;
            const auto expected = referencePmfhl(mode, source, expectedWrites);
            const auto actual = EeMmiAlu::formatHiLo(mode, source);
            matches &= actual.writes == expectedWrites;
            matches &= actual.value.low == expected.low &&
                actual.value.high == expected.high;
        }
    };

    constexpr std::uint32_t probes[] = {
        0x00000000U, 0x00000001U, 0x00007FFFU, 0x00008000U,
        0x0000FFFFU, 0x7FFFFFFFU, 0x80000000U, 0x80000001U,
        0xFFFF7FFFU, 0xFFFF8000U, 0xFFFFFFFFU
    };
    for (const auto lo0 : probes) {
        EeMmiAlu::HiLoWords source{};
        source.lo[0] = lo0;
        source.hi[0] = probes[(lo0 >> 3U) % 11U];
        source.lo[1] = probes[(lo0 >> 5U) % 11U];
        source.hi[1] = probes[(lo0 >> 7U) % 11U];
        source.lo[2] = probes[(lo0 >> 9U) % 11U];
        source.hi[2] = probes[(lo0 >> 11U) % 11U];
        source.lo[3] = probes[(lo0 >> 13U) % 11U];
        source.hi[3] = probes[(lo0 >> 15U) % 11U];
        verify(source);
    }

    std::uint32_t state = 0x9E3779B9U;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        EeMmiAlu::HiLoWords source{};
        for (unsigned int lane = 0U; lane < 4U; ++lane) {
            state = state * 1664525U + 1013904223U;
            source.lo[lane] = state;
            state = state * 1664525U + 1013904223U;
            source.hi[lane] = state;
        }
        verify(source);
    }

    verify(EeMmiAlu::HiLoWords{});
    const auto invalidMax = EeMmiAlu::formatHiLo(0xFFFFFFFFU, EeMmiAlu::HiLoWords{});
    matches &= !invalidMax.writes && invalidMax.value.low == 0U && invalidMax.value.high == 0U;
    check(matches,
        "PMFHL valid SA modes match independent references and invalid encodings preserve the destination");
}

void mmiHiLoTransferOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool matches = true;
    const auto verify = [&matches](std::uint64_t low, std::uint64_t high) {
        const auto result = EeMmiAlu::distributePmthlWords(low, high);
        matches &= result.lo0 == static_cast<std::uint32_t>(low);
        matches &= result.hi0 == static_cast<std::uint32_t>(low >> 32U);
        matches &= result.lo2 == static_cast<std::uint32_t>(high);
        matches &= result.hi2 == static_cast<std::uint32_t>(high >> 32U);
        const std::uint64_t rebuiltLow =
            static_cast<std::uint64_t>(result.lo0) |
            (static_cast<std::uint64_t>(result.hi0) << 32U);
        const std::uint64_t rebuiltHigh =
            static_cast<std::uint64_t>(result.lo2) |
            (static_cast<std::uint64_t>(result.hi2) << 32U);
        matches &= rebuiltLow == low && rebuiltHigh == high;
    };

    verify(0U, 0U);
    verify(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL);
    for (unsigned int bit = 0U; bit < 128U; ++bit) {
        const std::uint64_t low = bit < 64U ? (1ULL << bit) : 0U;
        const std::uint64_t high = bit >= 64U ? (1ULL << (bit - 64U)) : 0U;
        verify(low, high);
    }

    std::uint64_t state = 0xD1B54A32D192ED03ULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const auto low = state;
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        verify(low, state);
    }
    check(matches,
        "PMTHL maps all four GPR words to the intended HI/LO low-word positions without loss");
}


std::uint32_t referenceExpandRgba5551(std::uint32_t value) {
    const std::uint32_t red = value & 0x1FU;
    const std::uint32_t green = (value >> 5U) & 0x1FU;
    const std::uint32_t blue = (value >> 10U) & 0x1FU;
    const std::uint32_t alpha = (value >> 15U) & 0x1U;
    return (red << 3U) | (green << 11U) | (blue << 19U) | (alpha << 31U);
}

std::uint32_t referencePackRgba8888(std::uint32_t value) {
    const std::uint32_t red = (value >> 3U) & 0x1FU;
    const std::uint32_t green = (value >> 11U) & 0x1FU;
    const std::uint32_t blue = (value >> 19U) & 0x1FU;
    const std::uint32_t alpha = value >> 31U;
    return red | (green << 5U) | (blue << 10U) | (alpha << 15U);
}


std::uint16_t referenceHalfword(
    const droidsx2::core::ps2::EeMmiAlu::QwordPair& source,
    std::uint32_t lane) {
    const std::uint64_t qword = lane < 4U ? source.low : source.high;
    const std::uint32_t shift = (lane % 4U) * 16U;
    return static_cast<std::uint16_t>(qword >> shift);
}

droidsx2::core::ps2::EeMmiAlu::QwordPair referenceInterleaveHalfwords(
    const droidsx2::core::ps2::EeMmiAlu::QwordPair& rs,
    const droidsx2::core::ps2::EeMmiAlu::QwordPair& rt,
    std::uint32_t rsStart, std::uint32_t rtStart, std::uint32_t stride) {
    std::array<std::uint16_t, 8> lanes{};
    for (std::uint32_t index = 0U; index < 4U; ++index) {
        lanes[index * 2U] = referenceHalfword(rt, rtStart + index * stride);
        lanes[index * 2U + 1U] = referenceHalfword(rs, rsStart + index * stride);
    }
    return {
        static_cast<std::uint64_t>(lanes[0]) |
            (static_cast<std::uint64_t>(lanes[1]) << 16U) |
            (static_cast<std::uint64_t>(lanes[2]) << 32U) |
            (static_cast<std::uint64_t>(lanes[3]) << 48U),
        static_cast<std::uint64_t>(lanes[4]) |
            (static_cast<std::uint64_t>(lanes[5]) << 16U) |
            (static_cast<std::uint64_t>(lanes[6]) << 32U) |
            (static_cast<std::uint64_t>(lanes[7]) << 48U)
    };
}




droidsx2::core::ps2::EeMmiAlu::QwordPair referenceQfsrv(
    const droidsx2::core::ps2::EeMmiAlu::QwordPair& rs,
    const droidsx2::core::ps2::EeMmiAlu::QwordPair& rt,
    std::uint32_t shiftBits) {
    std::array<std::uint8_t, 32> bytes{};
    const std::uint64_t sourceQwords[4] = {
        rt.low, rt.high, rs.low, rs.high
    };
    for (unsigned int qword = 0U; qword < 4U; ++qword) {
        for (unsigned int byte = 0U; byte < 8U; ++byte) {
            bytes[qword * 8U + byte] = static_cast<std::uint8_t>(
                sourceQwords[qword] >> (byte * 8U));
        }
    }

    const unsigned int byteShift = shiftBits / 8U;
    std::uint64_t output[2] = {0U, 0U};
    for (unsigned int byte = 0U; byte < 16U; ++byte) {
        const std::uint64_t value = bytes[byte + byteShift];
        output[byte / 8U] |= value << ((byte % 8U) * 8U);
    }
    return {output[0], output[1]};
}

void mmiQfsrvOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool matches = true;
    constexpr EeMmiAlu::QwordPair probes[] = {
        {0U, 0U},
        {0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL},
        {0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL},
        {0xAAAAAAAAAAAAAAAAULL, 0x5555555555555555ULL},
        {0x0000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL},
        {0x8000000000000000ULL, 0x7FFFFFFFFFFFFFFFULL}
    };

    const auto verify = [&matches](
        const EeMmiAlu::QwordPair& rs,
        const EeMmiAlu::QwordPair& rt,
        std::uint32_t shiftBits) {
        const auto expected = referenceQfsrv(rs, rt, shiftBits);
        const auto actual = EeMmiAlu::funnelShiftRight128(
            rs.low, rs.high, rt.low, rt.high, shiftBits);
        matches &= actual.low == expected.low &&
            actual.high == expected.high;
    };

    for (std::uint32_t shift = 0U; shift <= 120U; shift += 8U) {
        for (const auto& rs : probes) {
            for (const auto& rt : probes) verify(rs, rt, shift);
        }
    }

    std::uint64_t state = 0x243F6A8885A308D3ULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair rs{state, state ^ 0x9E3779B97F4A7C15ULL};
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair rt{state, state ^ 0xD1B54A32D192ED03ULL};
        const std::uint32_t shift = (sample % 16U) * 8U;
        verify(rs, rt, shift);
    }

    const auto invalid = EeMmiAlu::funnelShiftRight128(
        1U, 2U, 3U, 4U, 128U);
    matches &= invalid.low == 0U && invalid.high == 0U;
    check(matches,
        "QFSRV matches byte-window reference for every legal SA and deterministic qwords");
}


void mmiHiLoRegisterTransferOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool pmfhiMatches = true;
    bool pmfloMatches = true;
    bool pmthiMatches = true;
    bool pmtloMatches = true;

    const auto verify = [&](const EeMmiAlu::QwordPair& hi,
                            const EeMmiAlu::QwordPair& lo,
                            const EeMmiAlu::QwordPair& gpr) {
        const auto fromHi = EeMmiAlu::transferHiToGpr128(hi.low, hi.high);
        pmfhiMatches &= fromHi.low == hi.low && fromHi.high == hi.high;

        const auto fromLo = EeMmiAlu::transferLoToGpr128(lo.low, lo.high);
        pmfloMatches &= fromLo.low == lo.low && fromLo.high == lo.high;

        const auto toHi = EeMmiAlu::transferGprToHi128(gpr.low, gpr.high);
        pmthiMatches &= toHi.low == gpr.low && toHi.high == gpr.high;

        const auto toLo = EeMmiAlu::transferGprToLo128(gpr.low, gpr.high);
        pmtloMatches &= toLo.low == gpr.low && toLo.high == gpr.high;
    };

    constexpr EeMmiAlu::QwordPair probes[] = {
        {0U, 0U},
        {0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL},
        {0x0000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL},
        {0xFFFFFFFF00000000ULL, 0x00000000FFFFFFFFULL},
        {0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL},
        {0x8000000000000000ULL, 0x7FFFFFFFFFFFFFFFULL},
        {0xAAAAAAAAAAAAAAAAULL, 0x5555555555555555ULL}
    };
    for (const auto& hi : probes) {
        for (const auto& lo : probes) {
            for (const auto& gpr : probes) verify(hi, lo, gpr);
        }
    }

    std::uint64_t state = 0xDB4F0B9175AE2165ULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair hi{
            state, state ^ 0x9E3779B97F4A7C15ULL
        };
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair lo{
            state, state ^ 0xD1B54A32D192ED03ULL
        };
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair gpr{
            state, state ^ 0x94D049BB133111EBULL
        };
        verify(hi, lo, gpr);
    }

    check(pmfhiMatches,
        "PMFHI transfers both HI qwords to the destination GPR");
    check(pmfloMatches,
        "PMFLO transfers both LO qwords to the destination GPR");
    check(pmthiMatches,
        "PMTHI transfers both source GPR qwords to HI");
    check(pmtloMatches,
        "PMTLO transfers both source GPR qwords to LO");
}


void mmiQwordCopyOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool lowMatches = true;
    bool highMatches = true;

    const auto verify = [&](const EeMmiAlu::QwordPair& rs,
                            const EeMmiAlu::QwordPair& rt) {
        const auto low = EeMmiAlu::copyLowQwords128(rs.low, rt.low);
        lowMatches &= low.low == rt.low && low.high == rs.low;

        const auto high = EeMmiAlu::copyHighQwords128(rs.high, rt.high);
        highMatches &= high.low == rs.high && high.high == rt.high;
    };

    constexpr EeMmiAlu::QwordPair probes[] = {
        {0U, 0U},
        {0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL},
        {0x0000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL},
        {0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL},
        {0x8000000000000000ULL, 0x7FFFFFFFFFFFFFFFULL},
        {0xAAAAAAAAAAAAAAAAULL, 0x5555555555555555ULL}
    };
    for (const auto& rs : probes) {
        for (const auto& rt : probes) verify(rs, rt);
    }

    std::uint64_t state = 0x8CB92BA72F3D8DD7ULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair rs{
            state, state ^ 0x9E3779B97F4A7C15ULL
        };
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair rt{
            state, state ^ 0xD1B54A32D192ED03ULL
        };
        verify(rs, rt);
    }

    check(lowMatches,
        "PCPYLD selects Rt.low for output low and Rs.low for output high");
    check(highMatches,
        "PCPYUD selects Rs.high for output low and Rt.high for output high");
}


void mmiHalfwordInterleaveOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool pinthMatches = true;
    bool pintehMatches = true;

    const auto verify = [&](const EeMmiAlu::QwordPair& rs,
                            const EeMmiAlu::QwordPair& rt) {
        const auto expectedPinth =
            referenceInterleaveHalfwords(rs, rt, 4U, 0U, 1U);
        const auto actualPinth = EeMmiAlu::interleaveHalfwords128(
            rs.low, rs.high, rt.low, rt.high, 4U, 0U, 1U);
        pinthMatches &= actualPinth.low == expectedPinth.low &&
            actualPinth.high == expectedPinth.high;

        const auto expectedPinteh =
            referenceInterleaveHalfwords(rs, rt, 0U, 0U, 2U);
        const auto actualPinteh = EeMmiAlu::interleaveHalfwords128(
            rs.low, rs.high, rt.low, rt.high, 0U, 0U, 2U);
        pintehMatches &= actualPinteh.low == expectedPinteh.low &&
            actualPinteh.high == expectedPinteh.high;
    };

    constexpr EeMmiAlu::QwordPair edgeCases[] = {
        {0U, 0U},
        {0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL},
        {0x0001000200030004ULL, 0x0005000600070008ULL},
        {0xFEDCBA9876543210ULL, 0x0123456789ABCDEFULL},
        {0x8000800080008000ULL, 0x7FFF7FFF7FFF7FFFULL}
    };
    for (const auto& rs : edgeCases) {
        for (const auto& rt : edgeCases) verify(rs, rt);
    }

    std::uint64_t state = 0xA0761D6478BD642FULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair rs{state, state ^ 0x9E3779B97F4A7C15ULL};
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const EeMmiAlu::QwordPair rt{state, state ^ 0xD1B54A32D192ED03ULL};
        verify(rs, rt);
    }

    check(pinthMatches,
        "PINTH interleaves Rt halfwords 0-3 with Rs halfwords 4-7");
    check(pintehMatches,
        "PINTEH interleaves even halfwords from Rt and Rs");
}

void mmiRgba5551ConversionOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool expandMatches = true;
    bool roundTripMatches = true;

    for (std::uint32_t packed = 0U; packed <= 0xFFFFU; ++packed) {
        const std::uint32_t expected = referenceExpandRgba5551(packed);
        const std::uint32_t expanded =
            EeMmiAlu::expandRgba5551ToRgba8888(packed);
        expandMatches &= expanded == expected;
        roundTripMatches &=
            EeMmiAlu::packRgba8888ToRgba5551(expanded) == packed;
    }

    bool packMatches = true;
    std::uint32_t state = 0x51A7C0DEU;
    constexpr std::uint32_t probes[] = {
        0x00000000U, 0xFFFFFFFFU, 0x80000000U, 0x7FFFFFFFU,
        0x00000007U, 0x000000F8U, 0x00000700U, 0x0000F800U,
        0x00070000U, 0x00800000U, 0x80000000U, 0x55555555U,
        0xAAAAAAAAU, 0x12345678U, 0x87654321U
    };
    for (const auto value : probes) {
        packMatches &= EeMmiAlu::packRgba8888ToRgba5551(value) ==
            referencePackRgba8888(value);
    }
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 1664525U + 1013904223U;
        packMatches &= EeMmiAlu::packRgba8888ToRgba5551(state) ==
            referencePackRgba8888(state);
        state = state * 1664525U + 1013904223U;
        expandMatches &= EeMmiAlu::expandRgba5551ToRgba8888(state) ==
            referenceExpandRgba5551(state & 0xFFFFU);
    }

    check(expandMatches,
        "PEXT5 expands all RGBA5551 values and ignores source bits above bit 15");
    check(roundTripMatches,
        "PEXT5 followed by PPAC5 round-trips all 65,536 RGBA5551 values");
    check(packMatches,
        "PPAC5 packs RGBA8888 channel fields for edge values and 65,536 deterministic words");
}




struct ReferenceHiLoWordResult final {
    std::uint64_t lo;
    std::uint64_t hi;
    std::uint64_t gpr;
};

std::int64_t packedWordReferenceSignedWord(std::uint32_t value) {
    return (value & 0x80000000U) != 0U
        ? static_cast<std::int64_t>(value) - 0x100000000LL
        : static_cast<std::int64_t>(value);
}

std::uint64_t packedWordReferenceSignExtendWord(std::uint32_t value) {
    return (value & 0x80000000U) != 0U
        ? (0xFFFFFFFF00000000ULL | static_cast<std::uint64_t>(value))
        : static_cast<std::uint64_t>(value);
}

ReferenceHiLoWordResult referencePackWordResult(std::uint64_t value) {
    const std::uint32_t lowWord = static_cast<std::uint32_t>(value);
    const std::uint32_t highWord = static_cast<std::uint32_t>(value >> 32U);
    return {
        packedWordReferenceSignExtendWord(lowWord),
        packedWordReferenceSignExtendWord(highWord),
        value
    };
}

bool sameHiLoWordResult(
    const droidsx2::core::ps2::EeMmiAlu::HiLoWordResult& actual,
    const ReferenceHiLoWordResult& expected) {
    return actual.lo == expected.lo && actual.hi == expected.hi &&
        actual.gpr == expected.gpr;
}

ReferenceHiLoWordResult referenceDivideSignedWord(
    std::uint32_t rs, std::uint32_t rt) {
    const std::int64_t dividend = packedWordReferenceSignedWord(rs);
    const std::int64_t divisor = packedWordReferenceSignedWord(rt);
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
    return {
        packedWordReferenceSignExtendWord(static_cast<std::uint32_t>(quotient)),
        packedWordReferenceSignExtendWord(static_cast<std::uint32_t>(remainder)),
        0U
    };
}

ReferenceHiLoWordResult referenceDivideUnsignedWord(
    std::uint32_t rs, std::uint32_t rt) {
    if (rt == 0U) {
        return {0xFFFFFFFFFFFFFFFFULL, packedWordReferenceSignExtendWord(rs), 0U};
    }
    return {
        packedWordReferenceSignExtendWord(rs / rt),
        packedWordReferenceSignExtendWord(rs % rt),
        0U
    };
}

void mmiPackedWordArithmeticOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool matches = true;

    const auto verify = [&](std::uint32_t rs, std::uint32_t rt,
                            std::uint32_t accumulatorLow,
                            std::uint32_t accumulatorHigh) {
        const std::uint64_t accumulator =
            static_cast<std::uint64_t>(accumulatorLow) |
            (static_cast<std::uint64_t>(accumulatorHigh) << 32U);
        const std::int64_t signedProduct =
            packedWordReferenceSignedWord(rs) * packedWordReferenceSignedWord(rt);
        const std::uint64_t signedProductBits =
            static_cast<std::uint64_t>(signedProduct);
        const std::uint64_t unsignedProduct =
            static_cast<std::uint64_t>(rs) * static_cast<std::uint64_t>(rt);

        matches &= sameHiLoWordResult(
            EeMmiAlu::multiplyAccumulateSignedWord(
                rs, rt, accumulatorLow, accumulatorHigh),
            referencePackWordResult(accumulator + signedProductBits));
        matches &= sameHiLoWordResult(
            EeMmiAlu::multiplySubtractSignedWord(
                rs, rt, accumulatorLow, accumulatorHigh),
            referencePackWordResult(accumulator - signedProductBits));
        matches &= sameHiLoWordResult(
            EeMmiAlu::multiplySignedWord(rs, rt),
            referencePackWordResult(signedProductBits));
        matches &= sameHiLoWordResult(
            EeMmiAlu::divideSignedWord(rs, rt),
            referenceDivideSignedWord(rs, rt));
        matches &= sameHiLoWordResult(
            EeMmiAlu::multiplyAccumulateUnsignedWord(
                rs, rt, accumulatorLow, accumulatorHigh),
            referencePackWordResult(accumulator + unsignedProduct));
        matches &= sameHiLoWordResult(
            EeMmiAlu::multiplyUnsignedWord(rs, rt),
            referencePackWordResult(unsignedProduct));
        matches &= sameHiLoWordResult(
            EeMmiAlu::divideUnsignedWord(rs, rt),
            referenceDivideUnsignedWord(rs, rt));
    };

    constexpr std::uint32_t probes[] = {
        0x00000000U, 0x00000001U, 0x00000002U, 0x00000003U,
        0x7FFFFFFFU, 0x80000000U, 0x80000001U, 0xFFFFFFFEU,
        0xFFFFFFFFU, 0x55555555U, 0xAAAAAAAAU
    };
    for (const auto rs : probes) {
        for (const auto rt : probes) {
            verify(rs, rt, rs ^ 0xA5A5A5A5U, rt ^ 0x5A5A5A5AU);
        }
    }

    verify(0x80000000U, 0xFFFFFFFFU, 0xFFFFFFFFU, 0x7FFFFFFFU);
    verify(0x80000000U, 0U, 0x12345678U, 0x9ABCDEF0U);
    verify(0x00000000U, 0U, 0U, 0U);
    verify(0xFFFFFFFFU, 0U, 0xFFFFFFFFU, 0xFFFFFFFFU);

    std::uint64_t state = 0x6D2B79F5A4C31E87ULL;
    for (unsigned int sample = 0U; sample < 65536U; ++sample) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint32_t rs = static_cast<std::uint32_t>(state >> 17U);
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint32_t rt = static_cast<std::uint32_t>(state >> 23U);
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::uint32_t accumulatorLow = static_cast<std::uint32_t>(state);
        const std::uint32_t accumulatorHigh = static_cast<std::uint32_t>(state >> 32U);
        verify(rs, rt, accumulatorLow, accumulatorHigh);
    }

    check(matches,
        "PMADDW/PMSUBW/PMULTW/PDIVW and unsigned packed-word HI/LO operations match independent references over edge cases and 65,536 deterministic lanes");
}



std::int32_t referenceSignedHalfword(std::uint16_t value) {
    return (value & 0x8000U) != 0U
        ? static_cast<std::int32_t>(value) - 0x10000
        : static_cast<std::int32_t>(value);
}

std::int64_t referenceSignedWord64(std::uint32_t value) {
    return (value & 0x80000000U) != 0U
        ? static_cast<std::int64_t>(value) - 0x100000000LL
        : static_cast<std::int64_t>(value);
}

void mmiPackedHalfwordArithmeticOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
    bool multiplyMatches = true;
    bool addMatches = true;
    bool subtractMatches = true;
    bool pairedAddMatches = true;
    bool pairedSubMatches = true;
    bool divideMatches = true;

    const auto verify = [&](const std::uint16_t rs[8],
                            const std::uint16_t rt[8],
                            const std::uint32_t accLo[4],
                            const std::uint32_t accHi[4],
                            const std::uint32_t dividends[4],
                            std::uint16_t divisor) {
        const auto mul = EeMmiAlu::multiplyPackedHalfwords(rs, rt);
        const auto add = EeMmiAlu::addPackedHalfwordProducts(
            accLo, accHi, rs, rt);
        const auto sub = EeMmiAlu::subtractPackedHalfwordProducts(
            accLo, accHi, rs, rt);
        const auto hadd = EeMmiAlu::pairedHalfwordMultiply(rs, rt, false);
        const auto hsub = EeMmiAlu::pairedHalfwordMultiply(rs, rt, true);
        const auto div = EeMmiAlu::dividePackedWordsByHalfword(dividends, divisor);

        std::uint32_t expectedLo[4] = {};
        std::uint32_t expectedHi[4] = {};
        for (unsigned int lane = 0U; lane < 8U; ++lane) {
            const std::uint32_t product = static_cast<std::uint32_t>(
                referenceSignedHalfword(rs[lane]) *
                referenceSignedHalfword(rt[lane]));
            const std::uint32_t destinationWord =
                (lane / 4U) * 2U + (lane & 1U);
            const bool writesHi =
                (lane >= 2U && lane < 4U) || lane >= 6U;
            if (writesHi) expectedHi[destinationWord] = product;
            else expectedLo[destinationWord] = product;
        }
        for (unsigned int lane = 0U; lane < 4U; ++lane) {
            multiplyMatches &= mul.lo[lane] == expectedLo[lane] &&
                mul.hi[lane] == expectedHi[lane];
            addMatches &= add.lo[lane] == accLo[lane] + expectedLo[lane] &&
                add.hi[lane] == accHi[lane] + expectedHi[lane];
            subtractMatches &= sub.lo[lane] == accLo[lane] - expectedLo[lane] &&
                sub.hi[lane] == accHi[lane] - expectedHi[lane];
        }
        multiplyMatches &= mul.gpr[0] == mul.lo[0] &&
            mul.gpr[1] == mul.hi[0] && mul.gpr[2] == mul.lo[2] &&
            mul.gpr[3] == mul.hi[2];
        addMatches &= add.gpr[0] == add.lo[0] &&
            add.gpr[1] == add.hi[0] && add.gpr[2] == add.lo[2] &&
            add.gpr[3] == add.hi[2];
        subtractMatches &= sub.gpr[0] == sub.lo[0] &&
            sub.gpr[1] == sub.hi[0] && sub.gpr[2] == sub.lo[2] &&
            sub.gpr[3] == sub.hi[2];

        for (unsigned int pair = 0U; pair < 4U; ++pair) {
            const std::uint32_t evenProduct = static_cast<std::uint32_t>(
                referenceSignedHalfword(rs[pair * 2U]) *
                referenceSignedHalfword(rt[pair * 2U]));
            const std::uint32_t oddProduct = static_cast<std::uint32_t>(
                referenceSignedHalfword(rs[pair * 2U + 1U]) *
                referenceSignedHalfword(rt[pair * 2U + 1U]));
            const std::uint32_t expectedAdd = oddProduct + evenProduct;
            const std::uint32_t expectedSub = oddProduct - evenProduct;
            const std::uint32_t expectedComplement = ~oddProduct;
            const std::uint32_t actualAdd = pair == 0U ? hadd.lo[0] :
                (pair == 1U ? hadd.hi[0] : (pair == 2U ? hadd.lo[2] : hadd.hi[2]));
            const std::uint32_t actualAddAdjacent = pair == 0U ? hadd.lo[1] :
                (pair == 1U ? hadd.hi[1] : (pair == 2U ? hadd.lo[3] : hadd.hi[3]));
            const std::uint32_t actualSub = pair == 0U ? hsub.lo[0] :
                (pair == 1U ? hsub.hi[0] : (pair == 2U ? hsub.lo[2] : hsub.hi[2]));
            const std::uint32_t actualSubAdjacent = pair == 0U ? hsub.lo[1] :
                (pair == 1U ? hsub.hi[1] : (pair == 2U ? hsub.lo[3] : hsub.hi[3]));
            pairedAddMatches &= actualAdd == expectedAdd &&
                actualAddAdjacent == oddProduct;
            pairedSubMatches &= actualSub == expectedSub &&
                actualSubAdjacent == expectedComplement;
        }

        const std::int64_t signedDivisor = referenceSignedHalfword(divisor);
        for (unsigned int lane = 0U; lane < 4U; ++lane) {
            const std::int64_t dividend = referenceSignedWord64(dividends[lane]);
            std::int64_t quotient = 0;
            std::int64_t remainder = 0;
            if (signedDivisor == 0) {
                quotient = dividend < 0 ? 1 : -1;
                remainder = dividend;
            } else if (dividend == -0x80000000LL && signedDivisor == -1) {
                quotient = -0x80000000LL;
            } else {
                quotient = dividend / signedDivisor;
                remainder = dividend % signedDivisor;
            }
            divideMatches &= div.quotient[lane] == static_cast<std::uint32_t>(quotient) &&
                div.remainder[lane] == static_cast<std::uint32_t>(remainder);
        }
    };

    constexpr std::uint16_t halfwordProbes[] = {
        0x0000U, 0x0001U, 0x0002U, 0x7FFFU, 0x8000U, 0x8001U,
        0xFFFEU, 0xFFFFU, 0x5555U, 0xAAAAU
    };
    constexpr std::uint32_t wordProbes[] = {
        0x00000000U, 0x00000001U, 0x7FFFFFFFU, 0x80000000U,
        0x80000001U, 0xFFFFFFFFU, 0x55555555U, 0xAAAAAAAAU
    };
    for (unsigned int sample = 0U; sample < 4096U; ++sample) {
        std::uint16_t rs[8] = {};
        std::uint16_t rt[8] = {};
        std::uint32_t accLo[4] = {};
        std::uint32_t accHi[4] = {};
        std::uint32_t dividends[4] = {};
        for (unsigned int lane = 0U; lane < 8U; ++lane) {
            rs[lane] = halfwordProbes[(sample + lane * 3U) % 10U];
            rt[lane] = halfwordProbes[(sample * 7U + lane * 5U) % 10U];
        }
        for (unsigned int lane = 0U; lane < 4U; ++lane) {
            accLo[lane] = wordProbes[(sample + lane) % 8U] ^ (sample * 0x9E3779B9U);
            accHi[lane] = wordProbes[(sample * 3U + lane) % 8U] ^ (sample * 0x85EBCA6BU);
            dividends[lane] = wordProbes[(sample * 5U + lane) % 8U] ^ (sample * 0xC2B2AE35U);
        }
        const std::uint16_t divisor = halfwordProbes[(sample * 9U) % 10U];
        verify(rs, rt, accLo, accHi, dividends, divisor);
    }

    // Explicit divide-by-zero and signed overflow probes.
    std::uint16_t zeroRs[8] = {};
    std::uint16_t zeroRt[8] = {};
    std::uint32_t zeroAcc[4] = {};
    const std::uint32_t divisionEdges[4] = {
        0x80000000U, 0xFFFFFFFFU, 0x7FFFFFFFU, 0x00000000U
    };
    verify(zeroRs, zeroRt, zeroAcc, zeroAcc, divisionEdges, 0xFFFFU);
    verify(zeroRs, zeroRt, zeroAcc, zeroAcc, divisionEdges, 0U);

    check(multiplyMatches,
        "PMULTH matches eight signed halfword products and HI/LO/GPR lane mapping");
    check(addMatches,
        "PMADDH matches wrapping accumulation into the eight HI/LO words");
    check(subtractMatches,
        "PMSUBH matches wrapping subtraction into the eight HI/LO words");
    check(pairedAddMatches,
        "PHMADH matches adjacent signed products and paired HI/LO writes");
    check(pairedSubMatches,
        "PHMSBH matches odd-minus-even products and complemented adjacent words");
    check(divideMatches,
        "PDIVBW matches signed word division by the signed low halfword, including zero and overflow");
}

} // namespace

int main() {
    mmiPackedHalfwordArithmeticOperations();
    mmiPackedWordArithmeticOperations();
    mmiQfsrvOperations();
    mmiHiLoRegisterTransferOperations();
    mmiQwordCopyOperations();
    mmiHalfwordInterleaveOperations();
    mmiRgba5551ConversionOperations();
    mmiHiLoFormatOperations();
    mmiHiLoTransferOperations();
    mmiLaneExtractOperations();
    mmiVariableShiftOperations();
    mmiShiftOperations();
    extendedPermutationOperations();
    halfwordShuffleOperations();
    bitwiseOperations();
    equalityOperations();
    wordOperations();
    leadingSignWordOperation();
    halfwordOperations();
    byteOperations();
    if (failures != 0) {
        std::cerr << failures << " Droidsx2 MMI ALU test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 MMI ALU tests passed.\n";
    return 0;
}
