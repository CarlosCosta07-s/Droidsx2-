#include "droidsx2/core/ps2/gs_clut.hpp"

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <array>

namespace droidsx2::core::ps2 {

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
    const bool indexed8 = texturePsm == hardware_data::gs::kPsmt8;
    const bool indexed4 = texturePsm == hardware_data::gs::kPsmt4;
    const bool csm2 = ((tex0 >> 55U) & 1U) != 0U;
    if ((!indexed8 && !indexed4) || !csm2) {
        return false;
    }

    const std::uint32_t colorStorageMode =
        static_cast<std::uint32_t>((tex0 >> 51U) & 0x0FU);
    if (colorStorageMode != hardware_data::gs::kClutPsmct32 &&
        colorStorageMode != hardware_data::gs::kClutPsmct24 &&
        colorStorageMode != hardware_data::gs::kClutPsmct16) {
        // PSMCT16S uses a distinct swizzle and is intentionally not aliased.
        return false;
    }

    const GsClutLoadDecision decision = control_.evaluate(tex0);
    if (!decision.loads()) {
        return false;
    }

    const std::uint32_t entryCount = indexed4 ? 16U : 256U;
    const std::uint32_t csa =
        static_cast<std::uint32_t>((tex0 >> 56U) & 0x1FU);
    const std::uint32_t destinationBase = indexed4 ? csa * 16U : 0U;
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

    // Stage the entire source row. Failed reads must not mutate the CLUT or
    // the CBP cache used by CLD 4/5.
    std::array<GsClutEntry, 256U> staged{};
    for (std::uint32_t index = 0U; index < entryCount; ++index) {
        std::uint32_t rawValue = 0U;
        if (colorStorageMode == hardware_data::gs::kClutPsmct32) {
            if (!localMemory.readPsmct32Pixel(
                    decision.basePointer, bufferWidth,
                    sourceX + index, rowOffset, rawValue)) {
                return false;
            }
        } else if (colorStorageMode == hardware_data::gs::kClutPsmct24) {
            if (!localMemory.readPsmct24Pixel(
                    decision.basePointer, bufferWidth,
                    sourceX + index, rowOffset, rawValue)) {
                return false;
            }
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

} // namespace droidsx2::core::ps2
