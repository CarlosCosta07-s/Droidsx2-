#pragma once

#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace droidsx2::core::ps2 {

enum class EeDecodedBlockStatus : std::uint8_t {
    CacheHit,
    Decoded,
    CodePageUnavailable,
    FetchFault,
    TooManyCodePages,
    InstructionLimitBeforeDelaySlot
};

struct EeDecodedBlock final {
    static constexpr std::uint16_t kNoDelaySlot = 0xFFFFU;

    bool valid = false;
    bool endsWithControlFlow = false;
    bool terminatesBlockWithoutDelaySlot = false;
    bool hasDelaySlot = false;
    std::uint32_t startPc = 0U;
    std::uint32_t endPc = 0U;
    std::uint16_t instructionCount = 0U;
    std::uint16_t delaySlotIndex = kNoDelaySlot;
    std::uint8_t pageStampCount = 0U;
    std::array<std::uint32_t, 64U> instructions{};
    std::array<EeCodePageStamp, 2U> pageStamps{};
};

struct EeDecodedBlockCacheStats final {
    std::uint32_t residentBlocks = 0U;
    std::uint32_t cacheHits = 0U;
    std::uint32_t decodedBlocks = 0U;
    std::uint32_t invalidatedBlocks = 0U;
    std::uint32_t evictedBlocks = 0U;
    std::uint32_t decodeFailures = 0U;
};

struct EeDecodedBlockResult final {
    EeDecodedBlockStatus status = EeDecodedBlockStatus::FetchFault;
    const EeDecodedBlock* block = nullptr;
};

/**
 * Bounded cache of decoded guest instruction blocks.
 *
 * It stores guest opcodes only; it does not emit or execute host machine code.
 * Each resident block is guarded by code-page generations and current TLB
 * mappings so self-modifying code and remapped virtual pages cannot go stale.
 */
class EeDecodedBlockCache final {
public:
    static constexpr std::size_t kCapacity = 64U;
    static constexpr std::size_t kMaximumInstructions = 64U;
    static constexpr std::size_t kMaximumCodePages = 2U;

    EeDecodedBlockResult acquire(std::uint32_t startPc,
                                 const EeMemoryBus& bus) noexcept {
        std::size_t replacementIndex = nextReplacement_;

        for (std::size_t index = 0U; index < blocks_.size(); ++index) {
            EeDecodedBlock& block = blocks_[index];
            if (!block.valid || block.startPc != startPc) {
                continue;
            }

            if (isCurrent(block, bus)) {
                increment(stats_.cacheHits);
                return {EeDecodedBlockStatus::CacheHit, &block};
            }

            block.valid = false;
            increment(stats_.invalidatedBlocks);
            replacementIndex = index;
            break;
        }

        EeDecodedBlock candidate{};
        const EeDecodedBlockStatus decodeStatus = decode(startPc, bus, candidate);
        if (decodeStatus != EeDecodedBlockStatus::Decoded) {
            increment(stats_.decodeFailures);
            return {decodeStatus, nullptr};
        }

        EeDecodedBlock& destination = blocks_[replacementIndex];
        if (destination.valid) {
            increment(stats_.evictedBlocks);
        }
        destination = candidate;
        destination.valid = true;
        nextReplacement_ = (replacementIndex + 1U) % blocks_.size();
        increment(stats_.decodedBlocks);
        return {EeDecodedBlockStatus::Decoded, &destination};
    }

    void reset() noexcept {
        blocks_.fill(EeDecodedBlock{});
        stats_ = EeDecodedBlockCacheStats{};
        nextReplacement_ = 0U;
    }

    EeDecodedBlockCacheStats stats() const noexcept {
        EeDecodedBlockCacheStats snapshot = stats_;
        snapshot.residentBlocks = 0U;
        for (const EeDecodedBlock& block : blocks_) {
            if (block.valid) {
                increment(snapshot.residentBlocks);
            }
        }
        return snapshot;
    }

private:
    template <typename T>
    static void increment(T& value) noexcept {
        if (value != std::numeric_limits<T>::max()) {
            ++value;
        }
    }

    static bool hasDelaySlot(std::uint32_t instruction) noexcept {
        const std::uint32_t opcode = instruction >> 26U;
        const std::uint32_t rs = (instruction >> 21U) & 0x1FU;
        const std::uint32_t function = instruction & 0x3FU;

        if (opcode == 0x00U) {
            return function == 0x08U || function == 0x09U; // JR / JALR.
        }
        if ((opcode >= 0x01U && opcode <= 0x07U) ||
            (opcode >= 0x14U && opcode <= 0x17U)) {
            return true;
        }

        // Coprocessor branch encodings all carry the architectural delay slot.
        return (opcode == 0x10U || opcode == 0x11U || opcode == 0x12U) &&
               rs == 0x08U;
    }

