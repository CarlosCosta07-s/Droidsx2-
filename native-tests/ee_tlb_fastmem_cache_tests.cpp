#include "droidsx2/core/ps2/ee_tlb_fastmem_cache.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {

using namespace droidsx2::core::ps2;
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

struct Storage final {
    std::uint32_t count = 0U;
    std::array<std::uint32_t, 48> cacheEnabled0{};
    std::array<std::uint32_t, 48> cacheEnabled1{};
    std::array<std::uint32_t, 48> physicalBase0{};
    std::array<std::uint32_t, 48> physicalBase1{};
    std::array<std::uint32_t, 48> pageMaskBytes{};

    EeTlbFastmemTableView view() noexcept {
        return EeTlbFastmemTableView{
            &count,
            cacheEnabled0.data(),
            cacheEnabled1.data(),
            physicalBase0.data(),
            physicalBase1.data(),
            pageMaskBytes.data(),
            cacheEnabled0.size()
        };
    }
};

EeTlbCachePlan plan(
    std::uint32_t cache0,
    std::uint32_t cache1,
    std::uint32_t pfn0,
    std::uint32_t pfn1,
    std::uint32_t mask) {
    EeTlbCachePlan result{};
    result.enabled = true;
    result.cacheEnabled0 = cache0;
    result.cacheEnabled1 = cache1;
    result.physicalBase0 = pfn0;
    result.physicalBase1 = pfn1;
    result.pageMaskBytes = mask;
    return result;
}

EeTlbCacheKey keyFor(const EeTlbCachePlan& value) {
    return EeTlbCacheKey{
        value.physicalBase0,
        value.physicalBase1,
        value.pageMaskBytes
    };
}

void testAppendWritesOneSharedRecord() {
    Storage storage{};
    const EeTlbCachePlan record = plan(
        0xFFFFFFFFU, 0U, 0x00120000U, 0x00454000U, 0x00003FFFU);

    check(EeTlbFastmemTable::append(storage.view(), record),
          "append accepts an enabled cache record");
    check(storage.count == 1U,
          "append increases the authoritative host count exactly once");
    check(storage.cacheEnabled0[0] == 0xFFFFFFFFU &&
              storage.cacheEnabled1[0] == 0U,
          "append preserves both independent cache-enable masks");
    check(storage.physicalBase0[0] == 0x00120000U &&
              storage.physicalBase1[0] == 0x00454000U &&
              storage.pageMaskBytes[0] == 0x00003FFFU,
          "append preserves the PFN pair and expanded PageMask");
}

void testAppendRejectsDisabledAndFullTablesWithoutMutation() {
    Storage storage{};
    EeTlbCachePlan disabled{};
    check(!EeTlbFastmemTable::append(storage.view(), disabled),
          "disabled plans do not create a fastmem record");
    check(storage.count == 0U,
          "disabled plans leave the table count untouched");

    const EeTlbCachePlan record = plan(1U, 2U, 3U, 4U, 5U);
    for (std::size_t index = 0; index < storage.cacheEnabled0.size(); ++index) {
        storage.cacheEnabled0[index] = static_cast<std::uint32_t>(index + 10U);
    }
    storage.count = static_cast<std::uint32_t>(storage.cacheEnabled0.size());
    const auto before = storage.cacheEnabled0;
    check(!EeTlbFastmemTable::append(storage.view(), record),
          "a full 48-entry table rejects overflow");
    check(storage.count == storage.cacheEnabled0.size() &&
              storage.cacheEnabled0 == before,
          "overflow rejection does not mutate the full table");
}

void testRemoveCompactsAllParallelArraysInOrder() {
    Storage storage{};
    const auto first = plan(11U, 12U, 0x1000U, 0x2000U, 0x3FFFU);
    const auto middle = plan(21U, 22U, 0x3000U, 0x4000U, 0x7FFFU);
    const auto last = plan(31U, 32U, 0x5000U, 0x6000U, 0xFFFFU);

    const auto view = storage.view();
    check(EeTlbFastmemTable::append(view, first) &&
              EeTlbFastmemTable::append(view, middle) &&
              EeTlbFastmemTable::append(view, last),
          "three records append before compaction test");
    check(EeTlbFastmemTable::remove(view, keyFor(middle)),
          "remove handles a matching fastmem record");
    check(storage.count == 2U,
          "remove decrements count exactly once");
    check(storage.cacheEnabled0[0] == first.cacheEnabled0 &&
              storage.cacheEnabled1[0] == first.cacheEnabled1 &&
              storage.physicalBase0[0] == first.physicalBase0 &&
              storage.physicalBase1[0] == first.physicalBase1 &&
              storage.pageMaskBytes[0] == first.pageMaskBytes,
          "remove leaves records before the match unchanged");
    check(storage.cacheEnabled0[1] == last.cacheEnabled0 &&
              storage.cacheEnabled1[1] == last.cacheEnabled1 &&
              storage.physicalBase0[1] == last.physicalBase0 &&
              storage.physicalBase1[1] == last.physicalBase1 &&
              storage.pageMaskBytes[1] == last.pageMaskBytes,
          "remove compacts every parallel array while preserving order");
}

