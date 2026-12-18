#pragma once
#include "droidsx2/core/ps2/ee_decoded_block_cache.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace droidsx2::core::ps2 {
enum class EeArm64CompileStatus : std::uint8_t {
    Compiled, Partial, InvalidBlock, UnsupportedFirstInstruction,
    CodeBufferOverflow, StaleSourceBlock
};

struct EeArm64CodeImage final {
    static constexpr std::size_t kMaximumWords = 384U;
    EeArm64CompileStatus status = EeArm64CompileStatus::InvalidBlock;
    std::uint32_t startPc = 0U;
    std::uint32_t resumePc = 0U;
    std::uint16_t sourceInstructionCount = 0U;
    std::uint16_t compiledInstructionCount = 0U;
    std::uint16_t codeWordCount = 0U;
    std::uint8_t pageStampCount = 0U;
    bool leavesControlFlowToInterpreter = false;
    std::array<EeCodePageStamp, EeDecodedBlockCache::kMaximumCodePages> pageStamps{};
    std::array<std::uint32_t, kMaximumWords> words{};
};

class EeArm64BlockCompiler final {
public:
    EeArm64CodeImage compile(const EeDecodedBlock& block) const noexcept;
private:
    static bool emit(EeArm64CodeImage& image, std::uint32_t word) noexcept;
    static bool emitLoadX(EeArm64CodeImage& image, std::uint8_t target, std::uint32_t offset) noexcept;
    static bool emitStoreX(EeArm64CodeImage& image, std::uint8_t source, std::uint32_t offset) noexcept;
    static bool emitStoreW(EeArm64CodeImage& image, std::uint8_t source, std::uint32_t offset) noexcept;
    static bool emitMovzX(EeArm64CodeImage& image, std::uint8_t target, std::uint16_t immediate, std::uint8_t halfword = 0U) noexcept;
    static bool emitMovnX(EeArm64CodeImage& image, std::uint8_t target, std::uint16_t immediate) noexcept;
    static bool emitMovzW(EeArm64CodeImage& image, std::uint8_t target, std::uint16_t immediate) noexcept;
    static bool emitMovkWHigh(EeArm64CodeImage& image, std::uint8_t target, std::uint16_t immediate) noexcept;
    static bool emitLoadGpr(EeArm64CodeImage& image, std::uint8_t target, std::uint32_t guestRegister) noexcept;
    static bool emitStoreGpr(EeArm64CodeImage& image, std::uint8_t source, std::uint32_t guestRegister) noexcept;
    static bool emitGuestInstruction(EeArm64CodeImage& image, std::uint32_t instruction) noexcept;
    static bool finish(EeArm64CodeImage& image) noexcept;
};

class EeArm64CodeCache final {
public:
    static constexpr std::size_t kCapacity = 4U;
    struct Stats final {
        std::uint32_t residentImages = 0U;
        std::uint32_t cacheHits = 0U;
        std::uint32_t compiledImages = 0U;
        std::uint32_t partialImages = 0U;
        std::uint32_t invalidatedImages = 0U;
        std::uint32_t evictedImages = 0U;
        std::uint32_t unsupportedBlocks = 0U;
        std::uint32_t emittedWords = 0U;
    };
    struct Result final {
        EeArm64CompileStatus status = EeArm64CompileStatus::InvalidBlock;
        const EeArm64CodeImage* image = nullptr;
    };

    Result acquire(const EeDecodedBlock& block, const EeMemoryBus& bus,
                   const EeArm64BlockCompiler& compiler) noexcept;
    void reset() noexcept;
    Stats stats() const noexcept;

private:
    static void saturatingIncrement(std::uint32_t& value, std::uint32_t amount = 1U) noexcept;
    static bool isCurrent(const EeArm64CodeImage& image, const EeMemoryBus& bus) noexcept;
    std::array<EeArm64CodeImage, kCapacity> images_{};
    Stats stats_{};
    std::size_t nextReplacement_ = 0U;
};
} // namespace droidsx2::core::ps2
