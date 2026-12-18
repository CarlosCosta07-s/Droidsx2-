#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <cstdint>
#include <iostream>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void testCacheModeNormalization() {
    using namespace droidsx2::core::ps2;
    EeTlb tlb;
    EeTlbEntry ordinary{};
    ordinary.entryHi = 0x04000001U;
    ordinary.entryLo0 = (0x1U << 6U) | 0x6U; // Reserved C=0.
    ordinary.entryLo1 = (0x2U << 6U) | (1U << 3U) | 0x6U; // Reserved C=1.
    check(tlb.writeIndexed(4U, ordinary), "write entry with reserved cache modes");

    EeTlbEntry stored{};
    check(tlb.readIndexed(4U, stored), "read normalized TLB entry");
    check(((stored.entryLo0 >> 3U) & 0x7U) == 2U &&
              ((stored.entryLo1 >> 3U) & 0x7U) == 2U,
          "reserved cache modes fall back to uncached");

    EeTlbEntry scratch{};
    scratch.entryHi = 0x70000002U;
    scratch.entryLo0 = 1U << 31U;
    check(tlb.writeIndexed(5U, scratch), "write scratchpad entry for cache normalization");
    check(tlb.readIndexed(5U, stored), "read normalized scratchpad entry");
    check(((stored.entryLo0 >> 3U) & 0x7U) == 3U &&
              ((stored.entryLo1 >> 3U) & 0x7U) == 3U,
          "scratchpad entries use cached mode in both halves");
}

void testCop0TlbInstructions() {
    using namespace droidsx2::core::ps2;
    EeCop0 cop0;
    cop0.reset();
    check(cop0.readRegister(EeCop0::Random) == 47U, "Random reset value");
    check(cop0.readRegister(EeCop0::Status) == 0x70400004U, "EE Status reset value");
    check(cop0.readRegister(EeCop0::Config) == 0x00000440U, "EE Config reset value");

    check(cop0.writeRegister(EeCop0::Wired, 12U), "write Wired register");
    check(cop0.readRegister(EeCop0::Random) == 47U, "Wired write resets Random");
    for (int i = 0; i < 35; ++i) cop0.advanceRandom();
    check(cop0.readRegister(EeCop0::Random) == 12U, "Random decrements to Wired");
    cop0.advanceRandom();
    check(cop0.readRegister(EeCop0::Random) == 47U, "Random wraps to final TLB entry");
    check(!cop0.writeRegister(EeCop0::Random, 4U), "Random is read-only");

    check(cop0.writeRegister(EeCop0::Index, 6U), "write Index register");
    check(cop0.writeRegister(EeCop0::PageMask, 0x00006000U), "write PageMask register");
    check(cop0.writeRegister(EeCop0::EntryHi, 0x0040002AU), "write EntryHi register");
    check(cop0.writeRegister(EeCop0::EntryLo0, (0x10U << 6U) | (3U << 3U) | 0x6U),
          "write EntryLo0 register");
    check(cop0.writeRegister(EeCop0::EntryLo1, (0x11U << 6U) | (3U << 3U) | 0x6U),
          "write EntryLo1 register");
    check(cop0.tlbWriteIndexed(), "TLBWI writes selected entry");

    cop0.writeRegister(EeCop0::EntryHi, 0x00400099U);
    cop0.tlbProbe();
    check(cop0.readRegister(EeCop0::Index) == EeCop0::kIndexProbeFailure,
          "TLBP sets failure flag for mismatched ASID");
    cop0.writeRegister(EeCop0::EntryHi, 0x0040002AU);
    cop0.tlbProbe();
    check(cop0.readRegister(EeCop0::Index) == 6U, "TLBP returns matching entry index");

    cop0.writeRegister(EeCop0::Index, 6U);
    check(cop0.tlbRead(), "TLBR reads selected entry");
    check(cop0.readRegister(EeCop0::PageMask) == 0x00006000U, "TLBR restores PageMask");
    check(cop0.readRegister(EeCop0::EntryHi) == 0x0040002AU, "TLBR restores VPN2 and ASID");
    check(cop0.translate(0x00401234U, EeTlbAccess::Read).succeeded(),
          "COP0 TLB translation uses current EntryHi ASID");

    cop0.writeRegister(EeCop0::EntryHi, 0x0080002AU);
    cop0.writeRegister(EeCop0::EntryLo0, (0x20U << 6U) | 0x7U);
    cop0.writeRegister(EeCop0::EntryLo1, (0x21U << 6U) | 0x7U);
    for (int i = 0; i < 7; ++i) cop0.advanceRandom();
    check(cop0.readRegister(EeCop0::Random) == 40U, "Random reaches Wired-adjusted slot");
    check(cop0.tlbWriteRandom(), "TLBWR writes Random-selected entry");
    cop0.tlbProbe();
    check(cop0.readRegister(EeCop0::Index) == 40U, "TLBWR entry is visible to TLBP");

    cop0.writeRegister(EeCop0::Index, 48U);
    check(!cop0.tlbRead(), "TLBR rejects index outside the 48-entry bank");
    check(!cop0.tlbWriteIndexed(), "TLBWI rejects index outside the 48-entry bank");

    cop0.reset();
    check(cop0.readRegister(EeCop0::Random) == 47U &&
              cop0.readRegister(EeCop0::Wired) == 0U &&
              cop0.readRegister(EeCop0::Status) == 0x70400004U &&
              cop0.readRegister(EeCop0::Config) == 0x00000440U,
          "COP0 reset restores EE system defaults");
    check(cop0.tlb().probe(0x00400000U, 0x2AU) == EeTlb::kProbeFailure,
          "COP0 reset clears the attached TLB");
}
} // namespace

int main() {
    testCacheModeNormalization();
    testCop0TlbInstructions();
    if (failures != 0) {
        std::cerr << failures << " COP0 test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 COP0 tests passed.\n";
    return 0;
}