void testRemoveOfMissingKeyIsHandledWithoutMutation() {
    Storage storage{};
    const auto first = plan(7U, 8U, 0x1000U, 0x2000U, 0x3FFFU);
    const auto view = storage.view();
    check(EeTlbFastmemTable::append(view, first),
          "append record before missing-key test");

    const auto beforeCache0 = storage.cacheEnabled0;
    const auto beforeCache1 = storage.cacheEnabled1;
    const auto beforePfn0 = storage.physicalBase0;
    const auto beforePfn1 = storage.physicalBase1;
    const auto beforeMasks = storage.pageMaskBytes;
    check(EeTlbFastmemTable::remove(
              view, EeTlbCacheKey{0xDEAD0000U, 0xBEEF0000U, 0xFFFU}),
          "a valid table reports a completed lookup even when no key matches");
    check(storage.count == 1U &&
              storage.cacheEnabled0 == beforeCache0 &&
              storage.cacheEnabled1 == beforeCache1 &&
              storage.physicalBase0 == beforePfn0 &&
              storage.physicalBase1 == beforePfn1 &&
              storage.pageMaskBytes == beforeMasks,
          "missing-key lookup leaves all table state unchanged");
}

void testResetOnlyClearsCountAndPreservesBackingArrays() {
    Storage storage{};
    storage.count = 2U;
    storage.cacheEnabled0[0] = 0x11U;
    storage.cacheEnabled1[0] = 0x12U;
    storage.physicalBase0[0] = 0x13U;
    storage.physicalBase1[0] = 0x14U;
    storage.pageMaskBytes[0] = 0x15U;
    storage.cacheEnabled0[1] = 0x21U;
    storage.cacheEnabled1[1] = 0x22U;
    storage.physicalBase0[1] = 0x23U;
    storage.physicalBase1[1] = 0x24U;
    storage.pageMaskBytes[1] = 0x25U;

    const auto beforeCache0 = storage.cacheEnabled0;
    const auto beforeCache1 = storage.cacheEnabled1;
    const auto beforePfn0 = storage.physicalBase0;
    const auto beforePfn1 = storage.physicalBase1;
    const auto beforeMasks = storage.pageMaskBytes;

    check(EeTlbFastmemTable::reset(storage.view()),
          "reset accepts a valid shared fastmem table");
    check(storage.count == 0U,
          "reset clears the authoritative record count");
    check(storage.cacheEnabled0 == beforeCache0 &&
              storage.cacheEnabled1 == beforeCache1 &&
              storage.physicalBase0 == beforePfn0 &&
              storage.physicalBase1 == beforePfn1 &&
              storage.pageMaskBytes == beforeMasks,
          "reset preserves stale payload in every parallel array");

    const auto replacement = plan(
        0xFFFFFFFFU, 0U, 0x00700000U, 0x00800000U, 0x00000FFFU);
    check(EeTlbFastmemTable::append(storage.view(), replacement),
          "a reset table accepts a new fastmem record");
    check(storage.count == 1U &&
              storage.physicalBase0[0] == replacement.physicalBase0 &&
              storage.physicalBase1[0] == replacement.physicalBase1 &&
              storage.pageMaskBytes[0] == replacement.pageMaskBytes,
          "the next record is rebuilt at slot zero after reset");
}

void testResetRejectsInvalidViewWithoutMutation() {
    Storage storage{};
    storage.count = 3U;
    auto invalid = storage.view();
    invalid.pageMaskBytes = nullptr;

    check(!EeTlbFastmemTable::reset(invalid),
          "reset rejects an incomplete table view");
    check(storage.count == 3U,
          "invalid reset leaves the record count untouched");
}

void testInvalidViewsAndCorruptCountsAreRejected() {
    Storage storage{};
    auto invalid = storage.view();
    invalid.physicalBase1 = nullptr;
    check(!EeTlbFastmemTable::append(
              invalid, plan(1U, 2U, 3U, 4U, 5U)),
          "append rejects a view with a missing array");
    check(!EeTlbFastmemTable::remove(invalid, EeTlbCacheKey{}),
          "remove rejects a view with a missing array");

    auto corrupt = storage.view();
    storage.count = 49U;
    check(!EeTlbFastmemTable::remove(corrupt, EeTlbCacheKey{}),
          "remove rejects a count beyond the supplied capacity");
}

} // namespace

int main() {
    testAppendWritesOneSharedRecord();
    testAppendRejectsDisabledAndFullTablesWithoutMutation();
    testRemoveCompactsAllParallelArraysInOrder();
    testRemoveOfMissingKeyIsHandledWithoutMutation();
    testResetOnlyClearsCountAndPreservesBackingArrays();
    testResetRejectsInvalidViewWithoutMutation();
    testInvalidViewsAndCorruptCountsAreRejected();

    if (failures != 0) {
        std::cerr << failures << " fastmem table test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 fastmem table tests passed.\n";
    return 0;
}
