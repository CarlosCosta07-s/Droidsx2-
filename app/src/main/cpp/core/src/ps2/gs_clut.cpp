#include "droidsx2/core/ps2/gs_clut.hpp"

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <algorithm>
#include <array>

namespace droidsx2::core::ps2 {
namespace {

// The 32/24-bit CSM2 read path reorders each 16-color block. This bit
// permutation is the compact form of the GS four-bit CLUT lane ordering.
constexpr std::uint32_t swizzleT32I4(std::uint32_t index) noexcept {
    return (index & 0x01U) |
           ((index & 0x08U) >> 2U) |
           ((index & 0x02U) << 1U) |
           ((index & 0x04U) << 1U);
}

} // namespace

void GsClut::reset() noexcept {
    entries_.fill(GsClutEntry{});
    control_.reset();
    loadCount_ = 0U;
    lastLoadedEntryCount_ = 0U;
    lastLoadedDestinationBase_ = 0U;
}

bool GsClut::loadCsm2(const GsLocalMemory& localMemory,
                      std::uint64_t tex0,
                      std::uint64_t texclut) noexcept {
    const std::uint32_t texturePsm =
        static_cast<std::uint32_t>((tex0 >> 20U) & 0x3FU);
    const bool indexed8 =
        texturePsm == hardware_data::gs::kPsmt8 ||
        texturePsm == hardware_data::gs::kPsmt8h;
    const bool indexed4 =
        texturePsm == hardware_data::gs::kPsmt4 ||
        texturePsm == hardware_data::gs::kPsmt4hl ||
        texturePsm == hardware_data::gs::kPsmt4hh;
    const bool csm2 = ((tex0 >> 55U) & 1U) != 0U;
    if ((!indexed8 && !indexed4) || !csm2) {
        return false;
    }

    const std::uint32_t colorStorageMode =
        static_cast<std::uint32_t>((tex0 >> 51U) & 0x0FU);
    const bool cpsm32 = colorStorageMode == hardware_data::gs::kClutPsmct32;
    const bool cpsm24 = colorStorageMode == hardware_data::gs::kClutPsmct24;
    const bool cpsm16 = colorStorageMode == hardware_data::gs::kClutPsmct16;
    const bool cpsm16s = colorStorageMode == hardware_data::gs::kClutPsmct16s;
    if (!cpsm32 && !cpsm24 && !cpsm16 && !cpsm16s) {
        return false;
    }

    const GsClutLoadDecision decision = control_.evaluate(tex0);
    if (!decision.loads()) {
        return false;
    }

    const std::uint32_t entryCount = indexed4 ? 16U : 256U;
    const std::uint32_t csa =
        static_cast<std::uint32_t>((tex0 >> 56U) & 0x1FU);
    // 32/24-bit CLUT formats expose four CSA bits; PSMCT16/16S expose all
    // five. Preserve the full destination range instead of folding high
    // PSMT8 banks back to entry zero.
    const std::uint32_t csaBank = (cpsm32 || cpsm24) ? (csa & 0x0FU) : csa;
    const std::uint32_t destinationBase = csaBank * 16U;
    if (destinationBase + entryCount > entries_.size()) {
        return false;
    }

    const std::uint32_t bufferWidth =
        static_cast<std::uint32_t>(texclut & 0x3FU);
    const std::uint32_t columnOffset =
        static_cast<std::uint32_t>((texclut >> 6U) & 0x3FU);
    const std::uint32_t rowOffset =
        static_cast<std::uint32_t>((texclut >> 12U) & 0x03FFU);
    const std::uint32_t sourceX = columnOffset * 16U;
    if (bufferWidth == 0U || sourceX + entryCount > 0x800U ||
        rowOffset > 0x7FFU) {
        return false;
    }

    // Stage the complete source row first. CPSM32/24 fetch 32-bit VRAM words;
    // CPSM16 and CPSM16S fetch halfwords with their respective swizzles.
    // No cache update is committed if any source address is rejected.
    std::array<GsClutEntry, 256U> staged{};
    for (std::uint32_t index = 0U; index < entryCount; ++index) {
        std::uint32_t rawValue = 0U;
        if (cpsm32 || cpsm24) {
            if (!localMemory.readPsmct32Pixel(
                    decision.basePointer, bufferWidth,
                    sourceX + index, rowOffset, rawValue)) {
                return false;
            }
        } else if (cpsm16s) {
            std::uint16_t raw16 = 0U;
            if (!localMemory.readPsmct16sPixel(
                    decision.basePointer, bufferWidth,
                    sourceX + index, rowOffset, raw16)) {
                return false;
            }
            rawValue = raw16;
        } else {
            std::uint16_t raw16 = 0U;
            if (!localMemory.readPsmct16Pixel(
                    decision.basePointer, bufferWidth,
                    sourceX + index, rowOffset, raw16)) {
                return false;
            }
            rawValue = raw16;
        }
        staged[index] = GsClutEntry{
            rawValue, static_cast<std::uint8_t>(colorStorageMode), true};
    }

    for (std::uint32_t index = 0U; index < entryCount; ++index) {
        entries_[destinationBase + index] = staged[index];
    }
    control_.commit(decision);
    ++loadCount_;
    lastLoadedEntryCount_ = entryCount;
    lastLoadedDestinationBase_ = destinationBase;
    return true;
}

bool GsClut::readEntry(std::uint32_t index, GsClutEntry& entry) const noexcept {
    if (index >= entries_.size() || !entries_[index].valid) {
        return false;
    }
    entry = entries_[index];
    return true;
}

bool GsClut::expandEntryToRgba(
    const GsClutEntry& entry,
    std::uint64_t texa,
    std::uint32_t& rgba8888) noexcept {
    if (!entry.valid) {
        return false;
    }

    const std::uint32_t ta0 = static_cast<std::uint32_t>(texa & 0xFFU);
    const bool alphaExpansionMode = ((texa >> 15U) & 1U) != 0U;
    const std::uint32_t ta1 =
        static_cast<std::uint32_t>((texa >> 32U) & 0xFFU);
    std::uint32_t expanded = 0U;

    switch (entry.colorStorageMode) {
    case hardware_data::gs::kClutPsmct32:
        expanded = entry.rawValue;
        break;
    case hardware_data::gs::kClutPsmct24:
        // CSM2 CPSM24 is a compatibility path: the GS CLUT is fetched and
        // cached in 32-bit lanes, with the upper source byte preserved.
        // TEXA's TA0/AEM expansion applies to direct 24-bit texture texels,
        // not to this already-loaded CLUT word.
        expanded = entry.rawValue;
        break;
    case hardware_data::gs::kClutPsmct16:
    case hardware_data::gs::kClutPsmct16s: {
        const std::uint16_t color =
            static_cast<std::uint16_t>(entry.rawValue & 0xFFFFU);
        const std::uint32_t red =
            (static_cast<std::uint32_t>(color) & 0x001FU) << 3U;
        const std::uint32_t green =
            (static_cast<std::uint32_t>(color) & 0x03E0U) << 6U;
        const std::uint32_t blue =
            (static_cast<std::uint32_t>(color) & 0x7C00U) << 9U;
        const std::uint32_t alpha =
            alphaExpansionMode && color == 0U
                ? 0U
                : ((color & 0x8000U) != 0U ? ta1 : ta0);
        expanded = red | green | blue | (alpha << 24U);
        break;
    }
    default:
        return false;
    }

    rgba8888 = expanded;
    return true;
}

bool GsClut::resolveIndexedTexel(
    const GsLocalMemory& localMemory,
    std::uint64_t tex0,
    std::uint32_t textureBasePointer,
    std::uint32_t textureBufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    GsClutEntry& entry) const noexcept {
    const std::uint32_t texturePsm =
        static_cast<std::uint32_t>((tex0 >> 20U) & 0x3FU);
    const std::uint32_t colorStorageMode =
        static_cast<std::uint32_t>((tex0 >> 51U) & 0x0FU);
    const bool csm2 = ((tex0 >> 55U) & 1U) != 0U;
    if (!csm2) {
        return false;
    }

    const bool indexed8 =
        texturePsm == hardware_data::gs::kPsmt8 ||
        texturePsm == hardware_data::gs::kPsmt8h;
    const bool indexed4 =
        texturePsm == hardware_data::gs::kPsmt4 ||
        texturePsm == hardware_data::gs::kPsmt4hl ||
        texturePsm == hardware_data::gs::kPsmt4hh;
    if (!indexed8 && !indexed4) {
        return false;
    }

    const bool cpsm16 =
        colorStorageMode == hardware_data::gs::kClutPsmct16 ||
        colorStorageMode == hardware_data::gs::kClutPsmct16s;
    const bool cpsm32 = colorStorageMode == hardware_data::gs::kClutPsmct32;
    const bool cpsm24 = colorStorageMode == hardware_data::gs::kClutPsmct24;
    if (!cpsm16 && !cpsm32 && !cpsm24) {
        return false;
    }

    std::uint8_t paletteIndex = 0U;
    if (texturePsm == hardware_data::gs::kPsmt8) {
        if (!localMemory.readPsmt8Pixel(
                textureBasePointer, textureBufferWidthUnits64,
                x, y, paletteIndex)) {
            return false;
        }
    } else if (texturePsm == hardware_data::gs::kPsmt8h) {
        if (!localMemory.readPsmt8hPixel(
                textureBasePointer, textureBufferWidthUnits64,
                x, y, paletteIndex)) {
            return false;
        }
    } else if (texturePsm == hardware_data::gs::kPsmt4) {
        if (!localMemory.readPsmt4Pixel(
                textureBasePointer, textureBufferWidthUnits64,
                x, y, paletteIndex)) {
            return false;
        }
    } else if (texturePsm == hardware_data::gs::kPsmt4hl) {
        if (!localMemory.readPsmt4hlPixel(
                textureBasePointer, textureBufferWidthUnits64,
                x, y, paletteIndex)) {
            return false;
        }
    } else if (texturePsm == hardware_data::gs::kPsmt4hh) {
        if (!localMemory.readPsmt4hhPixel(
                textureBasePointer, textureBufferWidthUnits64,
                x, y, paletteIndex)) {
            return false;
        }
    } else {
        return false;
    }

    const std::uint32_t csa =
        static_cast<std::uint32_t>((tex0 >> 56U) & 0x1FU);
    std::uint32_t clutIndex = 0U;
    if (cpsm16) {
        // Sixteen-bit CLUTs use a linear CSA bank. PSMT8 with CSA 31
        // legitimately reaches entry 751 in the temporary CLUT storage.
        clutIndex = csa * 16U + paletteIndex;
    } else {
        const std::uint32_t csaOffset = (csa & 0x0FU) * 16U;
        const std::uint32_t swizzledIndex =
            swizzleT32I4(static_cast<std::uint32_t>(paletteIndex) & 0x0FU);
        if (indexed4) {
            clutIndex = csaOffset + swizzledIndex;
        } else {
            // The eight-bit CSM2 path selects sixteen-entry blocks. At the
            // upper end the GS clamps the starting block to CSA 15 instead
            // of wrapping the block address back to zero.
            const std::uint32_t requestedBlock =
                (static_cast<std::uint32_t>(paletteIndex) & 0xF0U) +
                csaOffset;
            const std::uint32_t sourceBlock =
                std::min(requestedBlock, 240U);
            clutIndex = sourceBlock + swizzledIndex;
        }
    }

    if (!readEntry(clutIndex, entry)) {
        return false;
    }
    return entry.colorStorageMode == colorStorageMode;
}

} // namespace droidsx2::core::ps2
