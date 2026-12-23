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
    if (failures != 0) {
        std::cerr << failures << " Droidsx2 MMI ALU test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 MMI ALU tests passed.\n";
    return 0;
}
