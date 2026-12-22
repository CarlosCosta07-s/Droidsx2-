#include "droidsx2/core/ps2/ee_tlb.hpp"

#include <cstddef>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kPageMaskShift = 13U;
constexpr std::uint32_t kPageMaskField = 0xFFFU;
constexpr std::uint32_t kEntryHiAsidMask = 0xFFU;
constexpr std::uint32_t kEntryLoGlobal = 1U << 0U;
constexpr std::uint32_t kEntryLoValid = 1U << 1U;
constexpr std::uint32_t kEntryLoDirty = 1U << 2U;
constexpr std::uint32_t kEntryLoCacheShift = 3U;
constexpr std::uint32_t kEntryLoPfnShift = 6U;
constexpr std::uint32_t kEntryLoPfnMask = 0xFFFFFU;
constexpr std::uint32_t kEntryLoScratchpad = 1U << 31U;
constexpr std::uint32_t kEntryLoCacheMask = 0x7U << kEntryLoCacheShift;
constexpr std::uint32_t kCacheUncached = 2U;
constexpr std::uint32_t kCacheCached = 3U;
constexpr std::uint32_t kCacheWriteThrough = 7U;

constexpr std::uint32_t entryLoPfn(std::uint32_t entryLo) noexcept {
    return (entryLo >> kEntryLoPfnShift) & kEntryLoPfnMask;
}

constexpr std::uint8_t entryLoCacheMode(std::uint32_t entryLo) noexcept {
    return static_cast<std::uint8_t>((entryLo >> kEntryLoCacheShift) & 0x7U);
}

constexpr std::uint32_t countSetBits(std::uint32_t value) noexcept {
    std::uint32_t count = 0;
    while (value != 0U) {
        count += value & 1U;
        value >>= 1U;
    }
    return count;
}

constexpr bool isGlobal(const EeTlbEntry& entry) noexcept {
    return (entry.entryLo0 & kEntryLoGlobal) != 0U &&
           (entry.entryLo1 & kEntryLoGlobal) != 0U;
}
} // namespace

void EeTlb::reset() noexcept {
    entries_.fill(EeTlbEntry{});
}

bool EeTlb::decodePageMask(std::uint32_t rawPageMask,
                           std::uint32_t& pageMask,
                           std::uint32_t& pageShift) noexcept {
    pageMask = (rawPageMask >> kPageMaskShift) & kPageMaskField;

    // R5900 page masks are contiguous low-order ones (0, 3, 0xF, 0x3F, ...).
    if ((pageMask & (pageMask + 1U)) != 0U) {
        return false;
    }

    const std::uint32_t setBits = countSetBits(pageMask);
    if ((setBits & 1U) != 0U || setBits > 12U) {
        return false;
    }

    pageShift = 12U + setBits;
    return true;
}

bool EeTlb::tagMatches(const EeTlbEntry& entry,
                       std::uint32_t virtualAddress,
                       std::uint8_t asid,
                       std::uint32_t pageShift) noexcept {
    const bool scratchpad = (entry.entryLo0 & kEntryLoScratchpad) != 0U;
    const std::uint32_t pairShift = scratchpad ? 14U : pageShift + 1U;
    const std::uint32_t pairMask = ~((1U << pairShift) - 1U);
    if ((virtualAddress & pairMask) != (entry.entryHi & pairMask)) {
        return false;
    }

    return isGlobal(entry) ||
           static_cast<std::uint8_t>(entry.entryHi & kEntryHiAsidMask) == asid;
}

