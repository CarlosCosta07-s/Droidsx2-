#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>

namespace {

int failures = 0;

struct CapturedMappingOperation final {
    std::uint32_t kind = 0U;
    std::uint32_t virtualAddress = 0U;
    std::uint32_t physicalAddress = 0U;
    std::uint32_t sizeBytes = 0U;
};

struct MappingOperationCapture final {
    std::array<CapturedMappingOperation, 16> operations{};
    std::size_t count = 0U;
    bool overflow = false;
};

void captureMappingOperation(void* context,
                              std::uint32_t kind,
                              std::uint32_t virtualAddress,
                              std::uint32_t physicalAddress,
                              std::uint32_t sizeBytes) {
    auto& capture = *static_cast<MappingOperationCapture*>(context);
    if (capture.count >= capture.operations.size()) {
        capture.overflow = true;
        return;
    }
    capture.operations[capture.count++] = {
        kind, virtualAddress, physicalAddress, sizeBytes
    };
}

struct CapturedRestoreOperation final {
    std::uint32_t kind = 0U;
    std::uint32_t index = 0U;
    droidsx2::core::ps2::EeTlbEntry entry{};
};

struct RestoreOperationCapture final {
    std::array<CapturedRestoreOperation, 16> operations{};
    std::size_t count = 0U;
    bool overflow = false;
};

void captureRestoreOperation(void* context,
                             std::uint32_t kind,
                             std::uint32_t index,
                             const droidsx2::core::ps2::EeTlbEntry& entry) {
    auto& capture = *static_cast<RestoreOperationCapture*>(context);
    if (capture.count >= capture.operations.size()) {
        capture.overflow = true;
        return;
    }
    capture.operations[capture.count++] = {kind, index, entry};
}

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

void testVirtualPageRangeReachesFourGiBBoundary() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00006000U; // Four 4 KiB pages per half.
    entry.entryHi = 0xFFFF8000U; // Last 32 KiB pair in the 32-bit address space.
    entry.entryLo0 = (0x00100U << 6U) | (1U << 1U);
    entry.entryLo1 = (0x00200U << 6U) | (1U << 1U);

    EeTlbMappingPlan plan{};
    check(EeTlb::buildMappingPlan(entry, plan),
          "top-of-address-space pair produces a mapping plan");
    check(plan.virtualAddress == 0xFFFF8000U,
          "VPN2 stays aligned at the highest pair");
    check(plan.rangeCount == 2U,
          "both halves are retained up to the 4 GiB boundary");
    check(plan.ranges[0].virtualAddress == 0xFFFF8000U &&
              plan.ranges[0].pageCount == 4U,
          "EntryLo0 covers its four final high pages");
    check(plan.ranges[1].virtualAddress == 0xFFFFC000U &&
              plan.ranges[1].pageCount == 4U,
          "EntryLo1 reaches the final page at 0xFFFFF000");
}


void testLargestSupportedPageMask() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x01FFE000U; // Mask=0xFFF: 4096 pages per half.
    entry.entryHi = 0x20000000U;
    entry.entryLo0 = (0xABCDEU << 6U) | (1U << 1U);
    EeTlbMappingPlan plan{};

    check(EeTlb::buildMappingPlan(entry, plan),
          "largest supported even-contiguous PageMask is accepted");
    check(plan.rangeCount == 1U && plan.ranges[0].pageCount == 4096U,
          "large pages are represented as one 4096-page range, not expanded");
    check(plan.ranges[0].virtualAddress == 0x20000000U,
          "large page range starts at the PageMask-aligned VPN2");
    check(plan.ranges[0].physicalAddress == 0xAB000000U,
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

void testVisitorExpandsRangesIntoOrderedFourKiBOperations() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00006000U; // Four pages per half.
    entry.entryHi = 0x00407A2AU;
    entry.entryLo0 = (0x00123U << 6U) | (1U << 1U);
    entry.entryLo1 = (0x00456U << 6U) | (1U << 1U);

    EeTlbMappingPlan plan{};
    MappingOperationCapture capture{};
    check(EeTlb::buildMappingPlan(entry, plan),
          "visitor fixture builds a valid mapping plan");
    check(EeTlb::visitMappingOperations(plan, &capture, captureMappingOperation),
          "visitor accepts a valid page mapping plan");
    check(!capture.overflow && capture.count == 8U,
          "visitor emits one operation for each of eight 4 KiB pages");

    check(capture.operations[0].kind == 0U &&
              capture.operations[0].virtualAddress == 0x00400000U &&
              capture.operations[0].physicalAddress == 0x00120000U &&
              capture.operations[0].sizeBytes == 0x1000U,
          "first operation maps the first EntryLo0 page");
    check(capture.operations[3].virtualAddress == 0x00403000U &&
              capture.operations[3].physicalAddress == 0x00123000U,
          "EntryLo0 operations advance virtual and physical addresses by 4 KiB");
    check(capture.operations[4].virtualAddress == 0x00404000U &&
              capture.operations[4].physicalAddress == 0x00454000U,
          "EntryLo1 operations follow EntryLo0 in plan order");
    check(capture.operations[7].virtualAddress == 0x00407000U &&
              capture.operations[7].physicalAddress == 0x00457000U,
          "last operation reaches the final EntryLo1 page");
}