    static bool terminatesWithoutDelaySlot(std::uint32_t instruction) noexcept {
        const std::uint32_t opcode = instruction >> 26U;
        const std::uint32_t rs = (instruction >> 21U) & 0x1FU;
        const std::uint32_t function = instruction & 0x3FU;

        if (opcode == 0x00U) {
            return function == 0x0CU || function == 0x0DU ||
                   (function >= 0x30U && function <= 0x36U);
        }

        // ERET returns directly to EPC/ErrorEPC and does not execute a delay slot.
        return opcode == 0x10U && rs == 0x10U && function == 0x18U;
    }

    static EeDecodedBlockStatus recordPage(
        EeDecodedBlock& block,
        std::uint32_t address,
        const EeMemoryBus& bus) noexcept {
        EeCodePageStamp stamp{};
        if (!bus.getCodePageStamp(address, stamp)) {
            return EeDecodedBlockStatus::CodePageUnavailable;
        }

        for (std::size_t index = 0U; index < block.pageStampCount; ++index) {
            const EeCodePageStamp& existing = block.pageStamps[index];
            if (existing.virtualPageBase == stamp.virtualPageBase) {
                if (existing.physicalPageBase != stamp.physicalPageBase ||
                    existing.generation != stamp.generation ||
                    existing.cacheMode != stamp.cacheMode) {
                    return EeDecodedBlockStatus::CodePageUnavailable;
                }
                return EeDecodedBlockStatus::Decoded;
            }
        }

        if (block.pageStampCount >= kMaximumCodePages) {
            return EeDecodedBlockStatus::TooManyCodePages;
        }

        block.pageStamps[block.pageStampCount++] = stamp;
        return EeDecodedBlockStatus::Decoded;
    }

    static EeDecodedBlockStatus decode(std::uint32_t startPc,
                                       const EeMemoryBus& bus,
                                       EeDecodedBlock& block) noexcept {
        block = EeDecodedBlock{};
        block.startPc = startPc;
        std::uint32_t pc = startPc;

        while (block.instructionCount < kMaximumInstructions) {
            const EeDecodedBlockStatus pageStatus = recordPage(block, pc, bus);
            if (pageStatus != EeDecodedBlockStatus::Decoded) {
                return pageStatus;
            }

            std::uint32_t instruction = 0U;
            if (!bus.fetch32(pc, instruction).succeeded()) {
                return EeDecodedBlockStatus::FetchFault;
            }
            block.instructions[block.instructionCount++] = instruction;

            if (hasDelaySlot(instruction)) {
                if (block.instructionCount >= kMaximumInstructions) {
                    return EeDecodedBlockStatus::InstructionLimitBeforeDelaySlot;
                }

                const std::uint32_t delaySlotPc = pc + 4U;
                const EeDecodedBlockStatus delayPageStatus =
                    recordPage(block, delaySlotPc, bus);
                if (delayPageStatus != EeDecodedBlockStatus::Decoded) {
                    return delayPageStatus;
                }

                std::uint32_t delayInstruction = 0U;
                if (!bus.fetch32(delaySlotPc, delayInstruction).succeeded()) {
                    return EeDecodedBlockStatus::FetchFault;
                }

                block.delaySlotIndex = block.instructionCount;
                block.instructions[block.instructionCount++] = delayInstruction;
                block.hasDelaySlot = true;
                block.endsWithControlFlow = true;
                block.endPc = delaySlotPc + 4U;
                block.valid = true;
                return EeDecodedBlockStatus::Decoded;
            }

            if (terminatesWithoutDelaySlot(instruction)) {
                block.terminatesBlockWithoutDelaySlot = true;
                block.endPc = pc + 4U;
                block.valid = true;
                return EeDecodedBlockStatus::Decoded;
            }

            pc += 4U;
        }

        block.endPc = pc;
        block.valid = true;
        return EeDecodedBlockStatus::Decoded;
    }

    static bool isCurrent(const EeDecodedBlock& block,
                          const EeMemoryBus& bus) noexcept {
        if (!block.valid || block.pageStampCount == 0U) {
            return false;
        }
        for (std::size_t index = 0U; index < block.pageStampCount; ++index) {
            if (!bus.isCodePageStampCurrent(block.pageStamps[index])) {
                return false;
            }
        }
        return true;
    }

    std::array<EeDecodedBlock, kCapacity> blocks_{};
    EeDecodedBlockCacheStats stats_{};
    std::size_t nextReplacement_ = 0U;
};

} // namespace droidsx2::core::ps2
