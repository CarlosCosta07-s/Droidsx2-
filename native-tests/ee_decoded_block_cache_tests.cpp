#include "droidsx2/core/ps2/ee_decoded_block_cache.hpp"

#include <cstdint>
#include <iostream>

namespace {
using namespace droidsx2::core::ps2;

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << std::endl;
    }
}

void installMapping(EeCop0& cop0,
                    std::uint32_t index,
                    std::uint32_t virtualBase,
                    std::uint32_t physicalEven,
                    std::uint32_t physicalOdd) {
    constexpr std::uint32_t flags = (3U << 3U) | 0x6U; // Cached, valid, dirty.
    cop0.writeRegister(EeCop0::Index, index);
    cop0.writeRegister(EeCop0::PageMask, 0U);
    cop0.writeRegister(EeCop0::EntryHi, virtualBase);
    cop0.writeRegister(EeCop0::EntryLo0, (physicalEven << 6U) | flags);
    cop0.writeRegister(EeCop0::EntryLo1, (physicalOdd << 6U) | flags);
    check(cop0.tlbWriteIndexed(), "install a test TLB mapping for decoded code");
}

void testBranchDelaySlotIsIncludedInTheDecodedBlock() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlockCache cache;

    constexpr std::uint32_t physicalBase = 0x00100000U;
    constexpr std::uint32_t virtualBase = 0x80100000U;
    const std::uint32_t program[] = {
        0x2401002AU, // ADDIU r1,r0,42
        0x24220001U, // ADDIU r2,r1,1
        0x14220001U, // BNE r1,r2,+1
        0x24030007U, // branch delay slot
        0x34040055U  // not part of this block
    };
    for (std::size_t index = 0U; index < sizeof(program) / sizeof(program[0]); ++index) {
        check(memory.write32(physicalBase + static_cast<std::uint32_t>(index * 4U),
                             program[index]),
              "write the synthetic guest instruction stream");
    }

    const EeDecodedBlockResult first = cache.acquire(virtualBase, bus);
    check(first.status == EeDecodedBlockStatus::Decoded && first.block != nullptr,
          "first hot-block request decodes guest instructions");
    check(first.block != nullptr && first.block->instructionCount == 4U &&
              first.block->endPc == virtualBase + 16U &&
              first.block->hasDelaySlot &&
              first.block->delaySlotIndex == 3U &&
              first.block->instructions[3] == 0x24030007U,
          "decoded basic block includes branch and its architectural delay slot");

    const EeDecodedBlockResult second = cache.acquire(virtualBase, bus);
    check(second.status == EeDecodedBlockStatus::CacheHit && second.block != nullptr,
          "second request reuses a still-valid decoded block");
    const EeDecodedBlockCacheStats stats = cache.stats();
    check(stats.residentBlocks == 1U && stats.decodedBlocks == 1U &&
              stats.cacheHits == 1U,
          "decoded cache reports resident, decode and hit counters");
}

void testSelfModifyingCodeInvalidatesOnlyItsPage() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlockCache cache;

    constexpr std::uint32_t virtualBase = 0x80100000U;
    check(memory.write32(0x00100000U, 0x24010001U), "seed a one-instruction guest block");
    const EeDecodedBlockResult initial = cache.acquire(virtualBase, bus);
    check(initial.status == EeDecodedBlockStatus::Decoded && initial.block != nullptr,
          "decode initial self-modifying-code test block");

    check(bus.write32(virtualBase, 0x24020002U).succeeded(),
          "guest store updates its own code page");
    const EeDecodedBlockResult redecoded = cache.acquire(virtualBase, bus);
    check(redecoded.status == EeDecodedBlockStatus::Decoded &&
              redecoded.block != nullptr &&
              redecoded.block->instructions[0] == 0x24020002U,
          "page generation invalidates stale decoded opcode data");
    check(cache.stats().invalidatedBlocks == 1U,
          "self-modifying code contributes one invalidation");

    check(bus.write32(virtualBase + static_cast<std::uint32_t>(EeMemory::kCodePageSize),
                      0x24030003U).succeeded(),
          "store updates an adjacent code page");
    const EeDecodedBlockResult unaffected = cache.acquire(virtualBase, bus);
    check(unaffected.status == EeDecodedBlockStatus::CacheHit,
          "writing an adjacent page does not invalidate the cached block");
}

void testBranchDelayAcrossCodePageBoundary() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlockCache cache;

    constexpr std::uint32_t virtualBranchPc = 0x80101FFCU;
    check(memory.write32(0x00101FFCU, 0x14220001U),
          "write branch at the final word of a code page");
    check(memory.write32(0x00102000U, 0x24040004U),
          "write branch delay slot into the next code page");

    const EeDecodedBlockResult decoded = cache.acquire(virtualBranchPc, bus);
    check(decoded.status == EeDecodedBlockStatus::Decoded && decoded.block != nullptr,
          "decoder accepts a branch whose delay slot crosses the code-page boundary");
    check(decoded.block != nullptr && decoded.block->instructionCount == 2U &&
              decoded.block->pageStampCount == 2U &&
              decoded.block->delaySlotIndex == 1U &&
              decoded.block->endPc == virtualBranchPc + 8U,
          "cross-page delayed branch is protected by both code-page stamps");
}

