#include "droidsx2/core/ps2/ee_integer_alu.hpp"

#include <cstdint>
#include <iostream>
#include <limits>

namespace {
int failures = 0;

void check(bool ok, const char* message) {
    if (!ok) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void arithmetic() {
    using droidsx2::core::ps2::EeIntegerAlu;
    check(EeIntegerAlu::addUnsigned(
              std::numeric_limits<std::uint64_t>::max(), 1U) == 0U,
          "DADDU wraps at 64 bits");
    check(EeIntegerAlu::subtractUnsigned(0U, 1U) ==
              std::numeric_limits<std::uint64_t>::max(),
          "DSUBU wraps at 64 bits");

    constexpr std::uint32_t kWordMax = 0x7FFFFFFFU;
    constexpr std::uint32_t kWordMin = 0x80000000U;
    const auto wordAddOverflow = EeIntegerAlu::addSigned32(kWordMax, 1U);
    check(wordAddOverflow.overflow &&
              wordAddOverflow.value == 0xFFFFFFFF80000000ULL,
          "ADD detects positive 32-bit overflow and sign-extends result");
    const auto wordAddNegativeOverflow =
        EeIntegerAlu::addSigned32(kWordMin, 0xFFFFFFFFU);
    check(wordAddNegativeOverflow.overflow &&
              wordAddNegativeOverflow.value == 0x7FFFFFFFULL,
          "ADD detects negative 32-bit overflow");
    const auto wordAddNormal = EeIntegerAlu::addSigned32(0xFFFFFFFEU, 1U);
    check(!wordAddNormal.overflow &&
              wordAddNormal.value == 0xFFFFFFFFFFFFFFFFULL,
          "ADD returns a sign-extended negative 32-bit result");

    const auto wordSubUnderflow = EeIntegerAlu::subtractSigned32(kWordMin, 1U);
    check(wordSubUnderflow.overflow &&
              wordSubUnderflow.value == 0x7FFFFFFFULL,
          "SUB detects underflow below signed 32-bit minimum");
    const auto wordSubOverflow =
        EeIntegerAlu::subtractSigned32(kWordMax, 0xFFFFFFFFU);
    check(wordSubOverflow.overflow &&
              wordSubOverflow.value == 0xFFFFFFFF80000000ULL,
          "SUB detects overflow above signed 32-bit maximum");
    const auto wordSubNormal =
        EeIntegerAlu::subtractSigned32(0xFFFFFFFBU, 2U);
    check(!wordSubNormal.overflow &&
              wordSubNormal.value == 0xFFFFFFFFFFFFFFF9ULL,
          "SUB returns a sign-extended negative 32-bit result");

    const auto addiWordOverflow =
        EeIntegerAlu::addSigned32Immediate(kWordMax, 1U);
    check(addiWordOverflow.overflow,
          "ADDI detects overflow with a positive word immediate");
    const auto addiWordNegative =
        EeIntegerAlu::addSigned32Immediate(10U, 0xFFFDU);
    check(!addiWordNegative.overflow && addiWordNegative.value == 7U,
          "ADDI sign-extends its negative 16-bit immediate in word mode");

    constexpr std::uint64_t kSignedMax = 0x7FFFFFFFFFFFFFFFULL;
    constexpr std::uint64_t kSignedMin = 0x8000000000000000ULL;
    const auto positiveOverflow = EeIntegerAlu::addSigned(kSignedMax, 1U);
    check(positiveOverflow.value == kSignedMin && positiveOverflow.overflow,
          "DADD detects positive signed overflow");
    const auto negativeOverflow = EeIntegerAlu::addSigned(
        kSignedMin, std::numeric_limits<std::uint64_t>::max());
    check(negativeOverflow.value == kSignedMax && negativeOverflow.overflow,
          "DADD detects negative signed overflow");
    check(!EeIntegerAlu::addSigned(10U, 20U).overflow,
          "DADD accepts an in-range positive sum");
    check(!EeIntegerAlu::addSigned(
              kSignedMin, 10U).overflow,
          "DADD accepts an in-range negative sum");

    const auto subtractBelowMin = EeIntegerAlu::subtractSigned(kSignedMin, 1U);
    check(subtractBelowMin.value == kSignedMax && subtractBelowMin.overflow,
          "DSUB detects underflow below signed minimum");
    const auto subtractAboveMax = EeIntegerAlu::subtractSigned(
        kSignedMax, std::numeric_limits<std::uint64_t>::max());
    check(subtractAboveMax.value == kSignedMin && subtractAboveMax.overflow,
          "DSUB detects overflow above signed maximum");
    check(!EeIntegerAlu::subtractSigned(30U, 10U).overflow,
          "DSUB accepts an in-range positive difference");
    check(!EeIntegerAlu::subtractSigned(kSignedMin, 0U).overflow,
          "DSUB accepts an in-range negative difference");

    const auto daddiOverflow = EeIntegerAlu::addSignedImmediate(kSignedMax, 1U);
    check(daddiOverflow.value == kSignedMin && daddiOverflow.overflow,
          "DADDI detects overflow with a positive immediate");
    const auto daddiNegativeImmediate =
        EeIntegerAlu::addSignedImmediate(0U, 0xFFF0U);
    check(daddiNegativeImmediate.value == 0xFFFFFFFFFFFFFFF0ULL &&
              !daddiNegativeImmediate.overflow,
          "DADDI sign-extends a negative immediate");
}

void comparisons() {
    using droidsx2::core::ps2::EeIntegerAlu;
    constexpr std::uint64_t kSignedMin = 0x8000000000000000ULL;
    constexpr std::uint64_t kSignedMax = 0x7FFFFFFFFFFFFFFFULL;
    constexpr std::uint64_t kAllOnes = 0xFFFFFFFFFFFFFFFFULL;

    check(EeIntegerAlu::lessThanSigned(kSignedMin, kSignedMax),
          "SLT orders the signed minimum below the signed maximum");
    check(!EeIntegerAlu::lessThanSigned(kSignedMax, kSignedMin),
          "SLT orders positive signed values above negative values");
    check(EeIntegerAlu::lessThanSigned(kAllOnes, 0U),
          "SLT orders -1 below zero");
    check(!EeIntegerAlu::lessThanSigned(kAllOnes, kAllOnes),
          "SLT reports equality as false");

    check(!EeIntegerAlu::lessThanUnsigned(kSignedMin, kSignedMax),
          "SLTU compares the high-bit pattern as a large unsigned value");
    check(EeIntegerAlu::lessThanUnsigned(kSignedMax, kSignedMin),
          "SLTU orders the unsigned maximum-half boundary");
    check(EeIntegerAlu::lessThanUnsigned(0U, kAllOnes),
          "SLTU orders zero below the unsigned maximum");

    check(EeIntegerAlu::lessThanSignedImmediate(kAllOnes, 1U),
          "SLTI compares against a positive immediate");
    check(!EeIntegerAlu::lessThanSignedImmediate(kSignedMax, 0xFFFFU),
          "SLTI sign-extends a negative immediate");
    check(EeIntegerAlu::lessThanSignedImmediate(
              0xFFFFFFFFFFFFFFFEULL, 0xFFFFU),
          "SLTI orders negative register and immediate values");

    check(EeIntegerAlu::lessThanUnsignedImmediate(kSignedMin, 0xFFFFU),
          "SLTIU sign-extends the immediate before unsigned comparison");
    check(!EeIntegerAlu::lessThanUnsignedImmediate(kAllOnes, 0xFFFFU),
          "SLTIU equality with sign-extended -1 is false");
    check(EeIntegerAlu::lessThanUnsignedImmediate(0U, 1U),
          "SLTIU compares a positive immediate as unsigned");
}

void shifts() {
    using droidsx2::core::ps2::EeIntegerAlu;

    check(EeIntegerAlu::shiftLeftLogical32(1U, 31U) ==
              0xFFFFFFFF80000000ULL,
          "SLL wraps at 32 bits and sign-extends its result");
    check(EeIntegerAlu::shiftRightLogical32(0x80000000U, 1U) ==
              0x0000000040000000ULL,
          "SRL shifts the word logically and sign-extends the result");
    check(EeIntegerAlu::shiftRightLogical32(0x80000000U, 0U) ==
              0xFFFFFFFF80000000ULL,
          "SRL by zero preserves the sign-extended word");
    check(EeIntegerAlu::shiftRightArithmetic32(0xFFFFFFF8U, 2U) ==
              0xFFFFFFFFFFFFFFFEULL,
          "SRA propagates the word sign bit");
    check(EeIntegerAlu::shiftRightArithmetic32(0x80000000U, 32U) ==
              0xFFFFFFFF80000000ULL,
          "SRA masks shift amounts to five bits");

    check(EeIntegerAlu::shiftLeftLogical64(1U, 32U) ==
              0x0000000100000000ULL,
          "DSLL32 shifts into the high word");
    check(EeIntegerAlu::shiftLeftLogical64(1U, 63U) ==
              0x8000000000000000ULL,
          "DSLL supports the maximum six-bit shift");
    check(EeIntegerAlu::shiftLeftLogical64(0x1234U, 64U) == 0x1234U,
          "DSLL masks a shift amount of 64 to zero");
    check(EeIntegerAlu::shiftRightLogical64(
              0x8000000000000000ULL, 63U) == 1U,
          "DSRL shifts the 64-bit value logically");
    check(EeIntegerAlu::shiftRightLogical64(
              0x8000000000000000ULL, 64U) ==
              0x8000000000000000ULL,
          "DSRL masks a shift amount of 64 to zero");
    check(EeIntegerAlu::shiftRightArithmetic64(
              0x8000000000000000ULL, 32U) ==
              0xFFFFFFFF80000000ULL,
          "DSRA32 propagates sign across the 32-bit boundary");
    check(EeIntegerAlu::shiftRightArithmetic64(
              0x8000000000000000ULL, 63U) ==
              0xFFFFFFFFFFFFFFFFULL,
          "DSRA sign-fills the full 64-bit result");
    check(EeIntegerAlu::shiftRightArithmetic64(
              0x8000000000000000ULL, 64U) ==
              0x8000000000000000ULL,
          "DSRA masks a shift amount of 64 to zero");

    check(EeIntegerAlu::shiftLeftLogicalVariable32(1U, 31U) ==
              0xFFFFFFFF80000000ULL,
          "SLLV uses the low five bits and sign-extends the word");
    check(EeIntegerAlu::shiftLeftLogicalVariable32(1U, 32U) == 1U,
          "SLLV masks the variable shift count to five bits");
    check(EeIntegerAlu::shiftRightLogicalVariable32(0x80000000U, 1U) ==
              0x0000000040000000ULL,
          "SRLV shifts logically with a register-supplied count");
    check(EeIntegerAlu::shiftRightArithmeticVariable32(0x80000000U, 31U) ==
              0xFFFFFFFFFFFFFFFFULL,
          "SRAV propagates sign with the maximum word shift");
    check(EeIntegerAlu::shiftRightArithmeticVariable32(0x80000000U, 63U) ==
              0xFFFFFFFF80000000ULL,
          "SRAV masks the variable shift count to five bits");

    check(EeIntegerAlu::shiftLeftLogicalVariable64(1U, 63U) ==
              0x8000000000000000ULL,
          "DSLLV accepts the maximum six-bit shift");
    check(EeIntegerAlu::shiftLeftLogicalVariable64(0x1234U, 64U) == 0x1234U,
          "DSLLV masks the variable shift count to six bits");
    check(EeIntegerAlu::shiftRightLogicalVariable64(
              0x8000000000000000ULL, 63U) == 1U,
          "DSRLV shifts logically using all six count bits");
    check(EeIntegerAlu::shiftRightArithmeticVariable64(
              0x8000000000000000ULL, 63U) ==
              0xFFFFFFFFFFFFFFFFULL,
          "DSRAV sign-fills a variable shift of 63");
    check(EeIntegerAlu::shiftRightArithmeticVariable64(
              0x8000000000000000ULL, 64U) ==
              0x8000000000000000ULL,
          "DSRAV masks a variable shift count of 64 to zero");
}

void logical() {
    using droidsx2::core::ps2::EeIntegerAlu;
    constexpr std::uint64_t a = 0xF0F00FF0A55AA55AULL;
    constexpr std::uint64_t b = 0x0FF00FF05AA55AA5ULL;
    check(EeIntegerAlu::bitAnd(a, b) == 0x00F00FF000000000ULL, "AND result");
    check(EeIntegerAlu::bitOr(a, b) == 0xFFF00FF0FFFFFFFFULL, "OR result");
    check(EeIntegerAlu::bitXor(a, b) == 0xFF000000FFFFFFFFULL, "XOR result");
    check(EeIntegerAlu::bitNor(a, b) == 0x000FF00F00000000ULL, "NOR result");
}

void immediates() {
    using droidsx2::core::ps2::EeIntegerAlu;
    check(EeIntegerAlu::addUnsigned32(0x7FFFFFFFU, 1U) ==
              0xFFFFFFFF80000000ULL,
          "ADDU wraps at 32 bits and sign-extends the word result");
    check(EeIntegerAlu::addUnsigned32(0xFFFFFFFFU, 1U) == 0U,
          "ADDU wraps a full unsigned word to zero");
    check(EeIntegerAlu::subtractUnsigned32(0x80000000U, 1U) ==
              0x7FFFFFFFULL,
          "SUBU wraps at 32 bits and crosses to a positive result");
    check(EeIntegerAlu::subtractUnsigned32(0U, 1U) ==
              0xFFFFFFFFFFFFFFFFULL,
          "SUBU sign-extends a wrapped negative word");
    check(EeIntegerAlu::addImmediateUnsigned32(0x7FFFFFFFU, 1U) ==
              0xFFFFFFFF80000000ULL,
          "ADDIU wraps at 32 bits after a positive immediate");
    check(EeIntegerAlu::addImmediateUnsigned32(10U, 0xFFFDU) == 7U,
          "ADDIU sign-extends a negative immediate before word addition");

    check(EeIntegerAlu::addImmediateUnsigned(0x10U, 0xFFF0U) == 0U,
          "DADDIU negative immediate");
    check(EeIntegerAlu::addImmediateUnsigned(0U, 0x8000U) ==
              0xFFFFFFFFFFFF8000ULL,
          "DADDIU sign boundary");
    check(EeIntegerAlu::andImmediate(0xFFFFFFFFFFFFFFFFULL, 0x8001U) ==
              0x8001U,
          "ANDI zero extension");
    check(EeIntegerAlu::orImmediate(0x1234000000000000ULL, 0x8001U) ==
              0x1234000000008001ULL,
          "ORI result");
    check(EeIntegerAlu::xorImmediate(0x1234000000000000ULL, 0xFFFFU) ==
              0x123400000000FFFFULL,
          "XORI result");
    check(EeIntegerAlu::loadUpperImmediate(0xBFC0U) ==
              0xFFFFFFFFBFC00000ULL,
          "LUI sign extension");
    check(EeIntegerAlu::loadUpperImmediate(0x1234U) == 0x12340000ULL,
          "LUI positive immediate");
}
} // namespace

int main() {
    arithmetic();
    comparisons();
    shifts();
    logical();
    immediates();
    if (failures != 0) {
        std::cerr << failures << " EE integer ALU test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE integer ALU tests passed.\n";
    return 0;
}