EeTlbEntry EeTlb::normalizeCacheModes(EeTlbEntry entry) noexcept {
    // The R5900 forces scratchpad mappings to cached mode in both halves.
    if ((entry.entryLo0 & kEntryLoScratchpad) != 0U) {
        entry.entryLo0 = (entry.entryLo0 & ~kEntryLoCacheMask) |
                         (kCacheCached << kEntryLoCacheShift);
        entry.entryLo1 = (entry.entryLo1 & ~kEntryLoCacheMask) |
                         (kCacheCached << kEntryLoCacheShift);
        return entry;
    }

    const auto normalizeCacheMode = [](std::uint32_t entryLo) noexcept {
        const std::uint32_t mode = (entryLo >> kEntryLoCacheShift) & 0x7U;
        if (mode == kCacheUncached || mode == kCacheCached || mode == kCacheWriteThrough) {
            return entryLo;
        }
        return (entryLo & ~kEntryLoCacheMask) |
               (kCacheUncached << kEntryLoCacheShift);
    };
    entry.entryLo0 = normalizeCacheMode(entry.entryLo0);
    entry.entryLo1 = normalizeCacheMode(entry.entryLo1);
    return entry;
}

bool EeTlb::buildMappingPlan(const EeTlbEntry& entry,
                              EeTlbMappingPlan& plan) noexcept {
    plan = {};

    std::uint32_t pageMask = 0;
    std::uint32_t pageShift = 0;
    if (!decodePageMask(entry.pageMask, pageMask, pageShift)) {
        return false;
    }

    // Match tlbs::VPN2(): PageMask affects both the pair's virtual base and
    // the number of 4 KiB pages covered by each EntryLo half.
    const std::uint32_t virtualBase =
        ((entry.entryHi >> 13U) & ~pageMask) << 13U;
    plan.virtualAddress = virtualBase;

    if ((entry.entryLo0 & kEntryLoScratchpad) != 0U) {
        // The reference runtime publishes SPR as one contiguous 16 KiB buffer;
        // EntryLo V bits and the ordinary page-pair size do not split it.
        plan.scratchpad = true;
        plan.scratchpadSizeBytes = 0x4000U;
        return true;
    }

    const std::uint32_t pagesPerHalf = 1U << (pageShift - 12U);
    const std::uint32_t virtualPageBase = virtualBase >> 12U;

    const auto appendValidHalf = [&plan, pageMask, pagesPerHalf](
                                     std::uint32_t entryLo,
                                     std::uint32_t virtualPage) noexcept {
        if ((entryLo & kEntryLoValid) == 0U) {
            return;
        }

        EeTlbMappingRange& range = plan.ranges[plan.rangeCount++];
        range.virtualAddress = virtualPage << 12U;
        range.physicalAddress =
            (entryLoPfn(entryLo) & ~pageMask) << 12U;
        range.pageCount = pagesPerHalf;
    };

    // Each range is a contiguous sequence of 4 KiB pages. Consumers must
    // preserve uint32_t wrap when expanding these ranges into page mappings.
    appendValidHalf(entry.entryLo0, virtualPageBase);
    appendValidHalf(entry.entryLo1, virtualPageBase + pagesPerHalf);
    return true;
}

bool EeTlb::visitMappingOperations(const EeTlbMappingPlan& plan,
                                     void* context,
                                     EeTlbMappingVisitor visitor) noexcept {
    constexpr std::uint32_t kPageSizeBytes = 0x1000U;
    constexpr std::uint32_t kScratchpadSizeBytes = 0x4000U;
    constexpr std::uint32_t kMaximumPagesPerRange = 4096U;

    if (visitor == nullptr || plan.rangeCount > plan.ranges.size()) {
        return false;
    }

    if (plan.scratchpad) {
        if (plan.rangeCount != 0U ||
            plan.scratchpadSizeBytes != kScratchpadSizeBytes) {
            return false;
        }

        visitor(context,
                static_cast<std::uint32_t>(EeTlbMappingOperationKind::Scratchpad),
                plan.virtualAddress,
                0U,
                plan.scratchpadSizeBytes);
        return true;
    }

    if (plan.scratchpadSizeBytes != 0U) {
        return false;
    }

    // Validate the entire plan before publishing any host-side operation.
    for (std::uint32_t rangeIndex = 0U;
         rangeIndex < plan.rangeCount;
         ++rangeIndex) {
        const EeTlbMappingRange& range = plan.ranges[rangeIndex];
        if (range.pageCount == 0U ||
            range.pageCount > kMaximumPagesPerRange) {
            return false;
        }
    }

    for (std::uint32_t rangeIndex = 0U;
         rangeIndex < plan.rangeCount;
         ++rangeIndex) {
        const EeTlbMappingRange& range = plan.ranges[rangeIndex];
        for (std::uint32_t pageIndex = 0U;
             pageIndex < range.pageCount;
             ++pageIndex) {
            // Unsigned arithmetic intentionally preserves the 32-bit wrap
            // that the previous host-side page expansion performed.
            const std::uint32_t pageOffset = pageIndex * kPageSizeBytes;
            visitor(context,
                    static_cast<std::uint32_t>(EeTlbMappingOperationKind::Page),
                    range.virtualAddress + pageOffset,
                    range.physicalAddress + pageOffset,
                    kPageSizeBytes);
        }
    }
    return true;
}

