#include "droidsx2/core/ps2/ee_tlb_fastmem_cache.hpp"

#include <limits>

namespace droidsx2::core::ps2 {
namespace {

bool isValidView(const EeTlbFastmemTableView& table) noexcept {
    return table.count != nullptr &&
           table.cacheEnabled0 != nullptr &&
           table.cacheEnabled1 != nullptr &&
           table.physicalBase0 != nullptr &&
           table.physicalBase1 != nullptr &&
           table.pageMaskBytes != nullptr &&
           table.capacity != 0U &&
           table.capacity <= std::numeric_limits<std::uint32_t>::max();
}

} // namespace

bool EeTlbFastmemTable::reset(
    const EeTlbFastmemTableView& table) noexcept {
    if (!isValidView(table)) {
        return false;
    }

    // Match RestoreTLBMappings: invalidate all records by count only.
    // The reference leaves the parallel arrays' stale payloads untouched.
    *table.count = 0U;
    return true;
}

bool EeTlbFastmemTable::append(
    const EeTlbFastmemTableView& table,
    const EeTlbCachePlan& plan) noexcept {
    if (!isValidView(table) || !plan.enabled ||
        *table.count >= table.capacity) {
        return false;
    }

    const std::uint32_t index = *table.count;
    // Preserve the reference table's count-before-payload write ordering.
    *table.count = index + 1U;
    table.cacheEnabled0[index] = plan.cacheEnabled0;
    table.cacheEnabled1[index] = plan.cacheEnabled1;
    table.physicalBase0[index] = plan.physicalBase0;
    table.physicalBase1[index] = plan.physicalBase1;
    table.pageMaskBytes[index] = plan.pageMaskBytes;
    return true;
}

bool EeTlbFastmemTable::remove(
    const EeTlbFastmemTableView& table,
    const EeTlbCacheKey& key) noexcept {
    if (!isValidView(table) || *table.count > table.capacity) {
        return false;
    }

    for (std::uint32_t index = 0U; index < *table.count; ++index) {
        if (table.physicalBase0[index] != key.physicalBase0 ||
            table.physicalBase1[index] != key.physicalBase1 ||
            table.pageMaskBytes[index] != key.pageMaskBytes) {
            continue;
        }

        for (std::uint32_t next = index; next + 1U < *table.count; ++next) {
            table.cacheEnabled0[next] = table.cacheEnabled0[next + 1U];
            table.cacheEnabled1[next] = table.cacheEnabled1[next + 1U];
            table.physicalBase0[next] = table.physicalBase0[next + 1U];
            table.physicalBase1[next] = table.physicalBase1[next + 1U];
            table.pageMaskBytes[next] = table.pageMaskBytes[next + 1U];
        }
        --(*table.count);
        break;
    }

    return true;
}

} // namespace droidsx2::core::ps2