void testVisitorPreservesUnsignedThirtyTwoBitWrap() {
    using namespace droidsx2::core::ps2;

    EeTlbMappingPlan plan{};
    plan.rangeCount = 1U;
    plan.ranges[0] = {0xFFFFF000U, 0xFFFFF000U, 3U};

    MappingOperationCapture capture{};
    check(EeTlb::visitMappingOperations(plan, &capture, captureMappingOperation),
          "visitor accepts a valid range at the end of 32-bit space");
    check(capture.count == 3U,
          "visitor emits every page across the 32-bit boundary");
    check(capture.operations[0].virtualAddress == 0xFFFFF000U &&
              capture.operations[1].virtualAddress == 0x00000000U &&
              capture.operations[2].virtualAddress == 0x00001000U,
          "virtual addresses wrap using unsigned 32-bit arithmetic");
    check(capture.operations[0].physicalAddress == 0xFFFFF000U &&
              capture.operations[1].physicalAddress == 0x00000000U &&
              capture.operations[2].physicalAddress == 0x00001000U,
          "physical addresses preserve the same unsigned wrap");
}

void testVisitorEmitsOneScratchpadBufferOperation() {
    using namespace droidsx2::core::ps2;

    EeTlbMappingPlan plan{};
    plan.scratchpad = true;
    plan.virtualAddress = 0x70000000U;
    plan.scratchpadSizeBytes = 0x4000U;

    MappingOperationCapture capture{};
    check(EeTlb::visitMappingOperations(plan, &capture, captureMappingOperation),
          "visitor accepts a complete scratchpad operation");
    check(capture.count == 1U && !capture.overflow,
          "scratchpad is emitted as one operation instead of page callbacks");
    check(capture.operations[0].kind == 1U &&
              capture.operations[0].virtualAddress == 0x70000000U &&
              capture.operations[0].physicalAddress == 0U &&
              capture.operations[0].sizeBytes == 0x4000U,
          "scratchpad callback carries the original base and 16 KiB size");
}

void testVisitorRejectsInvalidPlansBeforeCallingHost() {
    using namespace droidsx2::core::ps2;

    EeTlbMappingPlan plan{};
    plan.rangeCount = 1U;
    plan.ranges[0] = {0x1000U, 0x2000U, 4097U};
    MappingOperationCapture capture{};
    check(!EeTlb::visitMappingOperations(plan, &capture, captureMappingOperation),
          "visitor rejects a range larger than the maximum supported half");
    check(capture.count == 0U,
          "invalid plans do not partially publish host operations");

    plan = {};
    check(!EeTlb::visitMappingOperations(plan, &capture, nullptr),
          "visitor rejects a null callback");
    check(capture.count == 0U,
          "null callbacks never mutate the host mapping");
}

void testCacheKeyMatchesUnmapComparisonFields() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00006000U;
    entry.entryLo0 = 0x00123U << 6U;
    entry.entryLo1 = 0x00456U << 6U;
    EeTlbCacheKey key{};
    check(EeTlb::buildCacheKey(entry, key),
          "valid PageMask builds a cache-removal key");
    check(key.physicalBase0 == 0x00120000U &&
              key.physicalBase1 == 0x00454000U,
          "cache key matches UnmapTLB PFN alignment");
    check(key.pageMaskBytes == 0x00003FFFU,
          "cache key matches fastmem's expanded PageMask");
}

void testCacheKeyRetainsPopcountSemanticsAndRejectsInvalidCounts() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x0000A000U; // Non-contiguous mask with even popcount.
    entry.entryLo0 = 0x00123U << 6U;
    EeTlbCacheKey key{};
    check(EeTlb::buildCacheKey(entry, key),
          "even non-contiguous mask remains valid for the cache key");
    check(key.pageMaskBytes == 0x00003FFFU &&
              key.physicalBase0 == 0x00122000U,
          "cache key separates count-derived size from PFN alignment");

    entry.pageMask = 0x00002000U; // Odd count triggers the reference assertion.
    check(!EeTlb::buildCacheKey(entry, key),
          "odd PageMask count delegates to the host fallback");
    check(key.physicalBase0 == 0U && key.physicalBase1 == 0U &&
              key.pageMaskBytes == 0U,
          "failed cache key leaves a cleared output record");
}