bool EeTlb::visitRestoreOperations(const EeTlbEntry* previousEntries,
                                   const EeTlbEntry* currentEntries,
                                   const bool* changedSlots,
                                   std::size_t entryCount,
                                   void* context,
                                   EeTlbRestoreVisitor visitor) noexcept {
    if (previousEntries == nullptr || currentEntries == nullptr ||
        changedSlots == nullptr || visitor == nullptr ||
        entryCount > kEntryCount) {
        return false;
    }

    // Restore order is observable: remove every changed old mapping first.
    for (std::size_t index = 0; index < entryCount; ++index) {
        if (changedSlots[index]) {
            visitor(context,
                    static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Unmap),
                    static_cast<std::uint32_t>(index),
                    previousEntries[index]);
        }
    }

    // Rebuild fastmem metadata for all live entries before publishing changes.
    for (std::size_t index = 0; index < entryCount; ++index) {
        visitor(context,
                static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Cache),
                static_cast<std::uint32_t>(index),
                currentEntries[index]);
        if (changedSlots[index]) {
            visitor(context,
                    static_cast<std::uint32_t>(EeTlbRestoreOperationKind::Map),
                    static_cast<std::uint32_t>(index),
                    currentEntries[index]);
        }
    }
    return true;
}

bool EeTlb::buildCacheKey(const EeTlbEntry& entry,
                           EeTlbCacheKey& key) noexcept {
    key = {};

    // ConvertPageMask counts every set bit above bit 12, including reserved
    // high bits; PFN alignment uses only the twelve-bit PageMask.Mask field.
    const std::uint32_t rawMaskBits = entry.pageMask >> kPageMaskShift;
    const std::uint32_t maskBitCount = countSetBits(rawMaskBits);
    if ((maskBitCount & 1U) != 0U || maskBitCount > 12U) {
        return false;
    }

    const std::uint32_t pageMask = rawMaskBits & kPageMaskField;
    key.physicalBase0 =
        (entryLoPfn(entry.entryLo0) & ~pageMask) << 12U;
    key.physicalBase1 =
        (entryLoPfn(entry.entryLo1) & ~pageMask) << 12U;
    key.pageMaskBytes = (1U << (12U + maskBitCount)) - 1U;
    return true;
}

bool EeTlb::buildCachePlan(const EeTlbEntry& entry,
                            EeTlbCachePlan& plan) noexcept {
    plan = {};

    // Match CacheTLBEntry's early exits: SPR is never cached and PageMask
    // conversion is skipped unless one valid half has C==3.
    if ((entry.entryLo0 & kEntryLoScratchpad) != 0U) {
        return true;
    }

    const bool valid0 = (entry.entryLo0 & kEntryLoValid) != 0U;
    const bool valid1 = (entry.entryLo1 & kEntryLoValid) != 0U;
    const bool cached0 = entryLoCacheMode(entry.entryLo0) == kCacheCached;
    const bool cached1 = entryLoCacheMode(entry.entryLo1) == kCacheCached;
    if (!((valid0 && cached0) || (valid1 && cached1))) {
        return true;
    }

    EeTlbCacheKey key{};
    if (!buildCacheKey(entry, key)) {
        return false;
    }

    plan.enabled = true;
    plan.cacheEnabled0 = cached0 ? ~std::uint32_t{0} : 0U;
    plan.cacheEnabled1 = cached1 ? ~std::uint32_t{0} : 0U;
    plan.physicalBase0 = key.physicalBase0;
    plan.physicalBase1 = key.physicalBase1;
    plan.pageMaskBytes = key.pageMaskBytes;
    return true;
}

