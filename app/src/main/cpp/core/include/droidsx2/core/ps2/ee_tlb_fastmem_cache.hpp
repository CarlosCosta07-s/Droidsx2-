#pragma once

#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * Non-owning view of the runtime's fixed-size fastmem table.
 * The arrays remain allocated by the host so every existing reader observes
 * the same records; only insertion and removal policy move into Droidsx2.
 */
struct EeTlbFastmemTableView final {
    std::uint32_t* count = nullptr;
    std::uint32_t* cacheEnabled0 = nullptr;
    std::uint32_t* cacheEnabled1 = nullptr;
    std::uint32_t* physicalBase0 = nullptr;
    std::uint32_t* physicalBase1 = nullptr;
    std::uint32_t* pageMaskBytes = nullptr;
    std::size_t capacity = 0;
};

/**
 * Owns the fastmem table algorithms while operating directly on the host's
 * authoritative arrays. remove() returns true when the view was valid and the
 * lookup was completed, whether or not a matching record existed.
 */
class EeTlbFastmemTable final {
public:
    /** Reset visibility of all records by clearing count only; backing arrays remain untouched. */
    static bool reset(const EeTlbFastmemTableView& table) noexcept;

    static bool append(
        const EeTlbFastmemTableView& table,
        const EeTlbCachePlan& plan) noexcept;

    static bool remove(
        const EeTlbFastmemTableView& table,
        const EeTlbCacheKey& key) noexcept;
};

} // namespace droidsx2::core::ps2