void testCachePlanMatchesCacheEntryContract() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00006000U;
    entry.entryHi = 0x0123402AU;
    entry.entryLo0 = (0x00123U << 6U) | (3U << 3U) | (1U << 1U);
    entry.entryLo1 = (0x00456U << 6U) | (2U << 3U) | (1U << 1U);

    EeTlbCachePlan plan{};
    check(EeTlb::buildCachePlan(entry, plan) && plan.enabled,
          "valid C=3 half inserts a fastmem record");
    check(plan.cacheEnabled0 == 0xFFFFFFFFU && plan.cacheEnabled1 == 0U,
          "cache masks reflect each EntryLo C field");
    check(plan.physicalBase0 == 0x00120000U &&
              plan.physicalBase1 == 0x00454000U,
          "cache PFNs are aligned by PageMask");
    check(plan.pageMaskBytes == 0x00003FFFU,
          "PageMask expands to the reference byte mask");
}

void testCachePlanPreservesCBitWithoutValidityMasking() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.entryLo0 = (0x00011U << 6U) | (3U << 3U); // C=3, V=0.
    entry.entryLo1 = (0x00022U << 6U) | (3U << 3U) | (1U << 1U);

    EeTlbCachePlan plan{};
    check(EeTlb::buildCachePlan(entry, plan) && plan.enabled,
          "one valid cached half enables insertion");
    check(plan.cacheEnabled0 == 0xFFFFFFFFU &&
              plan.cacheEnabled1 == 0xFFFFFFFFU,
          "both masks preserve C bits even when one V bit is clear");
}

void testCachePlanEarlyExitAndScratchpad() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00002000U; // Invalid, but no valid cached half.
    entry.entryLo0 = (3U << 3U); // C=3, V=0.
    EeTlbCachePlan plan{};
    check(EeTlb::buildCachePlan(entry, plan) && !plan.enabled,
          "no eligible half exits before PageMask conversion");

    entry.entryLo1 = (3U << 3U) | (1U << 1U);
    entry.entryLo0 |= (1U << 31U);
    check(EeTlb::buildCachePlan(entry, plan) && !plan.enabled,
          "scratchpad entries do not enter the fastmem cache table");
}

void testCachePlanUsesReferencePopcountForNonContiguousMasks() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x0000A000U; // Mask bits 0 and 2; popcount is two.
    entry.entryLo0 = (0x00123U << 6U) | (3U << 3U) | (1U << 1U);

    EeTlbCachePlan plan{};
    check(EeTlb::buildCachePlan(entry, plan) && plan.enabled,
          "even non-contiguous PageMask follows CacheTLBEntry popcount behavior");
    check(plan.pageMaskBytes == 0x00003FFFU,
          "non-contiguous cache mask uses the count-derived byte mask");
    check(plan.physicalBase0 == 0x00122000U,
          "physical PFN alignment still uses the raw PageMask bits");
}

void testCachePlanRejectsAssertOnlyMaskEncodingsToHostFallback() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x00002000U; // One set bit: reference ConvertPageMask asserts.
    entry.entryLo0 = (0x00123U << 6U) | (3U << 3U) | (1U << 1U);

    EeTlbCachePlan plan{};
    check(!EeTlb::buildCachePlan(entry, plan),
          "odd PageMask popcount is delegated to the original host fallback");
    check(!plan.enabled,
          "failed cache planning does not publish an incomplete record");
}

