#pragma once

#include "droidsx2/core/ps2/gs_clut_control.hpp"
#include "droidsx2/core/ps2/gs_local_memory.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

struct GsClutEntry final {
    std::uint32_t rawValue = 0U;
    std::uint8_t colorStorageMode = 0U;
    bool valid = false;
};

/**
 * Temporary GS CLUT storage. CSM1 reads from the raw CBP block while CSM2
 * reads the TEXCLUT row; both paths preserve raw palette entries separately
 * from the TEXA expansion helper.
 */
class GsClut final {
public:
    // Supports 5-bit CSA + a full 256-entry CPSM16/16S PSMT8 palette:
    // the final destination range is 496..751.
    static constexpr std::size_t kEntryCount = 1024U;

    void reset() noexcept;

    /** Dispatches CSM1/CSM2 according to TEX0.CSM. */
    bool load(const GsLocalMemory& localMemory,
              std::uint64_t tex0,
              std::uint64_t texclut) noexcept;
    bool loadCsm1(const GsLocalMemory& localMemory,
                  std::uint64_t tex0) noexcept;
    bool loadCsm2(const GsLocalMemory& localMemory,
                  std::uint64_t tex0,
                  std::uint64_t texclut) noexcept;

    bool readEntry(std::uint32_t index, GsClutEntry& entry) const noexcept;

    /**
     * Expands one raw CLUT word to 0xAABBGGRR. TEXA is the raw GS TEXA
     * register value; PSMCT16/16S apply TA0/TA1 and AEM. CPSM24 preserves
     * its cached 32-bit compatibility word.
     */
    static bool expandEntryToRgba(const GsClutEntry& entry,
                                  std::uint64_t texa,
                                  std::uint32_t& rgba8888) noexcept;

    /**
     * Reads a PSMT8/PSMT4/PSMT8H/PSMT4HL/PSMT4HH index from GS VRAM and
     * resolves CSM2 CPSM16/16S/32/24 entries. High indexed modes read from
     * the top byte/nibbles of PSMCT32 pixels.
     */
    bool resolveIndexedTexel(const GsLocalMemory& localMemory,
                             std::uint64_t tex0,
                             std::uint32_t textureBasePointer,
                             std::uint32_t textureBufferWidthUnits64,
                             std::uint32_t x,
                             std::uint32_t y,
                             GsClutEntry& entry) const noexcept;

    std::uint16_t cachedBasePointer0() const noexcept {
        return control_.cachedCbp0();
    }
    std::uint16_t cachedBasePointer1() const noexcept {
        return control_.cachedCbp1();
    }
    std::uint64_t loadCount() const noexcept { return loadCount_; }
    std::uint32_t lastLoadedEntryCount() const noexcept {
        return lastLoadedEntryCount_;
    }
    std::uint32_t lastLoadedDestinationBase() const noexcept {
        return lastLoadedDestinationBase_;
    }

private:
    std::array<GsClutEntry, kEntryCount> entries_{};
    GsClutControl control_{};
    std::uint64_t loadCount_ = 0U;
    std::uint32_t lastLoadedEntryCount_ = 0U;
    std::uint32_t lastLoadedDestinationBase_ = 0U;
};

} // namespace droidsx2::core::ps2