void testTlbRemapInvalidatesDecodedBlock() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlockCache cache;

    constexpr std::uint32_t virtualBase = 0x00400000U;
    constexpr std::uint32_t firstOpcode = 0x24050005U;
    constexpr std::uint32_t secondOpcode = 0x24060006U;
    installMapping(cop0, 7U, virtualBase, 0x10U, 0x11U);
    check(memory.write32(0x00010000U, firstOpcode), "seed the first TLB-mapped code page");

    const EeDecodedBlockResult first = cache.acquire(virtualBase, bus);
    check(first.status == EeDecodedBlockStatus::Decoded && first.block != nullptr &&
              first.block->instructions[0] == firstOpcode,
          "cache decodes code through the first TLB physical mapping");

    installMapping(cop0, 7U, virtualBase, 0x20U, 0x21U);
    check(memory.write32(0x00020000U, secondOpcode), "seed code at the remapped physical page");

    const EeDecodedBlockResult remapped = cache.acquire(virtualBase, bus);
    check(remapped.status == EeDecodedBlockStatus::Decoded && remapped.block != nullptr &&
              remapped.block->instructions[0] == secondOpcode,
          "TLB physical remap invalidates and rebuilds the decoded block");
    check(cache.stats().invalidatedBlocks == 1U,
          "TLB remapping increments the decoded-cache invalidation counter");
}


void testPageIndexOnlyExaminesBlocksFromRequestedCodePage() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlockCache cache;

    constexpr std::uint32_t virtualBase = 0x80000000U;
    constexpr std::size_t pageCount = 24U;
    for (std::size_t page = 0U; page < pageCount; ++page) {
        const std::uint32_t physical = static_cast<std::uint32_t>(
            page * EeMemory::kCodePageSize);
        check(memory.write32(physical, 0U),
              "write a NOP at the start of an indexed code page");

        const std::uint32_t startPc = virtualBase + physical;
        const EeDecodedBlockResult decoded = cache.acquire(startPc, bus);
        check(decoded.status == EeDecodedBlockStatus::Decoded &&
                  decoded.block != nullptr,
              "decode a block on a distinct virtual code page");
    }

    check(cache.stats().residentBlocks == pageCount,
          "page-index test retains one decoded block per code page");
    check(cache.stats().candidateBlocksExamined == 0U,
          "page misses do not walk blocks belonging to other pages");

    constexpr std::size_t selectedPage = 13U;
    const std::uint32_t selectedPc = virtualBase +
        static_cast<std::uint32_t>(selectedPage * EeMemory::kCodePageSize);
    const EeDecodedBlockResult hit = cache.acquire(selectedPc, bus);
    check(hit.status == EeDecodedBlockStatus::CacheHit && hit.block != nullptr,
          "page index finds the selected resident block");
    check(cache.stats().candidateBlocksExamined == 1U,
          "page lookup examines only the one candidate in its page bucket");
}


void testPageIndexProbesPastTombstoneAfterBlockEviction() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlockCache cache;

    constexpr std::uint32_t virtualBase = 0x80000000U;
    constexpr std::size_t collidingPage = 128U;
    const auto writeNopPage = [&](std::size_t page) {
        const std::uint32_t physical = static_cast<std::uint32_t>(
            page * EeMemory::kCodePageSize);
        check(memory.write32(physical, 0U),
              "write a NOP into a page-index collision test page");
    };

    writeNopPage(0U);
    writeNopPage(collidingPage);
    check(cache.acquire(virtualBase, bus).status == EeDecodedBlockStatus::Decoded,
          "insert the first page in a shared hash bucket");
    const std::uint32_t collidingPc = virtualBase +
        static_cast<std::uint32_t>(collidingPage * EeMemory::kCodePageSize);
    check(cache.acquire(collidingPc, bus).status == EeDecodedBlockStatus::Decoded,
          "insert a second page with the same hash bucket");

    // Fill the remaining slots. The 65th block evicts page zero, leaving a
    // tombstone before the still-resident colliding page in the probe chain.
    for (std::size_t page = 1U; page <= 63U; ++page) {
        writeNopPage(page);
        const std::uint32_t pc = virtualBase +
            static_cast<std::uint32_t>(page * EeMemory::kCodePageSize);
        check(cache.acquire(pc, bus).status == EeDecodedBlockStatus::Decoded,
              "fill one additional indexed page");
    }

    check(cache.stats().residentBlocks == EeDecodedBlockCache::kCapacity &&
              cache.stats().evictedBlocks == 1U,
          "bounded cache evicts exactly one block after reaching capacity");
    const EeDecodedBlockResult hit = cache.acquire(collidingPc, bus);
    check(hit.status == EeDecodedBlockStatus::CacheHit && hit.block != nullptr,
          "lookup continues through a deleted page bucket to find a colliding resident page");
}

void testUnmappedCodeDoesNotEnterCache() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlockCache cache;

    const EeDecodedBlockResult failed = cache.acquire(0x00400000U, bus);
    check(failed.status == EeDecodedBlockStatus::CodePageUnavailable &&
              failed.block == nullptr,
          "unmapped virtual code is rejected before a cache entry is created");
    check(cache.stats().residentBlocks == 0U &&
              cache.stats().decodeFailures == 1U,
          "failed decode leaves no resident block and increments failure count");
}

} // namespace

int main() {
    testBranchDelaySlotIsIncludedInTheDecodedBlock();
    testSelfModifyingCodeInvalidatesOnlyItsPage();
    testBranchDelayAcrossCodePageBoundary();
    testTlbRemapInvalidatesDecodedBlock();
    testPageIndexOnlyExaminesBlocksFromRequestedCodePage();
    testPageIndexProbesPastTombstoneAfterBlockEviction();
    testUnmappedCodeDoesNotEnterCache();

    if (failures != 0) {
        std::cerr << failures << " EE decoded block cache test(s) failed." << std::endl;
        return 1;
    }
    std::cout << "All EE decoded block cache tests passed." << std::endl;
}
