#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * R5900 TLB entry represented by the architectural COP0 register values.
 * PageMask, EntryHi and EntryLo fields use the raw 32-bit register encoding.
 */
struct EeTlbEntry final {
    std::uint32_t pageMask = 0;
    std::uint32_t entryHi = 0;
    std::uint32_t entryLo0 = 0;
    std::uint32_t entryLo1 = 0;
};

enum class EeTlbAccess : std::uint8_t {
    Read,
    Write,
    Execute
};

enum class EeTlbFault : std::uint8_t {
    None,
    Miss,
    Invalid,
    Modified
};

struct EeTlbResult final {
    EeTlbFault fault = EeTlbFault::Miss;
    std::uint32_t physicalAddress = 0;
    std::uint8_t cacheMode = 0;
    std::uint8_t index = 0xFF;
    bool scratchpad = false;

    constexpr bool succeeded() const noexcept { return fault == EeTlbFault::None; }
};

/**
 * A contiguous run of 4 KiB virtual pages published by one EntryLo half.
 * Page indices and page-address expansion preserve the runtime's 32-bit arithmetic.
 */
struct EeTlbMappingRange final {
    std::uint32_t virtualAddress = 0;
    std::uint32_t physicalAddress = 0;
    std::uint32_t pageCount = 0;
};

/**
 * Pure description of the host-visible effects needed to publish one TLB slot.
 * Scratchpad entries are represented as a single 16 KiB buffer mapping instead
 * of ordinary EntryLo page ranges.
 */
struct EeTlbMappingPlan final {
    bool scratchpad = false;
    std::uint32_t virtualAddress = 0;
    std::uint32_t scratchpadSizeBytes = 0;
    std::array<EeTlbMappingRange, 2> ranges{};
    std::uint8_t rangeCount = 0;
};

/** Operation kind passed to the mapping visitor: 0=4 KiB page, 1=scratchpad buffer. */
enum class EeTlbMappingOperationKind : std::uint32_t {
    Page = 0U,
    Scratchpad = 1U
};

/**
 * Receives one host-side mapping action. Page operations have a 0x1000 size;
 * scratchpad operations carry the complete contiguous buffer size.
 */
using EeTlbMappingVisitor = void (*)(void* context,
                                     std::uint32_t operationKind,
                                     std::uint32_t virtualAddress,
                                     std::uint32_t physicalAddress,
                                     std::uint32_t sizeBytes);

/** Ordered side effects emitted while restoring all active TLB slots. */
enum class EeTlbRestoreOperationKind : std::uint32_t {
    Unmap = 0U,
    Cache = 1U,
    Map = 2U
};

using EeTlbRestoreVisitor = void (*)(void* context,
                                     std::uint32_t operationKind,
                                     std::uint32_t entryIndex,
                                     const EeTlbEntry& entry);

/** Key used to find a matching fastmem record during TLB unmap. */
struct EeTlbCacheKey final {
    std::uint32_t physicalBase0 = 0;
    std::uint32_t physicalBase1 = 0;
    std::uint32_t pageMaskBytes = 0;
};

/**
 * Data consumed by the host fastmem/cache lookup table for one TLB slot.
 * The masks intentionally mirror the reference: each C bit is recorded even
 * if its V bit is clear, once the other half qualifies the entry for insertion.
 */
struct EeTlbCachePlan final {
    bool enabled = false;
    std::uint32_t cacheEnabled0 = 0;
    std::uint32_t cacheEnabled1 = 0;
    std::uint32_t physicalBase0 = 0;
    std::uint32_t physicalBase1 = 0;
    std::uint32_t pageMaskBytes = 0;
};

/** Owns the 48 architecturally visible R5900 TLB entries. */
class EeTlb final {
public:
    static constexpr std::uint32_t kEntryCount = 48;
    static constexpr std::uint32_t kProbeFailure = 0x80000000U;
    static constexpr std::uint32_t kScratchpadPhysicalBase = 0x70000000U;

    EeTlb() = default;

    void reset() noexcept;

    /** Normalize hardware cache-mode bits without validating or storing an entry. */
    static EeTlbEntry normalizeCacheModes(EeTlbEntry entry) noexcept;

    /**
     * Build the 4 KiB page ranges or 16 KiB scratchpad mapping for one raw
     * runtime entry. This is calculation only: it does not publish VTLB pages,
     * alter TLB state, or invalidate translated code.
     */
    static bool buildMappingPlan(const EeTlbEntry& entry,
                                 EeTlbMappingPlan& plan) noexcept;

    /**
     * Expand a validated plan into individual 4 KiB page operations, or one
     * 16 KiB scratchpad-buffer operation. The visitor performs host side
     * effects; Droidsx2 owns address expansion and 32-bit wrap semantics.
     */
    static bool visitMappingOperations(const EeTlbMappingPlan& plan,
                                       void* context,
                                       EeTlbMappingVisitor visitor) noexcept;

    /**
     * Reproduce RestoreTLBMappings ordering without owning host side effects:
     * unmap changed old slots, cache every new slot, then map changed slots.
     * changedSlots comes from the host's authoritative entry comparison.
     */
    static bool visitRestoreOperations(const EeTlbEntry* previousEntries,
                                       const EeTlbEntry* currentEntries,
                                       const bool* changedSlots,
                                       std::size_t entryCount,
                                       void* context,
                                       EeTlbRestoreVisitor visitor) noexcept;

    /**
     * Build the fastmem cache record. Unsupported PageMask on a cached entry
     * returns false so the runtime can retain the original fallback.
     */
    static bool buildCachePlan(const EeTlbEntry& entry,
                               EeTlbCachePlan& plan) noexcept;

    /** Build UnmapTLB's PFN/PageMask record key; false means host fallback. */
    static bool buildCacheKey(const EeTlbEntry& entry,
                              EeTlbCacheKey& key) noexcept;

    /** Rejects invalid PageMask encodings and out-of-range indices. */
    bool writeIndexed(std::uint32_t index, const EeTlbEntry& entry) noexcept;
    bool readIndexed(std::uint32_t index, EeTlbEntry& entry) const noexcept;

    /** TLBP-style tag lookup. The global bit is honored only when set in both EntryLo halves. */
    std::uint32_t probe(std::uint32_t virtualAddress, std::uint8_t asid) const noexcept;
    /** Probe a caller-owned snapshot, such as the live 48-entry runtime TLB. */
    std::uint32_t probe(const EeTlbEntry* entries,
                        std::size_t entryCount,
                        std::uint32_t virtualAddress,
                        std::uint8_t asid) const noexcept;

    /**
     * Translate a virtual address through the current TLB. This reports misses,
     * invalid pages and write-to-clean-page faults without silently accessing RAM.
     */
    EeTlbResult translate(
        std::uint32_t virtualAddress,
        std::uint8_t asid,
        EeTlbAccess access) const noexcept;

private:
    static bool decodePageMask(std::uint32_t rawPageMask,
                               std::uint32_t& pageMask,
                               std::uint32_t& pageShift) noexcept;
    static bool tagMatches(const EeTlbEntry& entry,
                           std::uint32_t virtualAddress,
                           std::uint8_t asid,
                           std::uint32_t pageShift) noexcept;

    std::array<EeTlbEntry, kEntryCount> entries_{};
};

} // namespace droidsx2::core::ps2
