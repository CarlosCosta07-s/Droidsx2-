#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <cstdint>
#include <iostream>

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void testNormalPairProducesTwoContiguousPageRanges() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00006000U; // Mask=3: four 4 KiB pages per half.
    entry.entryHi = 0x00407A2AU;
    entry.entryLo0 = (0x00123U << 6U) | (1U << 1U) | (1U << 2U);
    entry.entryLo1 = (0x00456U << 6U) | (1U << 1U);

    EeTlbMappingPlan plan{};
    check(EeTlb::buildMappingPlan(entry, plan),
          "normal PageMask produces a mapping plan");
    check(!plan.scratchpad && plan.scratchpadSizeBytes == 0U,
          "ordinary entries do not request a scratchpad buffer");
    check(plan.virtualAddress == 0x00400000U,
          "VPN2 is aligned to the complete page pair");
    check(plan.rangeCount == 2U,
          "both valid EntryLo halves produce ranges");

    check(plan.ranges[0].virtualAddress == 0x00400000U,
          "EntryLo0 maps the first half of the virtual pair");
    check(plan.ranges[0].physicalAddress == 0x00120000U,
          "EntryLo0 PFN is aligned by PageMask");
    check(plan.ranges[0].pageCount == 4U,
          "EntryLo0 maps four 4 KiB pages");

    check(plan.ranges[1].virtualAddress == 0x00404000U,
          "EntryLo1 starts immediately after EntryLo0");
    check(plan.ranges[1].physicalAddress == 0x00454000U,
          "EntryLo1 PFN is independently aligned by PageMask");
    check(plan.ranges[1].pageCount == 4U,
          "EntryLo1 maps four 4 KiB pages");
}

void testInvalidHalfIsNotPublished() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00006000U;
    entry.entryHi = 0x00800015U;
    entry.entryLo0 = (0x00080U << 6U) | (1U << 1U);
    entry.entryLo1 = (0x00090U << 6U); // V=0

    EeTlbMappingPlan plan{};
    check(EeTlb::buildMappingPlan(entry, plan),
          "one valid half still produces a mapping plan");
    check(plan.rangeCount == 1U,
          "invalid EntryLo1 is omitted from the mapping plan");
    check(plan.ranges[0].pageCount == 4U,
          "valid EntryLo0 keeps the full variable-sized page count");
}

void testBasePageMaskAndEmptyEntry() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.entryHi = 0x00ABC02AU;
    entry.entryLo0 = (0x00012U << 6U) | (1U << 1U);
    EeTlbMappingPlan plan{};
    check(EeTlb::buildMappingPlan(entry, plan),
          "zero PageMask is accepted");
    check(plan.rangeCount == 1U &&
              plan.ranges[0].virtualAddress == 0x00ABC000U &&
              plan.ranges[0].pageCount == 1U,
          "zero PageMask maps one 4 KiB page for the valid half");

    entry.entryLo0 = 0U;
    entry.entryLo1 = 0U;
    check(EeTlb::buildMappingPlan(entry, plan),
          "an entry with both halves invalid still has a valid empty plan");
    check(plan.rangeCount == 0U,
          "invalid halves do not create virtual page mappings");
}

void testLargestSupportedPageMask() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x01FFE000U; // Mask=0xFFF: 4096 pages per half.
    entry.entryHi = 0x20000000U;
    entry.entryLo0 = (0xABC00U << 6U) | (1U << 1U);
    EeTlbMappingPlan plan{};

    check(EeTlb::buildMappingPlan(entry, plan),
          "largest supported even-contiguous PageMask is accepted");
    check(plan.rangeCount == 1U && plan.ranges[0].pageCount == 4096U,
          "large pages are represented as one 4096-page range, not expanded");
    check(plan.ranges[0].virtualAddress == 0x20000000U,
          "large page range starts at the PageMask-aligned VPN2");
    check(plan.ranges[0].physicalAddress == 0xABC00000U,
          "large page PFN is aligned to the full PageMask");
}

void testScratchpadUsesSingleSixteenKiBMapping() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.entryHi = 0x7000002AU;
    entry.entryLo0 = (1U << 31U); // S=1; V is intentionally clear.
    entry.entryLo1 = (0x00010U << 6U) | (1U << 1U);

    EeTlbMappingPlan plan{};
    check(EeTlb::buildMappingPlan(entry, plan),
          "scratchpad entry produces a mapping plan");
    check(plan.scratchpad,
          "EntryLo0.S selects the scratchpad mapping path");
    check(plan.virtualAddress == 0x70000000U,
          "scratchpad uses the PageMask-adjusted VPN2 address");
    check(plan.scratchpadSizeBytes == 0x4000U,
          "scratchpad is represented as one contiguous 16 KiB buffer");
    check(plan.rangeCount == 0U,
          "scratchpad is not split into ordinary EntryLo page ranges");
}

void testInvalidPageMaskClearsPlanAndFails() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00002000U; // One set bit is not a supported page pair.
    entry.entryLo0 = (1U << 1U);

    EeTlbMappingPlan plan{};
    plan.scratchpad = true;
    plan.rangeCount = 1U;
    check(!EeTlb::buildMappingPlan(entry, plan),
          "non-contiguous/odd-bit PageMask is rejected");
    check(!plan.scratchpad && plan.rangeCount == 0U &&
              plan.scratchpadSizeBytes == 0U,
          "failed planning leaves a cleared output plan");
}

} // namespace

int main() {
    testNormalPairProducesTwoContiguousPageRanges();
    testInvalidHalfIsNotPublished();
    testBasePageMaskAndEmptyEntry();
    testLargestSupportedPageMask();
    testScratchpadUsesSingleSixteenKiBMapping();
    testInvalidPageMaskClearsPlanAndFails();

    if (failures != 0) {
        std::cerr << failures << " TLB mapping plan test(s) failed\n";
        return 1;
    }

    std::cout << "All TLB mapping plan tests passed\n";
    return 0;
}
