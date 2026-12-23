#include "droidsx2/core/ps2/ee_arm64_block_compiler.hpp"
#include "droidsx2/core/ps2/ee_interpreter.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>

namespace droidsx2::core::ps2 {
namespace {
constexpr std::uint8_t kStatePointerRegister = 0U;
constexpr std::uint8_t kLeftRegister = 9U;
constexpr std::uint8_t kRightRegister = 10U;
constexpr std::uint8_t kResultRegister = 11U;
constexpr std::uint32_t kLdrXBase = 0xF9400000U;
constexpr std::uint32_t kStrXBase = 0xF9000000U;
constexpr std::uint32_t kStrWBase = 0xB9000000U;
constexpr std::uint32_t kMovzXBase = 0xD2800000U;
constexpr std::uint32_t kMovnXBase = 0x92800000U;
constexpr std::uint32_t kMovzWBase = 0x52800000U;
constexpr std::uint32_t kMovkWBase = 0x72800000U;
constexpr std::uint32_t kAddXBase = 0x8B000000U;
constexpr std::uint32_t kSubXBase = 0xCB000000U;
constexpr std::uint32_t kAndXBase = 0x8A000000U;
constexpr std::uint32_t kOrrXBase = 0xAA000000U;
constexpr std::uint32_t kEorXBase = 0xCA000000U;
constexpr std::uint32_t kOrnXBase = 0xAA200000U;
constexpr std::uint32_t kAddXImmediateBase = 0x91000000U;
constexpr std::uint32_t kSxtwBase = 0x93407C00U;
constexpr std::uint32_t kUbfmWBase = 0x53000000U;
constexpr std::uint32_t kSbfmWBase = 0x13000000U;
constexpr std::uint32_t kUbfmXBase = 0xD3400000U;
constexpr std::uint32_t kSbfmXBase = 0x93400000U;
constexpr std::uint32_t kLslvWBase = 0x1AC02000U;
constexpr std::uint32_t kLsrvWBase = 0x1AC02400U;
constexpr std::uint32_t kAsrvWBase = 0x1AC02800U;
constexpr std::uint32_t kLslvXBase = 0x9AC02000U;
constexpr std::uint32_t kLsrvXBase = 0x9AC02400U;
constexpr std::uint32_t kAsrvXBase = 0x9AC02800U;
constexpr std::uint32_t kRet = 0xD65F03C0U;

constexpr std::uint32_t field(std::uint32_t value, std::uint32_t shift) noexcept {
    return value << shift;
}
constexpr bool scaledOffsetFits(std::uint32_t offset, std::uint32_t scale) noexcept {
    return (offset % scale) == 0U && (offset / scale) <= 0xFFFU;
}
constexpr std::uint32_t gprLowOffset(std::uint32_t index) noexcept {
    return static_cast<std::uint32_t>(offsetof(EeCpuState, gpr)) +
           index * static_cast<std::uint32_t>(sizeof(EeGpr128)) +
           static_cast<std::uint32_t>(offsetof(EeGpr128, low));
}
constexpr std::uint32_t pcOffset() noexcept {
    return static_cast<std::uint32_t>(offsetof(EeCpuState, pc));
}
constexpr std::uint32_t instructionCounterOffset() noexcept {
    return static_cast<std::uint32_t>(offsetof(EeCpuState, instructionsExecuted));
}
static_assert(offsetof(EeCpuState, gpr) == 0U, "EE GPR storage must be at state base");
static_assert(sizeof(EeGpr128) == 16U, "EE GPR slots must remain 128 bits");
static_assert((instructionCounterOffset() & 7U) == 0U, "instruction counter must be aligned");
static_assert((pcOffset() & 3U) == 0U, "EE PC field must be word aligned");
} // namespace

bool EeArm64BlockCompiler::emit(EeArm64CodeImage& image, std::uint32_t word) noexcept {
    if (image.codeWordCount >= EeArm64CodeImage::kMaximumWords) return false;
    image.words[image.codeWordCount++] = word;
    return true;
}
bool EeArm64BlockCompiler::emitLoadX(EeArm64CodeImage& image, std::uint8_t target,
                                     std::uint32_t offset) noexcept {
    if (target > 31U || !scaledOffsetFits(offset, 8U)) return false;
    return emit(image, kLdrXBase | field(offset / 8U, 10U) |
                       field(kStatePointerRegister, 5U) | target);
}
bool EeArm64BlockCompiler::emitStoreX(EeArm64CodeImage& image, std::uint8_t source,
                                      std::uint32_t offset) noexcept {
    if (source > 31U || !scaledOffsetFits(offset, 8U)) return false;
    return emit(image, kStrXBase | field(offset / 8U, 10U) |
                       field(kStatePointerRegister, 5U) | source);
}
bool EeArm64BlockCompiler::emitStoreW(EeArm64CodeImage& image, std::uint8_t source,
                                      std::uint32_t offset) noexcept {
    if (source > 31U || !scaledOffsetFits(offset, 4U)) return false;
    return emit(image, kStrWBase | field(offset / 4U, 10U) |
                       field(kStatePointerRegister, 5U) | source);
}
bool EeArm64BlockCompiler::emitMovzX(EeArm64CodeImage& image, std::uint8_t target,
                                     std::uint16_t immediate, std::uint8_t halfword) noexcept {
    if (target > 31U || halfword > 3U) return false;
    return emit(image, kMovzXBase | field(halfword, 21U) |
                       field(immediate, 5U) | target);
}
bool EeArm64BlockCompiler::emitMovnX(EeArm64CodeImage& image, std::uint8_t target,
                                     std::uint16_t immediate) noexcept {
    if (target > 31U) return false;
    return emit(image, kMovnXBase | field(immediate, 5U) | target);
}
bool EeArm64BlockCompiler::emitMovzW(EeArm64CodeImage& image, std::uint8_t target,
                                     std::uint16_t immediate) noexcept {
    if (target > 31U) return false;
    return emit(image, kMovzWBase | field(immediate, 5U) | target);
}
bool EeArm64BlockCompiler::emitMovkWHigh(EeArm64CodeImage& image, std::uint8_t target,
                                         std::uint16_t immediate) noexcept {
    if (target > 31U) return false;
    return emit(image, kMovkWBase | field(immediate, 5U) | field(1U, 21U) | target);
}
bool EeArm64BlockCompiler::emitLoadGpr(EeArm64CodeImage& image, std::uint8_t target,
                                       std::uint32_t guestRegister) noexcept {
    if (guestRegister >= 32U) return false;
    if (guestRegister == 0U) return emitMovzX(image, target, 0U);
    return emitLoadX(image, target, gprLowOffset(guestRegister));
}
bool EeArm64BlockCompiler::emitStoreGpr(EeArm64CodeImage& image, std::uint8_t source,
                                        std::uint32_t guestRegister) noexcept {
    if (guestRegister >= 32U) return false;
    return guestRegister == 0U || emitStoreX(image, source, gprLowOffset(guestRegister));
}

bool EeArm64BlockCompiler::emitGuestInstruction(EeArm64CodeImage& image,
                                                std::uint32_t instruction) noexcept {
    const std::uint32_t opcode = instruction >> 26U;
    const std::uint32_t rs = (instruction >> 21U) & 0x1FU;
    const std::uint32_t rt = (instruction >> 16U) & 0x1FU;
    const std::uint32_t rd = (instruction >> 11U) & 0x1FU;
    const std::uint32_t function = instruction & 0x3FU;
    const std::uint16_t immediate = static_cast<std::uint16_t>(instruction);

    if (opcode == 0x00U) {
        const bool wordShift = function == 0x00U || function == 0x02U ||
            function == 0x03U || function == 0x04U ||
            function == 0x06U || function == 0x07U;
        const bool doubleShift = function == 0x14U || function == 0x16U ||
            function == 0x17U || function == 0x38U || function == 0x3AU ||
            function == 0x3BU || function == 0x3CU || function == 0x3EU ||
            function == 0x3FU;

        if (wordShift || doubleShift) {
            if (rd == 0U) return true;

            const bool variable = function == 0x04U || function == 0x06U ||
                function == 0x07U || function == 0x14U ||
                function == 0x16U || function == 0x17U;
            const bool left = function == 0x00U || function == 0x04U ||
                function == 0x14U || function == 0x38U || function == 0x3CU;
            const bool arithmetic = function == 0x03U || function == 0x07U ||
                function == 0x17U || function == 0x3BU || function == 0x3FU;

            if (!emitLoadGpr(image, kRightRegister, rt)) return false;

            if (variable) {
                if (!emitLoadGpr(image, kLeftRegister, rs)) return false;
                const std::uint32_t operation = wordShift
                    ? (left ? kLslvWBase : arithmetic ? kAsrvWBase : kLsrvWBase)
                    : (left ? kLslvXBase : arithmetic ? kAsrvXBase : kLsrvXBase);
                if (!emit(image, operation | field(kLeftRegister, 16U) |
                                   field(kRightRegister, 5U) | kResultRegister)) {
                    return false;
                }
            } else {
                std::uint32_t amount = (instruction >> 6U) & 0x1FU;
                if (function == 0x3CU || function == 0x3EU ||
                    function == 0x3FU) {
                    amount += 32U;
                }

                std::uint32_t immr = 0U;
                std::uint32_t imms = 0U;
                std::uint32_t operation = 0U;
                if (wordShift) {
                    amount &= 0x1FU;
                    immr = left ? ((32U - amount) & 0x1FU) : amount;
                    imms = left ? (31U - amount) : 31U;
                    operation = arithmetic ? kSbfmWBase : kUbfmWBase;
                } else {
                    amount &= 0x3FU;
                    immr = left ? ((64U - amount) & 0x3FU) : amount;
                    imms = left ? (63U - amount) : 63U;
                    operation = arithmetic ? kSbfmXBase : kUbfmXBase;
                }

                if (!emit(image, operation | field(immr, 16U) |
                                field(imms, 10U) |
                                field(kRightRegister, 5U) | kResultRegister)) {
                    return false;
                }
            }

            // R5900 word shifts sign-extend the low 32-bit result into the
            // 64-bit GPR lane. AArch64 W-register writes zero the upper word,
            // so explicitly restore the guest-visible sign extension.
            if (wordShift &&
                !emit(image, kSxtwBase | field(kResultRegister, 5U) |
                             kResultRegister)) {
                return false;
            }
            return emitStoreGpr(image, kResultRegister, rd);
        }

        std::uint32_t operation = 0U;
        switch (function) {
        case 0x2DU: operation = kAddXBase; break; // DADDU
        case 0x2FU: operation = kSubXBase; break; // DSUBU
        case 0x24U: operation = kAndXBase; break; // AND
        case 0x25U: operation = kOrrXBase; break; // OR
        case 0x26U: operation = kEorXBase; break; // XOR
        case 0x27U: operation = kOrrXBase; break; // NOR is OR followed by MVN.
        default: return false;
        }
        if (rd == 0U) return true;
        if (!emitLoadGpr(image, kLeftRegister, rs) ||
            !emitLoadGpr(image, kRightRegister, rt) ||
            !emit(image, operation | field(kRightRegister, 16U) |
                         field(kLeftRegister, 5U) | kResultRegister)) {
            return false;
        }
        if (function == 0x27U) {
            // ORN Rd, XZR, Rd is the AArch64 MVN alias. A single ORN with
            // the two guest operands computes A | ~B, not ~(A | B).
            if (!emit(image, kOrnXBase | field(31U, 5U) |
                            field(kResultRegister, 16U) | kResultRegister)) {
                return false;
            }
        }
        return emitStoreGpr(image, kResultRegister, rd);
    }

    if (opcode == 0x19U) { // DADDIU
        if (rt == 0U) return true;
        const std::int16_t signedImmediate = static_cast<std::int16_t>(immediate);
        const std::uint16_t immediateBits = static_cast<std::uint16_t>(signedImmediate);
        const bool negative = signedImmediate < 0;
        const std::uint16_t moveImmediate = negative
            ? static_cast<std::uint16_t>(~immediateBits) : immediateBits;
        return emitLoadGpr(image, kLeftRegister, rs) &&
               (negative ? emitMovnX(image, kRightRegister, moveImmediate)
                         : emitMovzX(image, kRightRegister, moveImmediate)) &&
               emit(image, kAddXBase | field(kRightRegister, 16U) |
                           field(kLeftRegister, 5U) | kResultRegister) &&
               emitStoreGpr(image, kResultRegister, rt);
    }

    if (opcode == 0x0CU || opcode == 0x0DU || opcode == 0x0EU) {
        if (rt == 0U) return true;
        const std::uint32_t operation =
            opcode == 0x0CU ? kAndXBase : opcode == 0x0DU ? kOrrXBase : kEorXBase;
        return emitLoadGpr(image, kLeftRegister, rs) &&
               emitMovzX(image, kRightRegister, immediate) &&
               emit(image, operation | field(kRightRegister, 16U) |
                           field(kLeftRegister, 5U) | kResultRegister) &&
               emitStoreGpr(image, kResultRegister, rt);
    }

    if (opcode == 0x0FU) { // LUI
        if (rt == 0U) return true;
        return emitMovzX(image, kResultRegister, immediate, 1U) &&
               emit(image, kSxtwBase | field(kResultRegister, 5U) | kResultRegister) &&
               emitStoreGpr(image, kResultRegister, rt);
    }
    return false;
}

bool EeArm64BlockCompiler::finish(EeArm64CodeImage& image) noexcept {
    const std::uint32_t count = image.compiledInstructionCount;
    const std::uint32_t nextPc = image.startPc + count * 4U;
    if (!emitLoadX(image, kLeftRegister, instructionCounterOffset()) ||
        !emit(image, kAddXImmediateBase | field(count, 10U) |
                     field(kLeftRegister, 5U) | kLeftRegister) ||
        !emitStoreX(image, kLeftRegister, instructionCounterOffset())) return false;

    const std::uint16_t low = static_cast<std::uint16_t>(nextPc);
    const std::uint16_t high = static_cast<std::uint16_t>(nextPc >> 16U);
    if (!emitMovzW(image, kLeftRegister, low)) return false;
    if (high != 0U && !emitMovkWHigh(image, kLeftRegister, high)) return false;
    return emitStoreW(image, kLeftRegister, pcOffset()) &&
           emit(image, kRet) ? (image.resumePc = nextPc, true) : false;
}

EeArm64CodeImage EeArm64BlockCompiler::compile(const EeDecodedBlock& block) const noexcept {
    EeArm64CodeImage image{};
    image.startPc = block.startPc;
    image.sourceInstructionCount = block.instructionCount;
    if (!block.valid || block.instructionCount == 0U ||
        block.instructionCount > EeDecodedBlockCache::kMaximumInstructions ||
        block.pageStampCount == 0U ||
        block.pageStampCount > EeDecodedBlockCache::kMaximumCodePages) {
        image.status = EeArm64CompileStatus::InvalidBlock;
        return image;
    }

    image.pageStampCount = block.pageStampCount;
    for (std::size_t index = 0U; index < block.pageStampCount; ++index) {
        image.pageStamps[index] = block.pageStamps[index];
    }

    std::uint32_t safeInstructionLimit = block.instructionCount;
    if (block.hasDelaySlot) {
        if (block.delaySlotIndex == EeDecodedBlock::kNoDelaySlot ||
            block.delaySlotIndex == 0U || block.delaySlotIndex >= block.instructionCount) {
            image.status = EeArm64CompileStatus::InvalidBlock;
            return image;
        }
        safeInstructionLimit = block.delaySlotIndex - 1U;
        image.leavesControlFlowToInterpreter = true;
    } else if (block.terminatesBlockWithoutDelaySlot) {
        --safeInstructionLimit;
        image.leavesControlFlowToInterpreter = true;
    }

    bool stoppedOnUnsupported = false;
    for (std::uint32_t index = 0U; index < safeInstructionLimit; ++index) {
        if (!emitGuestInstruction(image, block.instructions[index])) {
            stoppedOnUnsupported = true;
            break;
        }
        ++image.compiledInstructionCount;
    }

    if (image.compiledInstructionCount == 0U) {
        image.status = stoppedOnUnsupported
            ? EeArm64CompileStatus::UnsupportedFirstInstruction
            : EeArm64CompileStatus::InvalidBlock;
        return image;
    }
    if (!finish(image)) {
        image.status = EeArm64CompileStatus::CodeBufferOverflow;
        image.codeWordCount = 0U;
        image.compiledInstructionCount = 0U;
        return image;
    }
    image.status = stoppedOnUnsupported
        ? EeArm64CompileStatus::Partial : EeArm64CompileStatus::Compiled;
    return image;
}

void EeArm64CodeCache::saturatingIncrement(std::uint32_t& value,
                                           std::uint32_t amount) noexcept {
    const std::uint32_t maximum = std::numeric_limits<std::uint32_t>::max();
    value = amount > maximum - value ? maximum : value + amount;
}
bool EeArm64CodeCache::isCurrent(const EeArm64CodeImage& image,
                                 const EeMemoryBus& bus) noexcept {
    if (image.pageStampCount == 0U) return false;
    for (std::size_t index = 0U; index < image.pageStampCount; ++index) {
        if (!bus.isCodePageStampCurrent(image.pageStamps[index])) return false;
    }
    return true;
}
EeArm64CodeCache::Result EeArm64CodeCache::acquire(
    const EeDecodedBlock& block, const EeMemoryBus& bus,
    const EeArm64BlockCompiler& compiler) noexcept {
    std::size_t replacementIndex = nextReplacement_;
    for (std::size_t index = 0U; index < images_.size(); ++index) {
        EeArm64CodeImage& image = images_[index];
        if (image.codeWordCount == 0U || image.startPc != block.startPc) continue;
        if (isCurrent(image, bus)) {
            saturatingIncrement(stats_.cacheHits);
            return {image.status, &image};
        }
        image.codeWordCount = 0U;
        saturatingIncrement(stats_.invalidatedImages);
        replacementIndex = index;
        break;
    }

    // Refuse stale decoded input rather than compiling opcodes whose source
    // page has already changed since the decode operation.
    if (block.pageStampCount == 0U ||
        block.pageStampCount > EeDecodedBlockCache::kMaximumCodePages) {
        saturatingIncrement(stats_.unsupportedBlocks);
        return {EeArm64CompileStatus::InvalidBlock, nullptr};
    }
    for (std::size_t index = 0U; index < block.pageStampCount; ++index) {
        if (!bus.isCodePageStampCurrent(block.pageStamps[index])) {
            saturatingIncrement(stats_.unsupportedBlocks);
            return {EeArm64CompileStatus::StaleSourceBlock, nullptr};
        }
    }

    const EeArm64CodeImage candidate = compiler.compile(block);
    if (candidate.status != EeArm64CompileStatus::Compiled &&
        candidate.status != EeArm64CompileStatus::Partial) {
        saturatingIncrement(stats_.unsupportedBlocks);
        return {candidate.status, nullptr};
    }
    EeArm64CodeImage& destination = images_[replacementIndex];
    if (destination.codeWordCount != 0U) saturatingIncrement(stats_.evictedImages);
    destination = candidate;
    nextReplacement_ = (replacementIndex + 1U) % images_.size();
    saturatingIncrement(stats_.compiledImages);
    if (candidate.status == EeArm64CompileStatus::Partial) {
        saturatingIncrement(stats_.partialImages);
    }
    saturatingIncrement(stats_.emittedWords, candidate.codeWordCount);
    return {destination.status, &destination};
}
void EeArm64CodeCache::reset() noexcept {
    images_.fill(EeArm64CodeImage{});
    stats_ = Stats{};
    nextReplacement_ = 0U;
}
EeArm64CodeCache::Stats EeArm64CodeCache::stats() const noexcept {
    Stats snapshot = stats_;
    snapshot.residentImages = 0U;
    for (const EeArm64CodeImage& image : images_) {
        if (image.codeWordCount != 0U) saturatingIncrement(snapshot.residentImages);
    }
    return snapshot;
}
} // namespace droidsx2::core::ps2
