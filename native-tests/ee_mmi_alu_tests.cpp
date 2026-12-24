#include "droidsx2/core/ps2/ee_mmi_alu.hpp"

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

void wordOperations() {
    using droidsx2::core::ps2::EeMmiAlu;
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
}

} // namespace

int main() {
    wordOperations();
    halfwordOperations();
    byteOperations();
    if (failures != 0) {
        std::cerr << failures << " Droidsx2 MMI ALU test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 MMI ALU tests passed.\n";
    return 0;
}
