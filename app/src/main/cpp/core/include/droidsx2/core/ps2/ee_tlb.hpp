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