bool EeTlb::writeIndexed(std::uint32_t index, const EeTlbEntry& entry) noexcept {
    if (index >= kEntryCount) {
        return false;
    }

    std::uint32_t pageMask = 0;
    std::uint32_t pageShift = 0;
    if (!decodePageMask(entry.pageMask, pageMask, pageShift)) {
        return false;
    }

    // A scratchpad entry is a single 16 KiB aligned mapping, not a normal page pair.
    if ((entry.entryLo0 & kEntryLoScratchpad) != 0U &&
        (entry.entryHi & 0x3F00U) != 0U) {
        return false;
    }

    entries_[index] = normalizeCacheModes(entry);
    return true;
}

bool EeTlb::readIndexed(std::uint32_t index, EeTlbEntry& entry) const noexcept {
    if (index >= kEntryCount) {
        return false;
    }
    entry = entries_[index];
    return true;
}

std::uint32_t EeTlb::probe(std::uint32_t virtualAddress, std::uint8_t asid) const noexcept {
    return probe(entries_.data(), entries_.size(), virtualAddress, asid);
}

std::uint32_t EeTlb::probe(const EeTlbEntry* entries,
                           std::size_t entryCount,
                           std::uint32_t virtualAddress,
                           std::uint8_t asid) const noexcept {
    if (entries == nullptr) {
        return kProbeFailure;
    }

    for (std::size_t index = 0; index < entryCount; ++index) {
        const auto& entry = entries[index];
        std::uint32_t pageMask = 0;
        std::uint32_t pageShift = 0;
        if (!decodePageMask(entry.pageMask, pageMask, pageShift)) {
            continue;
        }

        if (tagMatches(entry, virtualAddress, asid, pageShift)) {
            return static_cast<std::uint32_t>(index);
        }
    }
    return kProbeFailure;
}

EeTlbResult EeTlb::translate(std::uint32_t virtualAddress,
                             std::uint8_t asid,
                             EeTlbAccess access) const noexcept {
    for (std::uint32_t index = 0; index < kEntryCount; ++index) {
        const auto& entry = entries_[index];
        std::uint32_t pageMask = 0;
        std::uint32_t pageShift = 0;
        if (!decodePageMask(entry.pageMask, pageMask, pageShift) ||
            !tagMatches(entry, virtualAddress, asid, pageShift)) {
            continue;
        }

        if ((entry.entryLo0 & kEntryLoScratchpad) != 0U) {
            const std::uint32_t scratchOffset = virtualAddress & 0x3FFFU;
            return {EeTlbFault::None,
                    kScratchpadPhysicalBase + scratchOffset,
                    3U,
                    static_cast<std::uint8_t>(index),
                    true};
        }

        const std::uint32_t pageSize = 1U << pageShift;
        const bool oddPage = (virtualAddress & pageSize) != 0U;
        const std::uint32_t entryLo = oddPage ? entry.entryLo1 : entry.entryLo0;
        if ((entryLo & kEntryLoValid) == 0U) {
            return {EeTlbFault::Invalid, 0U, 0U,
                    static_cast<std::uint8_t>(index), false};
        }
        if (access == EeTlbAccess::Write && (entryLo & kEntryLoDirty) == 0U) {
            return {EeTlbFault::Modified, 0U, 0U,
                    static_cast<std::uint8_t>(index), false};
        }

        const std::uint32_t pfn = entryLoPfn(entryLo) & ~pageMask;
        const std::uint32_t physicalBase = pfn << 12U;
        const std::uint32_t pageOffset = virtualAddress & (pageSize - 1U);
        return {EeTlbFault::None,
                physicalBase + pageOffset,
                entryLoCacheMode(entryLo),
                static_cast<std::uint8_t>(index),
                false};
    }

    return {EeTlbFault::Miss, 0U, 0U, 0xFFU, false};
}

} // namespace droidsx2::core::ps2