void testCachePlanLargestPageMask() {
    using namespace droidsx2::core::ps2;

    EeTlbEntry entry{};
    entry.pageMask = 0x01FFE000U;
    entry.entryLo0 = (0xABCDEU << 6U) | (3U << 3U) | (1U << 1U);
    EeTlbCachePlan plan{};
    check(EeTlb::buildCachePlan(entry, plan) && plan.enabled,
          "largest supported cached PageMask is accepted");
    check(plan.pageMaskBytes == 0x00FFFFFFU &&
              plan.physicalBase0 == 0xAB000000U,
          "large cached pages preserve byte-mask and PFN alignment");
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


void testRestoreVisitorPreservesReferenceOperationOrder() {
    using namespace droidsx2::core::ps2;

    const std::array<EeTlbEntry, 3> previous{{
        {0x00006000U, 0x10001001U, 0x00001006U, 0x00002006U},
        {0x00000000U, 0x20002002U, 0x00003006U, 0x00004006U},
        {0x00006000U, 0x30003003U, 0x00005006U, 0x00006006U}
    }};
    const std::array<EeTlbEntry, 3> current{{
        {0x00006000U, 0x11001001U, 0x00011006U, 0x00012006U},
        {0x00000000U, 0x20002002U, 0x00003006U, 0x00004006U},
        {0x00006000U, 0x33003003U, 0x00035006U, 0x00036006U}
    }};
    const std::array<bool, 3> changed{{true, false, true}};

    RestoreOperationCapture capture{};
    check(EeTlb::visitRestoreOperations(
              previous.data(), current.data(), changed.data(),
              previous.size(), &capture, captureRestoreOperation),
          "restore visitor accepts a complete set of slot snapshots");
    check(capture.count == 7U && !capture.overflow,
          "restore visitor emits two unmaps, three cache rebuilds and two maps");

    check(capture.operations[0].kind ==
              static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Unmap) &&
              capture.operations[0].index == 0U &&
              capture.operations[0].entry.entryHi == previous[0].entryHi,
          "first phase unmaps the first changed old slot");
    check(capture.operations[1].kind ==
              static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Unmap) &&
              capture.operations[1].index == 2U &&
              capture.operations[1].entry.entryHi == previous[2].entryHi,
          "all changed old slots are unmapped before cache rebuilding");

    check(capture.operations[2].kind ==
              static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Cache) &&
              capture.operations[2].index == 0U &&
              capture.operations[2].entry.entryHi == current[0].entryHi,
          "cache rebuilding starts with current slot zero");
    check(capture.operations[3].kind ==
              static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Map) &&
              capture.operations[3].index == 0U &&
              capture.operations[3].entry.entryHi == current[0].entryHi,
          "changed slot zero is mapped after its cache record is rebuilt");
    check(capture.operations[4].kind ==
              static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Cache) &&
              capture.operations[4].index == 1U,
          "unchanged slots still rebuild their cache records");
    check(capture.operations[5].kind ==
              static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Cache) &&
              capture.operations[5].index == 2U,
          "cache rebuilding visits every current slot in index order");
    check(capture.operations[6].kind ==
              static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Map) &&
              capture.operations[6].index == 2U &&
              capture.operations[6].entry.entryHi == current[2].entryHi,
          "the final changed slot is mapped after the full unmap phase");
}

void testRestoreVisitorRejectsInvalidInputsWithoutCallbacks() {
    using namespace droidsx2::core::ps2;

    std::array<EeTlbEntry, 1> previous{};
    std::array<EeTlbEntry, 1> current{};
    std::array<bool, 1> changed{};
    RestoreOperationCapture capture{};

    check(!EeTlb::visitRestoreOperations(
              nullptr, current.data(), changed.data(), 1U,
              &capture, captureRestoreOperation),
          "restore visitor rejects a missing previous snapshot");
    check(!EeTlb::visitRestoreOperations(
              previous.data(), current.data(), changed.data(),
              EeTlb::kEntryCount + 1U, &capture, captureRestoreOperation),
          "restore visitor rejects a slot count beyond the hardware TLB");
    check(!EeTlb::visitRestoreOperations(
              previous.data(), current.data(), changed.data(), 1U,
              &capture, nullptr),
          "restore visitor rejects a missing callback");
    check(capture.count == 0U,
          "invalid restore requests do not emit partial host effects");
}

} // namespace

int main() {
    testNormalPairProducesTwoContiguousPageRanges();
    testInvalidHalfIsNotPublished();
    testBasePageMaskAndEmptyEntry();
    testLargestSupportedPageMask();
    testVirtualPageRangeReachesFourGiBBoundary();
    testScratchpadUsesSingleSixteenKiBMapping();
    testVisitorExpandsRangesIntoOrderedFourKiBOperations();
    testVisitorPreservesUnsignedThirtyTwoBitWrap();
    testVisitorEmitsOneScratchpadBufferOperation();
    testVisitorRejectsInvalidPlansBeforeCallingHost();
    testRestoreVisitorPreservesReferenceOperationOrder();
    testRestoreVisitorRejectsInvalidInputsWithoutCallbacks();
    testCacheKeyMatchesUnmapComparisonFields();
    testCacheKeyRetainsPopcountSemanticsAndRejectsInvalidCounts();
    testCachePlanMatchesCacheEntryContract();
    testCachePlanPreservesCBitWithoutValidityMasking();
    testCachePlanEarlyExitAndScratchpad();
    testCachePlanLargestPageMask();
    testCachePlanUsesReferencePopcountForNonContiguousMasks();
    testCachePlanRejectsAssertOnlyMaskEncodingsToHostFallback();
    testInvalidPageMaskClearsPlanAndFails();

    if (failures != 0) {
        std::cerr << failures << " TLB mapping plan test(s) failed\n";
        return 1;
    }

    std::cout << "All TLB mapping plan tests passed\n";
    return 0;
}
