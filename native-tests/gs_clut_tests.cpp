#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"
#include "droidsx2/core/ps2/gs_clut.hpp"
#include "droidsx2/core/ps2/hardware_data.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {
using namespace droidsx2::core::ps2;

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

std::uint64_t makeTex0(std::uint32_t texturePsm,
                       std::uint32_t cbp,
                       std::uint32_t cpsm,
                       std::uint32_t csm,
                       std::uint32_t csa,
                       std::uint32_t cld) {
    return (static_cast<std::uint64_t>(texturePsm & 0x3FU) << 20U) |
           (static_cast<std::uint64_t>(cbp & 0x3FFFU) << 37U) |
           (static_cast<std::uint64_t>(cpsm & 0x0FU) << 51U) |
           (static_cast<std::uint64_t>(csm & 0x01U) << 55U) |
           (static_cast<std::uint64_t>(csa & 0x1FU) << 56U) |
           (static_cast<std::uint64_t>(cld & 0x07U) << 61U);
}

std::uint64_t makeTexclut(std::uint32_t cbw,
                          std::uint32_t cou,
                          std::uint32_t cov) {
    return (cbw & 0x3FU) |
           (static_cast<std::uint64_t>(cou & 0x3FU) << 6U) |
           (static_cast<std::uint64_t>(cov & 0x03FFU) << 12U);
}

void testPsmt8Csm2Reads256Psmct16Entries() {
    GsLocalMemory memory;
    constexpr std::uint32_t cbp = 0x21U;
    constexpr std::uint32_t cbw = 5U;
    constexpr std::uint32_t cou = 1U;
    constexpr std::uint32_t cov = 5U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        check(memory.writePsmct16Pixel(
                  cbp, cbw, cou * 16U + index, cov,
                  static_cast<std::uint16_t>(0xA000U + index)),
              "seed PSMT8 CSM2's PSMCT16 source row");
    }

    GsClut clut;
    check(clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, cbp,
                       hardware_data::gs::kClutPsmct16, 1U, 0U, 1U),
              makeTexclut(cbw, cou, cov)),
          "PSMT8 CSM2 loads 256 PSMCT16 entries from the TEXCLUT row");
    GsClutEntry first{};
    GsClutEntry last{};
    check(clut.readEntry(0U, first) && first.valid &&
              first.rawValue == 0xA000U &&
              first.colorStorageMode == hardware_data::gs::kClutPsmct16,
          "PSMT8 CLUT entry zero preserves its raw 16-bit value and CPSM");
    check(clut.readEntry(255U, last) && last.rawValue == 0xA0FFU,
          "PSMT8 CLUT entry 255 reads the far end of the horizontal row");
    check(!clut.readEntry(256U, last) &&
              clut.lastLoadedEntryCount() == 256U &&
              clut.lastLoadedDestinationBase() == 0U,
          "PSMT8 loads exactly 256 entries at temporary-buffer index zero");
}

void testPsmt4Csm2HonorsCsaAndResolvesNibbleIndices() {
    GsLocalMemory memory;
    constexpr std::uint32_t paletteBase = 0x32U;
    // Keep the independent source palettes more than one GS page apart.
    constexpr std::uint32_t secondPaletteBase = 0x132U;
    constexpr std::uint32_t paletteX = 32U;
    constexpr std::uint32_t paletteY = 9U;
    constexpr std::uint32_t textureBase = 0x120U;
    constexpr std::uint32_t textureDbw = 2U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writePsmct16Pixel(
                  paletteBase, 1U, paletteX + index, paletteY,
                  static_cast<std::uint16_t>(0x8000U + index * 0x0311U)),
              "seed a PSMT4 PSMCT16 CSM2 palette row");
        check(memory.writePsmct16Pixel(
                  secondPaletteBase, 1U, paletteX + index, paletteY,
                  static_cast<std::uint16_t>(0x1234U + index * 0x0101U)),
              "seed a second PSMT4 PSMCT16 CSM2 palette row");
    }

    const std::uint64_t texclut = makeTexclut(1U, 2U, paletteY);
    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt4, paletteBase,
        hardware_data::gs::kClutPsmct16, 1U, 31U, 2U);
    GsClut clut;
    check(clut.loadCsm2(memory, tex0, texclut),
          "PSMT4 CSM2 loads sixteen PSMCT16 entries into CSA bank 31");

    GsClutEntry first{};
    GsClutEntry last{};
    check(clut.readEntry(496U, first) && first.rawValue == 0x8000U &&
              first.colorStorageMode == hardware_data::gs::kClutPsmct16,
          "CSA 31 starts at temporary CLUT entry 496");
    check(clut.readEntry(511U, last) &&
              last.rawValue == 0x8000U + 15U * 0x0311U &&
              !clut.readEntry(0U, last),
          "PSMT4 CSA 31 writes sixteen entries without wrapping");

    constexpr std::uint8_t indices[4] = {0U, 1U, 15U, 8U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt4Pixel(
                  textureBase, textureDbw, x, 0U, indices[x]),
              "write a PSMT4 texture index into alternating nibble lanes");
    }
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        GsClutEntry resolved{};
        check(clut.resolveIndexedTexel(
                  memory, tex0, textureBase, textureDbw, x, 0U, resolved) &&
                  resolved.rawValue == 0x8000U +
                      static_cast<std::uint32_t>(indices[x]) * 0x0311U,
              "PSMT4 texel lookup extracts its nibble and applies CSA bank 31");
    }

    const std::uint64_t secondTex0 = makeTex0(
        hardware_data::gs::kPsmt4, secondPaletteBase,
        hardware_data::gs::kClutPsmct16, 1U, 1U, 1U);
    check(clut.loadCsm2(memory, secondTex0, texclut),
          "a second PSMT4 CSM2 load populates CSA bank one");
    const bool csa1Valid = clut.readEntry(16U, first);
    const bool csa31LastValid = clut.readEntry(511U, last);
    check(csa1Valid && first.rawValue == 0x1234U &&
              csa31LastValid &&
              last.rawValue == 0x8000U + 15U * 0x0311U,
          "loading CSA bank one preserves the final entry of CSA bank 31");

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt4, secondPaletteBase,
                       hardware_data::gs::kClutPsmct16, 1U, 0U, 0U),
              texclut),
          "CLD zero does not reload the PSMT4 palette");
}

void testPsmt8Csm2CsaUsesExtendedTemporaryClutAndResolvesIndices() {
    GsLocalMemory memory;
    constexpr std::uint32_t paletteBase = 0x21U;
    constexpr std::uint32_t paletteDbw = 5U;
    constexpr std::uint32_t cou = 1U;
    constexpr std::uint32_t cov = 5U;
    constexpr std::uint32_t textureBase = 0x180U;
    constexpr std::uint32_t textureDbw = 2U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        check(memory.writePsmct16Pixel(
                  paletteBase, paletteDbw, cou * 16U + index, cov,
                  static_cast<std::uint16_t>(0xA000U + index)),
              "seed PSMT8 CSM2 palette entries for extended CSA addressing");
    }

    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt8, paletteBase,
        hardware_data::gs::kClutPsmct16, 1U, 31U, 1U);
    GsClut clut;
    check(clut.loadCsm2(
              memory, tex0, makeTexclut(paletteDbw, cou, cov)),
          "PSMT8 CSM2 loads 256 entries from the last CSA bank");

    GsClutEntry entry{};
    check(clut.readEntry(496U, entry) && entry.rawValue == 0xA000U &&
              clut.readEntry(511U, entry) && entry.rawValue == 0xA00FU,
          "CSA 31 begins at temporary CLUT entry 496");
    check(clut.readEntry(512U, entry) && entry.rawValue == 0xA010U &&
              clut.readEntry(751U, entry) && entry.rawValue == 0xA0FFU &&
              !clut.readEntry(0U, entry),
          "PSMT8 CSA 31 stores entries 496..751 without wrapping to zero");

    constexpr std::uint8_t indices[4] = {0U, 15U, 16U, 255U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt8Pixel(
                  textureBase, textureDbw, x, 0U, indices[x]),
              "write PSMT8 texture indices for CLUT lookup");
    }
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        GsClutEntry resolved{};
        check(clut.resolveIndexedTexel(
                  memory, tex0, textureBase, textureDbw, x, 0U, resolved) &&
                  resolved.rawValue == 0xA000U + indices[x],
              "PSMT8 texel lookup resolves the extended CSA 31 palette range");
    }
}

void testCsm2SupportsPsmct32AndPsmct24Palettes() {
    GsLocalMemory memory;
    constexpr std::uint32_t paletteBase32 = 0x51U;
    // A 256-entry row spans multiple GS pages; do not overlap CBP ranges.
    constexpr std::uint32_t paletteBase24 = 0x151U;
    constexpr std::uint32_t cbw = 5U;
    constexpr std::uint32_t cou = 2U;
    constexpr std::uint32_t cov = 11U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        check(memory.writePsmct32Pixel(
                  paletteBase32, cbw, cou * 16U + index, cov,
                  0xA5000000U | (0x00010000U + index)),
              "seed a CPSM32 palette row");
        check(memory.writePsmct32Pixel(
                  paletteBase24, cbw, cou * 16U + index, cov,
                  0x5A000000U | (0x00020000U + index)),
              "seed a CPSM24 palette row using the 32-bit VRAM layout");
    }

    GsClut clut;
    const std::uint64_t texclut = makeTexclut(cbw, cou, cov);
    const std::uint64_t tex0_32 = makeTex0(
        hardware_data::gs::kPsmt8, paletteBase32,
        hardware_data::gs::kClutPsmct32, 1U, 15U, 1U);
    check(clut.loadCsm2(memory, tex0_32, texclut),
          "CSM2 accepts CPSM32 and loads 256 PSMT8 palette entries");
    GsClutEntry entry{};
    check(clut.readEntry(240U, entry) &&
              entry.rawValue == 0xA5010000U &&
              entry.colorStorageMode == hardware_data::gs::kClutPsmct32 &&
              clut.readEntry(495U, entry) &&
              entry.rawValue == 0xA50100FFU,
          "CPSM32 uses the four-bit CSA offset and preserves full source words");

    constexpr std::uint32_t textureBase8 = 0x1A0U;
    constexpr std::uint8_t psmt8Indices[6] = {0U, 15U, 16U, 31U, 32U, 255U};
    for (std::uint32_t i = 0U; i < 6U; ++i) {
        check(memory.writePsmt8Pixel(
                  textureBase8, 2U, i, 0U, psmt8Indices[i]),
              "seed PSMT8 texels for the CPSM32 CLUT lane-order test");
    }
    const auto swizzled4 = [](std::uint32_t index) {
        return (index & 0x01U) | ((index & 0x08U) >> 2U) |
               ((index & 0x02U) << 1U) | ((index & 0x04U) << 1U);
    };
    for (std::uint32_t i = 0U; i < 6U; ++i) {
        GsClutEntry resolved{};
        check(clut.resolveIndexedTexel(
                  memory, tex0_32, textureBase8, 2U, i, 0U, resolved) &&
                  resolved.rawValue ==
                      0xA5010000U + swizzled4(psmt8Indices[i] & 0x0FU),
              "CPSM32 PSMT8 lookup applies 16-entry swizzling and CSA 15 clamp");
    }

    const std::uint64_t tex0_24 = makeTex0(
        hardware_data::gs::kPsmt8, paletteBase24,
        hardware_data::gs::kClutPsmct24, 1U, 0U, 1U);
    check(clut.loadCsm2(memory, tex0_24, texclut) &&
              clut.readEntry(0U, entry) &&
              entry.rawValue == 0x5A020000U &&
              entry.colorStorageMode == hardware_data::gs::kClutPsmct24,
          "CSM2 accepts CPSM24 through its documented 32-bit VRAM storage path");
    for (std::uint32_t i = 0U; i < 6U; ++i) {
        GsClutEntry resolved{};
        const std::uint32_t paletteIndex = psmt8Indices[i];
        const std::uint32_t expectedIndex =
            (paletteIndex & 0xF0U) + swizzled4(paletteIndex & 0x0FU);
        check(clut.resolveIndexedTexel(
                  memory, tex0_24, textureBase8, 2U, i, 0U, resolved) &&
                  resolved.rawValue == 0x5A020000U + expectedIndex,
              "CPSM24 PSMT8 lookup resolves its 16-entry swizzled block");
    }

    constexpr std::uint32_t textureBase4 = 0x1B0U;
    constexpr std::uint8_t psmt4Indices[6] = {0U, 1U, 2U, 8U, 12U, 15U};
    for (std::uint32_t i = 0U; i < 6U; ++i) {
        check(memory.writePsmt4Pixel(
                  textureBase4, 2U, i, 0U, psmt4Indices[i]),
              "seed PSMT4 texels for the CPSM32/24 CLUT swizzle test");
    }

    const std::uint64_t tex0_32_4 = makeTex0(
        hardware_data::gs::kPsmt4, paletteBase32,
        hardware_data::gs::kClutPsmct32, 1U, 3U, 1U);
    check(clut.loadCsm2(memory, tex0_32_4, texclut),
          "CSM2 loads a sixteen-color CPSM32 bank for PSMT4");
    for (std::uint32_t i = 0U; i < 6U; ++i) {
        GsClutEntry resolved{};
        check(clut.resolveIndexedTexel(
                  memory, tex0_32_4, textureBase4, 2U, i, 0U, resolved) &&
                  resolved.rawValue ==
                      0xA5010000U + swizzled4(psmt4Indices[i]),
              "CPSM32 PSMT4 lookup uses the swizzled CSA bank");
    }

    const std::uint64_t tex0_24_4 = makeTex0(
        hardware_data::gs::kPsmt4, paletteBase24,
        hardware_data::gs::kClutPsmct24, 1U, 2U, 1U);
    check(clut.loadCsm2(memory, tex0_24_4, texclut),
          "CSM2 loads a sixteen-color CPSM24 bank for PSMT4");
    for (std::uint32_t i = 0U; i < 6U; ++i) {
        GsClutEntry resolved{};
        check(clut.resolveIndexedTexel(
                  memory, tex0_24_4, textureBase4, 2U, i, 0U, resolved) &&
                  resolved.rawValue ==
                      0x5A020000U + swizzled4(psmt4Indices[i]),
              "CPSM24 PSMT4 lookup uses the swizzled CSA bank");
    }
}

void seedPsmct16Row(GsLocalMemory& memory,
                    std::uint32_t cbp,
                    std::uint16_t prefix) {
    constexpr std::uint32_t cbw = 4U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        check(memory.writePsmct16Pixel(
                  cbp, cbw, index, 0U,
                  static_cast<std::uint16_t>(prefix + index)),
              "seed a complete PSMCT16 CSM2 row for CLD tests");
    }
}

void testCldReloadAndBasePointerCacheRules() {
    GsLocalMemory memory;
    seedPsmct16Row(memory, 0x40U, 0xA000U);
    seedPsmct16Row(memory, 0x41U, 0xB000U);
    seedPsmct16Row(memory, 0x42U, 0xC000U);
    seedPsmct16Row(memory, 0x43U, 0xD000U);
    constexpr std::uint32_t cbw = 4U;
    GsClut clut;
    GsClutEntry entry{};
    const auto tex0 = [](std::uint32_t cbp, std::uint32_t cld) {
        return makeTex0(hardware_data::gs::kPsmt8, cbp,
                        hardware_data::gs::kClutPsmct16, 1U, 0U, cld);
    };
    const std::uint64_t texclut = makeTexclut(cbw, 0U, 0U);

    check(clut.loadCsm2(memory, tex0(0x40U, 2U), texclut) &&
              clut.cachedBasePointer0() == 0x40U && clut.loadCount() == 1U,
          "CLD 2 reloads and records CBP0 after a successful palette read");
    check(clut.readEntry(0U, entry) && entry.rawValue == 0xA000U,
          "CLD 2 loads the selected PSMCT16 source row");

    check(memory.writePsmct16Pixel(0x40U, cbw, 0U, 0U, 0xEEEEU),
          "modify source data under the cached CBP0 address");
    check(!clut.loadCsm2(memory, tex0(0x40U, 4U), texclut) &&
              clut.loadCount() == 1U && clut.readEntry(0U, entry) &&
              entry.rawValue == 0xA000U,
          "CLD 4 skips reload when CBP equals CBP0");

    check(clut.loadCsm2(memory, tex0(0x41U, 4U), texclut) &&
              clut.cachedBasePointer0() == 0x41U &&
              clut.readEntry(0U, entry) && entry.rawValue == 0xB000U,
          "CLD 4 reloads and updates CBP0 when the base pointer changes");

    check(clut.loadCsm2(memory, tex0(0x42U, 3U), texclut) &&
              clut.cachedBasePointer1() == 0x42U,
          "CLD 3 reloads and updates the independent CBP1 cache");
    check(memory.writePsmct16Pixel(0x42U, cbw, 0U, 0U, 0xEEEEU),
          "modify source data under the cached CBP1 address");
    check(!clut.loadCsm2(memory, tex0(0x42U, 5U), texclut) &&
              clut.readEntry(0U, entry) && entry.rawValue == 0xC000U,
          "CLD 5 skips reload when CBP equals CBP1");
    check(clut.loadCsm2(memory, tex0(0x43U, 5U), texclut) &&
              clut.cachedBasePointer1() == 0x43U &&
              clut.readEntry(0U, entry) && entry.rawValue == 0xD000U,
          "CLD 5 reloads and updates CBP1 when the base pointer changes");

    check(memory.writePsmct16Pixel(0x43U, cbw, 0U, 0U, 0xDDDDU) &&
              clut.loadCsm2(memory, tex0(0x43U, 1U), texclut) &&
              clut.loadCount() == 5U && clut.readEntry(0U, entry) &&
              entry.rawValue == 0xDDDDU,
          "CLD 1 always reloads even when CBP has not changed");

    const std::uint64_t loadCount = clut.loadCount();
    check(!clut.loadCsm2(memory, tex0(0x43U, 0U), texclut) &&
              !clut.loadCsm2(memory, tex0(0x43U, 6U), texclut) &&
              !clut.loadCsm2(memory, tex0(0x43U, 7U), texclut) &&
              clut.loadCount() == loadCount,
          "CLD 0, 6 and 7 leave the temporary CLUT buffer unchanged");
}

void testUnsupportedCsm2InputsFailWithoutCacheMutation() {
    GsLocalMemory memory;
    GsClut clut;
    const std::uint64_t texclut = makeTexclut(1U, 0U, 0U);

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmct32, 0x55U,
                       hardware_data::gs::kClutPsmct16, 1U, 0U, 2U),
              texclut) &&
              clut.cachedBasePointer0() == 0U,
          "non-indexed texture formats do not trigger CLUT loads");

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       0x0BU, 1U, 0U, 2U),
              texclut) &&
              clut.cachedBasePointer0() == 0U,
          "unknown CPSM values do not update the CLD cache");

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       hardware_data::gs::kClutPsmct16, 0U, 0U, 2U),
              texclut) &&
              clut.cachedBasePointer0() == 0U,
          "CSM1 is not mistakenly handled by the CSM2 loader");

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       hardware_data::gs::kClutPsmct16, 1U, 0U, 2U),
              0U) &&
              clut.cachedBasePointer0() == 0U &&
              clut.loadCount() == 0U,
          "zero-width TEXCLUT fails without updating CLD cache");
}
void configureHostToLocalPsmct16(EeMemoryBus& bus,
                                 std::uint32_t basePointer,
                                 std::uint32_t x,
                                 std::uint32_t y) {
    const std::uint64_t bitbltbuf =
        (static_cast<std::uint64_t>(basePointer & 0x3FFFU) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct16) << 56U);
    const std::uint64_t trxpos =
        (static_cast<std::uint64_t>(x & 0x7FFU) << 32U) |
        (static_cast<std::uint64_t>(y & 0x7FFU) << 48U);
    const std::uint64_t trxreg = 16ULL | (1ULL << 32U);
    check(bus.write64(0xB2000500U, bitbltbuf).succeeded(),
          "configure PSMCT16 palette-source BITBLTBUF");
    check(bus.write64(0xB2000510U, trxpos).succeeded(),
          "configure PSMCT16 palette-source TRXPOS");
    check(bus.write64(0xB2000520U, trxreg).succeeded(),
          "configure PSMCT16 palette-source TRXREG");
    check(bus.write64(0xB2000530U, 0U).succeeded(),
          "start host-to-local PSMCT16 palette transfer");
}

void uploadPaletteRow(EeMemoryBus& bus,
                      std::uint32_t basePointer,
                      const std::array<std::uint16_t, 16U>& values) {
    configureHostToLocalPsmct16(bus, basePointer, 16U, 7U);
    constexpr std::uint64_t imageTag =
        2ULL | (1ULL << 15U) | (2ULL << 58U);
    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "begin two-qword GIF IMAGE for a PSMCT16 CLUT source");
    for (std::uint32_t qword = 0U; qword < 2U; ++qword) {
        const std::uint32_t offset = qword * 8U;
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            low |= static_cast<std::uint64_t>(values[offset + lane]) <<
                   (lane * 16U);
            high |= static_cast<std::uint64_t>(values[offset + 4U + lane]) <<
                    (lane * 16U);
        }
        check(bus.write128(0xB0006000U, low, high).succeeded(),
              "upload eight PSMCT16 palette entries through GIF IMAGE");
    }
}




void testGsLocalToLocalCopiesPsmct32Rectangle() {
    EeMemory memory;
    EeCop0 cop0;
    EeMemoryBus bus(memory, cop0);

    const auto writeGs = [&bus](std::uint32_t address, std::uint64_t value) {
        return bus.write64(address, value).succeeded();
    };
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t sourceBlock = 0x40U;
    constexpr std::uint32_t destinationBlock = 0x80U;
    constexpr std::array<std::uint32_t, 8U> pixels{{
        0x10203040U, 0x21314151U, 0x32425262U, 0x43536373U,
        0x54647484U, 0x65758595U, 0x768696A6U, 0x8797A7B7U
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(writeGs(bitbltbuf, uploadConfig),
          "local-copy setup accepts the source surface upload configuration");
    check(writeGs(trxpos, 0U),
          "local-copy setup accepts the host-upload origin");
    check(writeGs(trxreg, 4U | (2ULL << 32U)),
          "local-copy setup accepts a 4x2 source rectangle");
    check(writeGs(trxdir, 0U),
          "local-copy setup enters host-to-local transfer mode");
    for (std::size_t index = 0U; index < pixels.size(); index += 2U) {
        const std::uint64_t packed = pixels[index] |
            (static_cast<std::uint64_t>(pixels[index + 1U]) << 32U);
        check(writeGs(hwreg, packed),
              "HWREG seeds two PSMCT32 source pixels");
    }

    const std::uint64_t copyConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 0U) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U) |
        (static_cast<std::uint64_t>(destinationBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(writeGs(bitbltbuf, copyConfig),
          "BITBLTBUF selects same-format PSMCT32 source and destination");
    check(writeGs(trxpos, 0U),
          "TRXPOS selects the upper-left corners of both surfaces");
    check(writeGs(trxreg, 4U | (2ULL << 32U)),
          "TRXREG selects the local-copy rectangle");
    check(writeGs(trxdir, 2U),
          "TRXDIR starts a local-to-local transfer");

    bool allPixelsMatch = true;
    for (std::uint32_t y = 0U; y < 2U; ++y) {
        for (std::uint32_t x = 0U; x < 4U; ++x) {
            std::uint32_t actual = 0U;
            allPixelsMatch = bus.readGsLocalMemoryPsmct32(
                destinationBlock, 1U, x, y, actual) &&
                actual == pixels[y * 4U + x] && allPixelsMatch;
        }
    }
    check(allPixelsMatch,
          "local-to-local PSMCT32 copy preserves every pixel in the rectangle");
}

void testGsLocalToLocalReverseXPreservesOverlappingCopy() {
    EeMemory memory;
    EeCop0 cop0;
    EeMemoryBus bus(memory, cop0);

    const auto writeGs = [&bus](std::uint32_t address, std::uint64_t value) {
        return bus.write64(address, value).succeeded();
    };
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t baseBlock = 0x100U;
    constexpr std::array<std::uint32_t, 6U> initial{{
        0x11111111U, 0x22222222U, 0x33333333U,
        0x44444444U, 0x55555555U, 0x66666666U
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(baseBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(writeGs(bitbltbuf, uploadConfig),
          "overlap test selects its PSMCT32 surface");
    check(writeGs(trxpos, 0U), "overlap test sets the upload origin");
    check(writeGs(trxreg, 6U | (1ULL << 32U)),
          "overlap test uploads six pixels");
    check(writeGs(trxdir, 0U), "overlap test enters host-to-local mode");
    for (std::size_t index = 0U; index < initial.size(); index += 2U) {
        const std::uint64_t packed = initial[index] |
            (static_cast<std::uint64_t>(initial[index + 1U]) << 32U);
        check(writeGs(hwreg, packed), "overlap test seeds two pixels");
    }

    const std::uint64_t sameSurface =
        static_cast<std::uint64_t>(baseBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U) |
        (static_cast<std::uint64_t>(baseBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(writeGs(bitbltbuf, sameSurface),
          "overlap test configures one surface as source and destination");

    // DIR=2 scans from the upper-right toward the lower-left. With the
    // same rectangle shifted one pixel right, this is the safe copy order.
    const std::uint64_t reverseCopy =
        (static_cast<std::uint64_t>(0U) << 0U) |
        (static_cast<std::uint64_t>(0U) << 16U) |
        (static_cast<std::uint64_t>(1U) << 32U) |
        (static_cast<std::uint64_t>(0U) << 48U) |
        (2ULL << 59U);
    check(writeGs(trxpos, reverseCopy),
          "overlap test selects a one-pixel-right destination and reverse-X order");
    check(writeGs(trxreg, 5U | (1ULL << 32U)),
          "overlap test selects five source pixels");
    check(writeGs(trxdir, 2U),
          "overlap test executes local-to-local reverse-X copy");

    constexpr std::array<std::uint32_t, 6U> expected{{
        0x11111111U, 0x11111111U, 0x22222222U,
        0x33333333U, 0x44444444U, 0x55555555U
    }};
    bool allPixelsMatch = true;
    for (std::uint32_t x = 0U; x < expected.size(); ++x) {
        std::uint32_t actual = 0U;
        allPixelsMatch = bus.readGsLocalMemoryPsmct32(
            baseBlock, 1U, x, 0U, actual) &&
            actual == expected[x] && allPixelsMatch;
    }
    check(allPixelsMatch,
          "reverse-X local copy preserves the original source for overlapping rectangles");
}

void testGsLocalToLocalReverseYPreservesOverlappingCopy() {
    EeMemory memory;
    EeCop0 cop0;
    EeMemoryBus bus(memory, cop0);

    const auto writeGs = [&bus](std::uint32_t address, std::uint64_t value) {
        return bus.write64(address, value).succeeded();
    };
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t baseBlock = 0x140U;
    constexpr std::array<std::uint32_t, 6U> initial{{
        0x10101010U, 0x20202020U,
        0x30303030U, 0x40404040U,
        0x50505050U, 0x60606060U
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(baseBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(writeGs(bitbltbuf, uploadConfig),
          "vertical overlap test selects its PSMCT32 surface");
    check(writeGs(trxpos, 0U), "vertical overlap test sets the upload origin");
    check(writeGs(trxreg, 2U | (3ULL << 32U)),
          "vertical overlap test uploads a 2x3 rectangle");
    check(writeGs(trxdir, 0U), "vertical overlap test enters host-to-local mode");
    for (std::size_t index = 0U; index < initial.size(); index += 2U) {
        const std::uint64_t packed = initial[index] |
            (static_cast<std::uint64_t>(initial[index + 1U]) << 32U);
        check(writeGs(hwreg, packed), "vertical overlap test seeds two pixels");
    }

    const std::uint64_t sameSurface =
        static_cast<std::uint64_t>(baseBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U) |
        (static_cast<std::uint64_t>(baseBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(writeGs(bitbltbuf, sameSurface),
          "vertical overlap test configures one surface as source and destination");

    // DIR=1 scans bottom-to-top. Copying two top rows one row down must read
    // the lower source row first, before the destination overwrites it.
    const std::uint64_t reverseRows =
        (1ULL << 48U) | (1ULL << 59U);
    check(writeGs(trxpos, reverseRows),
          "vertical overlap test selects a one-row-down destination and reverse-Y order");
    check(writeGs(trxreg, 2U | (2ULL << 32U)),
          "vertical overlap test selects the 2x2 copy rectangle");
    check(writeGs(trxdir, 2U),
          "vertical overlap test executes local-to-local reverse-Y copy");

    constexpr std::array<std::uint32_t, 6U> expected{{
        0x10101010U, 0x20202020U,
        0x10101010U, 0x20202020U,
        0x30303030U, 0x40404040U
    }};
    bool allPixelsMatch = true;
    for (std::uint32_t y = 0U; y < 3U; ++y) {
        for (std::uint32_t x = 0U; x < 2U; ++x) {
            std::uint32_t actual = 0U;
            allPixelsMatch = bus.readGsLocalMemoryPsmct32(
                baseBlock, 1U, x, y, actual) &&
                actual == expected[y * 2U + x] && allPixelsMatch;
        }
    }
    check(allPixelsMatch,
          "reverse-Y local copy preserves the original source for overlapping rectangles");
}

void testGsLocalToHostStreamsPsmct32AndHonorsBusDirection() {
    EeMemory memory;
    EeCop0 cop0;
    EeMemoryBus bus(memory, cop0);

    const auto writeGs = [&bus](std::uint32_t address, std::uint64_t value) {
        return bus.write64(address, value).succeeded();
    };
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t sourceBlock = 0x180U;
    constexpr std::array<std::uint32_t, 4U> pixels{{
        0x10293847U, 0x213A4958U, 0x324B5A69U, 0x435C6B7AU
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(writeGs(bitbltbuf, uploadConfig),
          "local-to-host setup selects its PSMCT32 source allocation");
    check(writeGs(trxpos, 0U), "local-to-host setup selects upload origin");
    check(writeGs(trxreg, 4U | (1ULL << 32U)),
          "local-to-host setup selects four source pixels");
    check(writeGs(trxdir, 0U), "local-to-host setup enters host-to-local mode");
    const std::uint64_t uploadLow =
        pixels[0U] | (static_cast<std::uint64_t>(pixels[1U]) << 32U);
    const std::uint64_t uploadHigh =
        pixels[2U] | (static_cast<std::uint64_t>(pixels[3U]) << 32U);
    check(writeGs(hwreg, uploadLow) && writeGs(hwreg, uploadHigh),
          "local-to-host setup seeds the source pixels in GS local memory");

    const std::uint64_t sourceConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(writeGs(bitbltbuf, sourceConfig),
          "BITBLTBUF selects the PSMCT32 local-to-host source");
    check(writeGs(trxpos, 0U), "TRXPOS selects the source rectangle origin");
    check(writeGs(trxreg, 4U | (1ULL << 32U)),
          "TRXREG selects the source rectangle dimensions");
    check(writeGs(trxdir, 1U),
          "TRXDIR starts the local-to-host readback stream");

    std::uint64_t low = 0U;
    std::uint64_t high = 0U;
    check(!bus.readGsLocalToHostQword(low, high),
          "local-to-host data is blocked while BUSDIR remains host-to-local");
    check(writeGs(busdir, 1U),
          "BUSDIR switches the host interface to GS-to-EE readback");
    check(bus.readGsLocalToHostQword(low, high) &&
              low == uploadLow && high == uploadHigh,
          "one readback quadword returns all four PSMCT32 source pixels");
    check(bus.gsLocalToHostPixelsRemaining() == 0U &&
              !bus.readGsLocalToHostQword(low, high),
          "PSMCT32 readback stops after the requested rectangle is consumed");
    check(writeGs(busdir, 0U),
          "BUSDIR returns to host-to-GS direction after readback");
}

void testGsLocalToHostPsmct24CarriesPixelAcrossQwordBoundary() {
    EeMemory memory;
    EeCop0 cop0;
    EeMemoryBus bus(memory, cop0);

    const auto writeGs = [&bus](std::uint32_t address, std::uint64_t value) {
        return bus.write64(address, value).succeeded();
    };
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t sourceBlock = 0x1C0U;
    constexpr std::array<std::uint32_t, 8U> pixels{{
        0x00112233U, 0x00445566U, 0x00778899U, 0x00AABBCCU,
        0x00DDEEFFU, 0x00102030U, 0x00405060U, 0x00708090U
    }};
    std::array<std::uint64_t, 3U> uploadWords{};
    for (std::size_t pixel = 0U; pixel < pixels.size(); ++pixel) {
        for (std::uint32_t byte = 0U; byte < 3U; ++byte) {
            const std::size_t byteOffset = pixel * 3U + byte;
            uploadWords[byteOffset / 8U] |=
                static_cast<std::uint64_t>(
                    (pixels[pixel] >> (byte * 8U)) & 0xFFU) <<
                ((byteOffset % 8U) * 8U);
        }
    }

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct24) << 56U);
    check(writeGs(bitbltbuf, uploadConfig),
          "PSMCT24 readback setup selects its host-upload allocation");
    check(writeGs(trxpos, 0U), "PSMCT24 readback setup selects upload origin");
    check(writeGs(trxreg, 8U | (1ULL << 32U)),
          "PSMCT24 readback setup selects eight source pixels");
    check(writeGs(trxdir, 0U), "PSMCT24 readback setup enters upload mode");
    bool uploaded = true;
    for (const std::uint64_t word : uploadWords) {
        uploaded = writeGs(hwreg, word) && uploaded;
    }
    check(uploaded, "PSMCT24 setup uploads three quadwords of packed RGB bytes");

    const std::uint64_t sourceConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct24) << 24U);
    check(writeGs(bitbltbuf, sourceConfig),
          "BITBLTBUF selects the PSMCT24 local-to-host source");
    check(writeGs(trxpos, 0U), "TRXPOS selects the source rectangle origin");
    check(writeGs(trxreg, 8U | (1ULL << 32U)),
          "TRXREG selects eight PSMCT24 pixels");
    check(writeGs(busdir, 1U),
          "BUSDIR opens the GS-to-EE readback direction");
    check(writeGs(trxdir, 1U),
          "TRXDIR starts PSMCT24 local-to-host readback");

    std::array<std::uint64_t, 2U> expected{};
    for (std::size_t i = 0U; i < uploadWords.size(); ++i) {
        if (i < 2U) expected[i] = uploadWords[i];
    }
    std::uint64_t low = 0U;
    std::uint64_t high = 0U;
    check(bus.readGsLocalToHostQword(low, high) &&
              low == expected[0U] && high == expected[1U],
          "first PSMCT24 readback quadword preserves the sequential 24-bit stream");
    check(bus.readGsLocalToHostQword(low, high) &&
              low == uploadWords[2U] && high == 0U,
          "second PSMCT24 readback quadword carries the trailing pixel bytes and zero-pads");
    check(!bus.readGsLocalToHostQword(low, high),
          "PSMCT24 readback ends after two quadwords for eight pixels");
    check(writeGs(busdir, 0U),
          "PSMCT24 readback returns BUSDIR to host-to-GS direction");
}

void testDirectEeHwregWritesFeedPsmct16sTransfer() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t paletteBase = 0x2CU;
    constexpr std::uint32_t paletteX = 32U;
    constexpr std::uint32_t paletteY = 9U;
    std::array<std::uint16_t, 16U> palette{};
    for (std::uint32_t i = 0U; i < palette.size(); ++i) {
        palette[i] = static_cast<std::uint16_t>(0xA201U + i * 0x0107U);
    }

    const std::uint64_t bitbltbuf =
        (static_cast<std::uint64_t>(paletteBase) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct16s) << 56U);
    const std::uint64_t trxpos =
        (static_cast<std::uint64_t>(paletteX) << 32U) |
        (static_cast<std::uint64_t>(paletteY) << 48U);
    const std::uint64_t trxreg = 16ULL | (1ULL << 32U);
    check(bus.write64(0xB2000500U, bitbltbuf).succeeded() &&
              bus.write64(0xB2000510U, trxpos).succeeded() &&
              bus.write64(0xB2000520U, trxreg).succeeded() &&
              bus.write64(0xB2000530U, 0U).succeeded(),
          "configure PSMCT16S before direct EE HWREG writes");

    for (std::uint32_t qword = 0U; qword < 4U; ++qword) {
        const std::uint32_t offset = qword * 4U;
        std::uint64_t packedPixels = 0U;
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            packedPixels |= static_cast<std::uint64_t>(palette[offset + lane]) <<
                            (lane * 16U);
        }
        check(bus.write64(0xB2000540U, packedPixels).succeeded(),
              "write four PSMCT16S pixels through the direct EE HWREG address");
    }
    check(bus.gsImageTransferPixelsRemaining() == 0U,
          "direct EE HWREG writes complete the transfer rectangle");

    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt4, paletteBase,
        hardware_data::gs::kClutPsmct16s, 1U, 2U, 1U);
    const std::uint64_t texclut = makeTexclut(1U, 2U, paletteY);
    check(bus.write64(0xB20001C0U, texclut).succeeded() &&
              bus.write64(0xB2000060U, tex0).succeeded(),
          "load CSM2 CPSM16S after direct HWREG upload");

    for (std::uint32_t i = 0U; i < palette.size(); ++i) {
        GsClutEntry entry{};
        check(bus.readGsClutEntry(32U + i, entry) &&
                  entry.valid &&
                  entry.colorStorageMode == hardware_data::gs::kClutPsmct16s &&
                  entry.rawValue == palette[i],
              "CLUT CSM2 observes pixels written through the direct EE HWREG path");
    }
}

void testGifAdHwregStreamsPsmct16sIntoSwizzledLocalMemory() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t paletteBase = 0x2BU;
    constexpr std::uint32_t paletteX = 32U;
    constexpr std::uint32_t paletteY = 8U;
    std::array<std::uint16_t, 16U> palette{};
    for (std::uint32_t i = 0U; i < palette.size(); ++i) {
        palette[i] = static_cast<std::uint16_t>(0x9201U + i * 0x0103U);
    }

    const std::uint64_t bitbltbuf =
        (static_cast<std::uint64_t>(paletteBase) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct16s) << 56U);
    const std::uint64_t trxpos =
        (static_cast<std::uint64_t>(paletteX) << 32U) |
        (static_cast<std::uint64_t>(paletteY) << 48U);
    const std::uint64_t trxreg = 16ULL | (1ULL << 32U);
    check(bus.write64(0xB2000500U, bitbltbuf).succeeded() &&
              bus.write64(0xB2000510U, trxpos).succeeded() &&
              bus.write64(0xB2000520U, trxreg).succeeded() &&
              bus.write64(0xB2000530U, 0U).succeeded(),
          "configure a 16-pixel PSMCT16S transfer before HWREG writes");
    check(bus.gsImageTransferPixelsRemaining() == 16U,
          "TRXDIR opens the PSMCT16S host-to-local transfer");

    constexpr std::uint64_t packedAdTag =
        4ULL | (1ULL << 15U) | (1ULL << 60U);
    check(bus.write128(0xB0006000U, packedAdTag, 0x0EU).succeeded(),
          "begin four GIF PACKED/A+D writes using the HWREG descriptor");

    for (std::uint32_t qword = 0U; qword < 4U; ++qword) {
        const std::uint32_t offset = qword * 4U;
        std::uint64_t packedPixels = 0U;
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            packedPixels |= static_cast<std::uint64_t>(palette[offset + lane]) <<
                            (lane * 16U);
        }
        check(bus.write128(0xB0006000U, packedPixels,
                           hardware_data::gs::kRegisterHwreg).succeeded(),
              "send four PSMCT16S pixels through one A+D HWREG write");
    }

    check(bus.gsImageTransferPixelsRemaining() == 0U,
          "A+D HWREG writes complete the declared PSMCT16S rectangle");

    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt4, paletteBase,
        hardware_data::gs::kClutPsmct16s, 1U, 2U, 1U);
    const std::uint64_t texclut = makeTexclut(1U, 2U, paletteY);
    check(bus.write64(0xB20001C0U, texclut).succeeded() &&
              bus.write64(0xB2000060U, tex0).succeeded(),
          "load the CSM2 CPSM16S palette after HWREG upload");

    for (std::uint32_t i = 0U; i < palette.size(); ++i) {
        GsClutEntry entry{};
        check(bus.readGsClutEntry(32U + i, entry) &&
                  entry.valid &&
                  entry.colorStorageMode == hardware_data::gs::kClutPsmct16s &&
                  entry.rawValue == palette[i],
              "CLUT CSM2 reads the exact pixels previously sent through HWREG");
    }
}

void testGifImageUploadsPsmct16sThroughItsSwizzledAddressPath() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t paletteBase = 0x2AU;
    constexpr std::uint32_t paletteX = 32U;
    constexpr std::uint32_t paletteY = 7U;
    std::array<std::uint16_t, 16U> palette{};
    for (std::uint32_t i = 0U; i < palette.size(); ++i) {
        palette[i] = static_cast<std::uint16_t>(0x8101U + i * 0x0101U);
    }

    const std::uint64_t bitbltbuf =
        (static_cast<std::uint64_t>(paletteBase) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct16s) << 56U);
    const std::uint64_t trxpos =
        (static_cast<std::uint64_t>(paletteX) << 32U) |
        (static_cast<std::uint64_t>(paletteY) << 48U);
    const std::uint64_t trxreg = 16ULL | (1ULL << 32U);
    check(bus.write64(0xB2000500U, bitbltbuf).succeeded() &&
              bus.write64(0xB2000510U, trxpos).succeeded() &&
              bus.write64(0xB2000520U, trxreg).succeeded() &&
              bus.write64(0xB2000530U, 0U).succeeded(),
          "configure a 16-pixel PSMCT16S host-to-local transfer");
    check(bus.gsImageTransferPixelsRemaining() == 16U,
          "TRXDIR accepts PSMCT16S as a supported 16-bit transfer");

    constexpr std::uint64_t imageTag =
        2ULL | (1ULL << 15U) | (2ULL << 58U);
    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "begin a two-qword GIF IMAGE transfer for PSMCT16S");
    for (std::uint32_t qword = 0U; qword < 2U; ++qword) {
        const std::uint32_t offset = qword * 8U;
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            low |= static_cast<std::uint64_t>(palette[offset + lane]) <<
                   (lane * 16U);
            high |= static_cast<std::uint64_t>(palette[offset + 4U + lane]) <<
                    (lane * 16U);
        }
        check(bus.write128(0xB0006000U, low, high).succeeded(),
              "upload eight PSMCT16S pixels through each GIF IMAGE qword");
    }
    check(bus.gsImageTransferPixelsRemaining() == 0U,
          "GIF IMAGE consumes the full PSMCT16S transfer rectangle");

    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt4, paletteBase,
        hardware_data::gs::kClutPsmct16s, 1U, 2U, 1U);
    const std::uint64_t texclut = makeTexclut(1U, 2U, paletteY);
    check(bus.write64(0xB20001C0U, texclut).succeeded() &&
              bus.write64(0xB2000060U, tex0).succeeded(),
          "load CSM2 CPSM16S entries from the GIF-uploaded swizzled row");

    for (std::uint32_t i = 0U; i < palette.size(); ++i) {
        GsClutEntry entry{};
        check(bus.readGsClutEntry(32U + i, entry) &&
                  entry.valid &&
                  entry.colorStorageMode == hardware_data::gs::kClutPsmct16s &&
                  entry.rawValue == palette[i],
              "CPSM16S CLUT lookup reads each uploaded PSMCT16S palette entry");
    }
}

void testPsmt8hAndPsmt4hExtractIndicesFromPsmct32HighLanes() {
    GsLocalMemory memory;
    constexpr std::uint32_t paletteBase = 0x30U;
    constexpr std::uint32_t paletteDbw = 5U;
    constexpr std::uint32_t paletteX = 16U;
    constexpr std::uint32_t paletteY = 7U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        check(memory.writePsmct16Pixel(
                  paletteBase, paletteDbw, paletteX + index, paletteY,
                  static_cast<std::uint16_t>(0x8000U + index)),
              "seed common CSM2 PSMCT16 palette for high-index formats");
    }

    constexpr std::uint32_t textureBase = 0x160U;
    constexpr std::uint32_t textureDbw = 2U;
    constexpr std::uint8_t indices8[4] = {0U, 1U, 15U, 255U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        const std::uint32_t word =
            (static_cast<std::uint32_t>(indices8[x]) << 24U) |
            (0x0055AAU + x);
        check(memory.writePsmct32Pixel(
                  textureBase, textureDbw, x, 0U, word),
              "seed PSMT8H index in the high byte of PSMCT32");
    }

    const std::uint64_t texclut = makeTexclut(paletteDbw, 1U, paletteY);
    GsClut clut8h;
    const std::uint64_t tex08h = makeTex0(
        hardware_data::gs::kPsmt8h, paletteBase,
        hardware_data::gs::kClutPsmct16, 1U, 0U, 1U);
    check(clut8h.loadCsm2(memory, tex08h, texclut),
          "CSM2 accepts PSMT8H and loads 256 palette entries");
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        GsClutEntry resolved{};
        check(clut8h.resolveIndexedTexel(
                  memory, tex08h, textureBase, textureDbw, x, 0U, resolved) &&
                  resolved.rawValue == 0x8000U + indices8[x],
              "PSMT8H reads the upper byte and resolves a PSMCT16 CLUT entry");
    }

    constexpr std::uint8_t indices4[4] = {0U, 1U, 7U, 15U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        const std::uint32_t wordHl =
            (static_cast<std::uint32_t>(indices4[x]) << 24U) |
            (0xA0000000U) | (0x000055AAU + x);
        const std::uint32_t wordHh =
            (static_cast<std::uint32_t>(indices4[x]) << 28U) |
            (0x05000000U) | (0x0000AA55U + x);
        check(memory.writePsmct32Pixel(
                  textureBase, textureDbw, x, 1U, wordHl),
              "seed PSMT4HL index in bits 24..27 of PSMCT32");
        check(memory.writePsmct32Pixel(
                  textureBase, textureDbw, x, 2U, wordHh),
              "seed PSMT4HH index in bits 28..31 of PSMCT32");
    }

    for (std::uint32_t variant = 0U; variant < 2U; ++variant) {
        const std::uint32_t format = variant == 0U
            ? hardware_data::gs::kPsmt4hl
            : hardware_data::gs::kPsmt4hh;
        GsClut clut4h;
        const std::uint64_t tex0 = makeTex0(
            format, paletteBase, hardware_data::gs::kClutPsmct16,
            1U, 31U, 1U);
        check(clut4h.loadCsm2(memory, tex0, texclut),
              "CSM2 accepts PSMT4HL/HH and loads sixteen palette entries");
        const std::uint32_t y = variant == 0U ? 1U : 2U;
        for (std::uint32_t x = 0U; x < 4U; ++x) {
            GsClutEntry resolved{};
            check(clut4h.resolveIndexedTexel(
                      memory, tex0, textureBase, textureDbw, x, y, resolved) &&
                      resolved.rawValue == 0x8000U + indices4[x],
                  "PSMT4HL/HH extracts the selected upper nibble and honors CSA31");
        }
    }

    // The CPSM32 path uses the GS 16-color block permutation even for
    // PSMT4HL/HH; verify that high-lane formats are treated as 4-bit indices.
    constexpr std::uint32_t paletteBase32 = 0x60U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writePsmct32Pixel(
                  paletteBase32, 1U, paletteX + index, paletteY,
                  0xA5010000U + index),
              "seed CPSM32 palette words for PSMT4HL swizzle validation");
    }
    GsClut clut4h32;
    const std::uint64_t tex0_4hl_32 = makeTex0(
        hardware_data::gs::kPsmt4hl, paletteBase32,
        hardware_data::gs::kClutPsmct32, 1U, 3U, 1U);
    check(clut4h32.loadCsm2(memory, tex0_4hl_32, makeTexclut(1U, 1U, paletteY)),
          "CSM2 loads sixteen CPSM32 entries for PSMT4HL");
    const auto swizzled4 = [](std::uint32_t index) {
        return (index & 0x01U) | ((index & 0x08U) >> 2U) |
               ((index & 0x02U) << 1U) | ((index & 0x04U) << 1U);
    };
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        GsClutEntry resolved{};
        check(clut4h32.resolveIndexedTexel(
                  memory, tex0_4hl_32, textureBase, textureDbw, x, 1U, resolved) &&
                  resolved.rawValue == 0xA5010000U + swizzled4(indices4[x]),
              "PSMT4HL uses the CPSM32 4-bit CLUT swizzle rather than the 8-bit path");
    }
}

void testPsmct16sSwizzleAndCsm2PaletteLookup() {
    GsLocalMemory memory;
    constexpr std::uint32_t sourceBase = 0x70U;
    constexpr std::uint32_t sourceDbw = 1U;

    // Round-trip a complete 64x64 page to detect collisions in the
    // independent PSMCT16S block permutation and halfword lanes.
    for (std::uint32_t y = 0U; y < 64U; ++y) {
        for (std::uint32_t x = 0U; x < 64U; ++x) {
            const auto value =
                static_cast<std::uint16_t>(1U + y * 64U + x);
            check(memory.writePsmct16sPixel(
                      sourceBase, sourceDbw, x, y, value),
                  "write every PSMCT16S texel in one GS page");
        }
    }
    for (std::uint32_t y = 0U; y < 64U; ++y) {
        for (std::uint32_t x = 0U; x < 64U; ++x) {
            std::uint16_t value = 0U;
            check(memory.readPsmct16sPixel(
                      sourceBase, sourceDbw, x, y, value) &&
                      value == static_cast<std::uint16_t>(1U + y * 64U + x),
                  "read every PSMCT16S texel without address collisions");
        }
    }

    constexpr std::uint32_t paletteX = 16U;
    constexpr std::uint32_t paletteY = 7U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writePsmct16sPixel(
                  sourceBase, sourceDbw, paletteX + index, paletteY,
                  static_cast<std::uint16_t>(0x9000U + index * 0x0111U)),
              "seed PSMCT16S CSM2 palette source entries");
    }

    GsClut clut;
    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt4, sourceBase,
        hardware_data::gs::kClutPsmct16s, 1U, 31U, 1U);
    const std::uint64_t texclut = makeTexclut(1U, 1U, paletteY);
    check(clut.loadCsm2(memory, tex0, texclut),
          "CSM2 loads PSMCT16S using its dedicated block swizzle");
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        GsClutEntry entry{};
        check(clut.readEntry(496U + index, entry) &&
                  entry.rawValue == 0x9000U + index * 0x0111U &&
                  entry.colorStorageMode == hardware_data::gs::kClutPsmct16s,
              "PSMCT16S loads the entire CSA 31 palette bank");
    }

    constexpr std::uint32_t textureBase = 0x120U;
    constexpr std::uint32_t textureDbw = 2U;
    constexpr std::uint8_t indices[4] = {0U, 1U, 7U, 15U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt4Pixel(
                  textureBase, textureDbw, x, 0U, indices[x]),
              "seed PSMT4 indices for PSMCT16S resolution");
        GsClutEntry resolved{};
        check(clut.resolveIndexedTexel(
                  memory, tex0, textureBase, textureDbw, x, 0U, resolved) &&
                  resolved.rawValue ==
                      0x9000U + static_cast<std::uint32_t>(indices[x]) * 0x0111U,
              "PSMT4 resolves PSMCT16S entries through five-bit CSA");
    }

    constexpr std::uint32_t paletteBase8 = 0x170U;
    constexpr std::uint32_t paletteDbw8 = 5U;
    constexpr std::uint32_t paletteX8 = 16U;
    constexpr std::uint32_t paletteY8 = 7U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        check(memory.writePsmct16sPixel(
                  paletteBase8, paletteDbw8, paletteX8 + index, paletteY8,
                  static_cast<std::uint16_t>(0xB000U + index)),
              "seed a full PSMCT16S PSMT8 palette row");
    }
    const std::uint64_t tex0_8 = makeTex0(
        hardware_data::gs::kPsmt8, paletteBase8,
        hardware_data::gs::kClutPsmct16s, 1U, 31U, 1U);
    const std::uint64_t texclut8 = makeTexclut(paletteDbw8, 1U, paletteY8);
    GsClut clut8;
    GsClutEntry entry{};
    check(clut8.loadCsm2(memory, tex0_8, texclut8),
          "PSMT8 CSM2 loads 256 PSMCT16S entries with CSA 31");
    check(clut8.readEntry(496U, entry) && entry.rawValue == 0xB000U &&
              clut8.readEntry(511U, entry) && entry.rawValue == 0xB00FU &&
              clut8.readEntry(512U, entry) && entry.rawValue == 0xB010U &&
              clut8.readEntry(751U, entry) && entry.rawValue == 0xB0FFU &&
              !clut8.readEntry(0U, entry),
          "PSMCT16S PSMT8 CSA31 uses entries 496..751 without wrapping");

    constexpr std::uint32_t textureBase8 = 0x280U;
    constexpr std::uint32_t textureDbw8 = 2U;
    constexpr std::uint8_t indices8[4] = {0U, 15U, 16U, 255U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt8Pixel(
                  textureBase8, textureDbw8, x, 0U, indices8[x]),
              "seed PSMT8 texture indices for PSMCT16S CSA31 lookup");
        GsClutEntry resolved{};
        check(clut8.resolveIndexedTexel(
                  memory, tex0_8, textureBase8, textureDbw8, x, 0U, resolved) &&
                  resolved.rawValue == 0xB000U + indices8[x],
              "PSMT8 resolves PSMCT16S entries in the extended CSA31 range");
    }

    std::uint32_t rgba = 0U;
    check(GsClut::expandEntryToRgba(
              GsClutEntry{0x801FU, hardware_data::gs::kClutPsmct16s, true},
              0x35ULL | (1ULL << 15U) | (0xD0ULL << 32U), rgba) &&
              rgba == 0xD00000F8U,
          "PSMCT16S shares the sixteen-bit TEXA alpha expansion");
}

void testCsm1Psmct16And16sUseTheirHalfwordPermutationTables() {
    GsLocalMemory memory;
    constexpr std::array<std::uint32_t, 16U> t16i4{{
        0U, 2U, 8U, 10U, 16U, 18U, 24U, 26U,
        4U, 6U, 12U, 14U, 20U, 22U, 28U, 30U
    }};
    constexpr std::array<std::uint32_t, 32U> t16i8{{
        0U, 2U, 8U, 10U, 16U, 18U, 24U, 26U,
        4U, 6U, 12U, 14U, 20U, 22U, 28U, 30U,
        1U, 3U, 9U, 11U, 17U, 19U, 25U, 27U,
        5U, 7U, 13U, 15U, 21U, 23U, 29U, 31U
    }};

    constexpr std::uint32_t cbp4 = 0x300U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writeBlockHalfword(
                  cbp4, t16i4[index],
                  static_cast<std::uint16_t>(0x8100U + index)),
              "seed CSM1 PSMCT16 PSMT4 values in their raw block lanes");
    }
    GsClut clut4;
    const std::uint64_t tex04 = makeTex0(
        hardware_data::gs::kPsmt4, cbp4,
        hardware_data::gs::kClutPsmct16, 0U, 2U, 1U);
    check(clut4.load(memory, tex04, 0U),
          "CSM1 dispatch loads PSMCT16 PSMT4 without TEXCLUT");
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        GsClutEntry entry{};
        check(clut4.readEntry(32U + index, entry) &&
                  entry.rawValue == 0x8100U + index,
              "CSM1 PSMCT16 PSMT4 applies the 16-entry halfword permutation");
    }

    constexpr std::uint32_t textureBase4 = 0x390U;
    constexpr std::uint32_t textureDbw4 = 2U;
    constexpr std::uint8_t indices4[4] = {0U, 2U, 9U, 15U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt4Pixel(
                  textureBase4, textureDbw4, x, 0U, indices4[x]),
              "seed PSMT4 texture indices for CSM1 PSMCT16");
        GsClutEntry resolved{};
        check(clut4.resolveIndexedTexel(
                  memory, tex04, textureBase4, textureDbw4, x, 0U, resolved) &&
                  resolved.rawValue == 0x8100U + indices4[x],
              "CSM1 PSMCT16 PSMT4 lookup resolves the CSA-selected halfword bank");
    }

    constexpr std::uint32_t cbp8 = 0x310U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        const std::uint32_t sourceIndex =
            (index & ~0x1FU) + t16i8[index & 0x1FU];
        check(memory.writeBlockHalfword(
                  cbp8, sourceIndex,
                  static_cast<std::uint16_t>(0x9000U + index)),
              "seed all 256 CSM1 PSMCT16 PSMT8 source halfwords");
    }
    GsClut clut8;
    const std::uint64_t tex08 = makeTex0(
        hardware_data::gs::kPsmt8, cbp8,
        hardware_data::gs::kClutPsmct16, 0U, 31U, 1U);
    check(clut8.load(memory, tex08, 0U),
          "CSM1 PSMCT16 PSMT8 loads 256 entries starting at CSA 31");
    GsClutEntry entry{};
    check(clut8.readEntry(496U, entry) && entry.rawValue == 0x9000U &&
              clut8.readEntry(751U, entry) && entry.rawValue == 0x90FFU,
          "CSM1 PSMCT16 PSMT8 preserves the extended CSA destination range");

    const std::uint32_t textureBase = 0x380U;
    constexpr std::uint32_t textureDbw = 2U;
    constexpr std::uint8_t indices[4] = {0U, 15U, 16U, 255U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt8Pixel(
                  textureBase, textureDbw, x, 0U, indices[x]),
              "seed PSMT8 indices for CSM1 PSMCT16 palette lookup");
        GsClutEntry resolved{};
        check(clut8.resolveIndexedTexel(
                  memory, tex08, textureBase, textureDbw, x, 0U, resolved) &&
                  resolved.rawValue == 0x9000U + indices[x],
              "CSM1 PSMCT16 PSMT8 lookup applies CSA without wrapping");
    }

    constexpr std::uint32_t cbp16s = 0x320U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writeBlockHalfword(
                  cbp16s, t16i4[index],
                  static_cast<std::uint16_t>(0xA100U + index)),
              "seed CSM1 PSMCT16S raw block halfwords");
    }
    GsClut clut16s;
    const std::uint64_t tex016s = makeTex0(
        hardware_data::gs::kPsmt4, cbp16s,
        hardware_data::gs::kClutPsmct16s, 0U, 1U, 1U);
    check(clut16s.load(memory, tex016s, 0U),
          "CSM1 PSMCT16S uses the same CLUT halfword permutation");
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(clut16s.readEntry(16U + index, entry) &&
                  entry.rawValue == 0xA100U + index,
              "CSM1 PSMCT16S preserves the CSA destination bank");
    }
}

void testCsm1Psmct32And24UseTheirWordPermutationTables() {
    GsLocalMemory memory;
    constexpr std::array<std::uint32_t, 16U> t32i4{{
        0U, 1U, 4U, 5U, 8U, 9U, 12U, 13U,
        2U, 3U, 6U, 7U, 10U, 11U, 14U, 15U
    }};
    constexpr std::array<std::uint32_t, 16U> t32i8Group{{
        0U, 64U, 16U, 80U, 32U, 96U, 48U, 112U,
        128U, 192U, 144U, 208U, 160U, 224U, 176U, 240U
    }};

    constexpr std::uint32_t cbp4 = 0x330U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writeBlockWord(
                  cbp4, t32i4[index], 0xA2000000U + index),
              "seed CSM1 CPSM32 PSMT4 source words by the 4-bit table");
    }
    GsClut clut4;
    const std::uint64_t tex04 = makeTex0(
        hardware_data::gs::kPsmt4, cbp4,
        hardware_data::gs::kClutPsmct32, 0U, 3U, 1U);
    check(clut4.load(memory, tex04, 0U),
          "CSM1 CPSM32 PSMT4 loads sixteen values into CSA bank three");
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        GsClutEntry entry{};
        check(clut4.readEntry(48U + index, entry) &&
                  entry.rawValue == 0xA2000000U + index,
              "CSM1 CPSM32 PSMT4 applies T32I4 source ordering");
    }

    constexpr std::uint32_t textureBase4 = 0x390U;
    constexpr std::uint32_t textureDbw4 = 2U;
    constexpr std::uint8_t indices4[4] = {0U, 1U, 8U, 15U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt4Pixel(
                  textureBase4, textureDbw4, x, 0U, indices4[x]),
              "seed PSMT4 texture indices for CSM1 CPSM32");
        GsClutEntry resolved{};
        check(clut4.resolveIndexedTexel(
                  memory, tex04, textureBase4, textureDbw4, x, 0U, resolved) &&
                  resolved.rawValue == 0xA2000000U + indices4[x],
              "CSM1 CPSM32 PSMT4 lookup resolves the CSA bank");
    }

    constexpr std::uint32_t cbp8 = 0x340U;
    constexpr std::uint32_t csa = 14U;
    constexpr std::uint32_t destinationBase = csa * 16U;
    for (std::uint32_t destination = destinationBase;
         destination < 256U; ++destination) {
        const std::uint32_t sourceIndex =
            t32i8Group[destination >> 4U] + t32i4[destination & 0x0FU];
        check(memory.writeBlockWord(
                  cbp8, sourceIndex, 0xB3000000U + destination),
              "seed CSM1 CPSM32 PSMT8 source words with T32I8/T32I4");
    }
    GsClut clut8;
    const std::uint64_t tex08 = makeTex0(
        hardware_data::gs::kPsmt8, cbp8,
        hardware_data::gs::kClutPsmct32, 0U, csa, 1U);
    check(clut8.load(memory, tex08, 0U),
          "CSM1 CPSM32 PSMT8 loads destination groups CSA 14 and 15");
    GsClutEntry entry{};
    check(!clut8.readEntry(223U, entry) &&
              clut8.readEntry(224U, entry) && entry.rawValue == 0xB30000E0U &&
              clut8.readEntry(255U, entry) && entry.rawValue == 0xB30000FFU,
          "CSM1 CPSM32 PSMT8 only fills groups from the CSA-selected block");
    constexpr std::uint8_t textureIndices[4] = {224U, 239U, 240U, 255U};
    const std::uint32_t textureBase = 0x360U;
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        check(memory.writePsmt8Pixel(
                  textureBase, 2U, x, 0U, textureIndices[x]),
              "seed PSMT8 indices for CSM1 CPSM32 lookup");
        GsClutEntry resolved{};
        check(clut8.resolveIndexedTexel(
                  memory, tex08, textureBase, 2U, x, 0U, resolved) &&
                  resolved.rawValue == 0xB3000000U + textureIndices[x],
              "CSM1 CPSM32 PSMT8 resolves palette indices from loaded groups");
    }

    constexpr std::uint32_t cbp24 = 0x370U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writeBlockWord(
                  cbp24, t32i4[index], 0x5A000000U + index),
              "seed CSM1 CPSM24 PSMT4 source words");
    }
    GsClut clut24;
    const std::uint64_t tex024 = makeTex0(
        hardware_data::gs::kPsmt4, cbp24,
        hardware_data::gs::kClutPsmct24, 0U, 2U, 1U);
    check(clut24.load(memory, tex024, 0U) &&
              clut24.readEntry(32U, entry) && entry.rawValue == 0x5A000000U,
          "CSM1 CPSM24 uses the 32-bit CLUT source organization");
}

void testTexaExpandsCpsm16AndCpsm24AndPreservesCpsm32() {
    const std::uint64_t texa =
        0x35ULL | (1ULL << 15U) | (0xD0ULL << 32U);
    std::uint32_t rgba = 0U;

    check(GsClut::expandEntryToRgba(
              GsClutEntry{0x801FU, hardware_data::gs::kClutPsmct16, true},
              texa, rgba) &&
              rgba == 0xD00000F8U,
          "TEXA chooses TA1 for a PSMCT16 texel with its alpha bit set");
    check(GsClut::expandEntryToRgba(
              GsClutEntry{0x03E0U, hardware_data::gs::kClutPsmct16, true},
              texa, rgba) &&
              rgba == 0x3500F800U,
          "TEXA chooses TA0 for a PSMCT16 texel with its alpha bit clear");
    check(GsClut::expandEntryToRgba(
              GsClutEntry{0x0000U, hardware_data::gs::kClutPsmct16, true},
              texa, rgba) &&
              rgba == 0U,
          "AEM makes the all-zero PSMCT16 texel transparent");

    check(GsClut::expandEntryToRgba(
              GsClutEntry{0xAB112233U, hardware_data::gs::kClutPsmct24, true},
              texa, rgba) &&
              rgba == 0xAB112233U,
          "CPSM24 CSM2 preserves the complete cached 32-bit CLUT lane");
    check(GsClut::expandEntryToRgba(
              GsClutEntry{0xAB000000U, hardware_data::gs::kClutPsmct24, true},
              texa, rgba) &&
              rgba == 0xAB000000U,
          "CPSM24 CSM2 does not overwrite the cached high byte using TEXA");

    check(GsClut::expandEntryToRgba(
              GsClutEntry{0xA1B2C3D4U, hardware_data::gs::kClutPsmct32, true},
              texa, rgba) &&
              rgba == 0xA1B2C3D4U,
          "PSMCT32 preserves its native RGBA value without TEXA replacement");
    check(GsClut::expandEntryToRgba(
              GsClutEntry{0x801FU, hardware_data::gs::kClutPsmct16s, true},
              texa, rgba) &&
              rgba == 0xD00000F8U,
          "PSMCT16S shares the sixteen-bit TEXA alpha expansion");
    check(!GsClut::expandEntryToRgba(
              GsClutEntry{}, texa, rgba),
          "invalid CLUT entries cannot be expanded");
}

void testGifImageWritesPsmt8hAndPsmt4HighLanesWithoutClobbering() {
    // Direct bit-lane preservation checks first.
    GsLocalMemory local;
    constexpr std::uint32_t base = 0x180U;
    constexpr std::uint32_t dbw = 2U;
    check(local.writePsmct32Pixel(base, dbw, 0U, 0U, 0xA5C0ABCDU),
          "seed one PSMCT32 word before a high-byte write");
    check(local.writePsmt8hPixel(base, dbw, 0U, 0U, 0x12U),
          "write PSMT8H high byte");
    std::uint32_t word = 0U;
    check(local.readPsmct32Pixel(base, dbw, 0U, 0U, word) &&
              word == 0x12C0ABCDU,
          "PSMT8H changes only bits 24..31");
    check(local.writePsmt4hlPixel(base, dbw, 0U, 0U, 0x03U) &&
              local.readPsmct32Pixel(base, dbw, 0U, 0U, word) &&
              word == 0x13C0ABCDU,
          "PSMT4HL changes bits 24..27 but preserves the adjacent high nibble");
    check(local.writePsmt4hhPixel(base, dbw, 0U, 0U, 0x07U) &&
              local.readPsmct32Pixel(base, dbw, 0U, 0U, word) &&
              word == 0x73C0ABCDU,
          "PSMT4HH changes bits 28..31 but preserves the lower high nibble");

    // Exercise GIF IMAGE -> VRAM -> indexed texel -> CSM2 CLUT for all
    // three high-lane formats. Palette index values are deliberately distinct.
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    std::array<std::uint16_t, 16U> palette{};
    for (std::uint32_t i = 0U; i < palette.size(); ++i) {
        palette[i] = static_cast<std::uint16_t>(0xA100U + i);
    }
    uploadPaletteRow(bus, 0x24U, palette);

    constexpr std::uint64_t imageTag =
        1ULL | (1ULL << 15U) | (2ULL << 58U);
    const auto uploadHighFormat = [&](std::uint32_t format,
                                      std::uint32_t textureBase,
                                      std::uint64_t payload) {
        const std::uint64_t bitbltbuf =
            (static_cast<std::uint64_t>(textureBase) << 32U) |
            (2ULL << 48U) |
            (static_cast<std::uint64_t>(format) << 56U);
        const std::uint64_t trxreg = 8ULL | (1ULL << 32U);
        check(bus.write64(0xB2000500U, bitbltbuf).succeeded() &&
                  bus.write64(0xB2000510U, 0U).succeeded() &&
                  bus.write64(0xB2000520U, trxreg).succeeded() &&
                  bus.write64(0xB2000530U, 0U).succeeded(),
              "configure a high-lane indexed IMAGE transfer");
        check(bus.write128(0xB0006000U, imageTag, 0U).succeeded() &&
                  bus.write128(0xB0006000U, payload, 0U).succeeded(),
              "send one packed GIF IMAGE QW of high-lane indices");
    };

    constexpr std::uint8_t indices8[8] = {0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U};
    constexpr std::uint64_t packed8 = 0x0706050403020100ULL;
    uploadHighFormat(hardware_data::gs::kPsmt8h, 0x200U, packed8);
    const std::uint64_t tex08h = makeTex0(
        hardware_data::gs::kPsmt8h, 0x24U,
        hardware_data::gs::kClutPsmct16, 1U, 0U, 1U);
    check(bus.write64(0xB20001C0U, makeTexclut(1U, 1U, 7U)).succeeded() &&
              bus.write64(0xB2000060U, tex08h).succeeded(),
          "load a CSM2 palette for the GIF-written PSMT8H texture");
    for (std::uint32_t x = 0U; x < 8U; ++x) {
        GsClutEntry resolved{};
        check(bus.readGsIndexedTexel(
                  tex08h, 0x200U, 2U, x, 0U, resolved) &&
                  resolved.rawValue == palette[indices8[x]],
              "GIF IMAGE writes PSMT8H upper-byte indices without corrupting lookup");
    }

    constexpr std::uint64_t packed4 = 0x0000000076543210ULL;
    const std::uint8_t expected4[8] = {0U,1U,2U,3U,4U,5U,6U,7U};
    for (std::uint32_t variant = 0U; variant < 2U; ++variant) {
        const std::uint32_t format = variant == 0U
            ? hardware_data::gs::kPsmt4hl
            : hardware_data::gs::kPsmt4hh;
        const std::uint32_t textureBase = variant == 0U ? 0x220U : 0x240U;
        uploadHighFormat(format, textureBase, packed4);
        const std::uint64_t tex0 = makeTex0(
            format, 0x24U, hardware_data::gs::kClutPsmct16,
            1U, 31U, 1U);
        check(bus.write64(0xB20001C0U, makeTexclut(1U, 1U, 7U)).succeeded() &&
                  bus.write64(0xB2000060U, tex0).succeeded(),
              "load a CSM2 palette for the GIF-written PSMT4HL/HH texture");
        for (std::uint32_t x = 0U; x < 8U; ++x) {
            GsClutEntry resolved{};
            check(bus.readGsIndexedTexel(
                      tex0, textureBase, 2U, x, 0U, resolved) &&
                      resolved.rawValue == palette[expected4[x]],
                  "GIF IMAGE writes the selected high nibble and resolves it through the CLUT");
        }
    }
}

void testEeMemoryBusResolvesIndexedTexelsFromTheLoadedClut() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    std::array<std::uint16_t, 16U> palette{};
    palette[0] = 0x801FU; // red, alpha bit set
    palette[1] = 0x03E0U; // green, alpha bit clear
    palette[14] = 0x7C00U; // blue, alpha bit clear
    palette[15] = 0x0000U; // zero texel for AEM
    uploadPaletteRow(bus, 0x24U, palette);

    // Upload an 8x1 PSMT4 texture whose first nibbles are 0, 1, 14, 15.
    const std::uint64_t bitbltbuf =
        (0x100ULL << 32U) | (2ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmt4) << 56U);
    const std::uint64_t trxpos = 0U;
    const std::uint64_t trxreg = 8ULL | (1ULL << 32U);
    check(bus.write64(0xB2000500U, bitbltbuf).succeeded() &&
              bus.write64(0xB2000510U, trxpos).succeeded() &&
              bus.write64(0xB2000520U, trxreg).succeeded() &&
              bus.write64(0xB2000530U, 0U).succeeded(),
          "configure the indexed PSMT4 texture upload");
    constexpr std::uint64_t imageTag =
        1ULL | (1ULL << 15U) | (2ULL << 58U);
    constexpr std::uint64_t packedIndices = 0x0000000000005432FE10ULL;
    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "begin a one-QW GIF upload for an eight-pixel PSMT4 texture");
    check(bus.write128(0xB0006000U, packedIndices, 0U).succeeded(),
          "transfer packed PSMT4 nibbles into GS local memory");

    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt4, 0x24U,
        hardware_data::gs::kClutPsmct16, 1U, 0U, 1U);
    constexpr std::uint64_t texa =
        0x40ULL | (1ULL << 15U) | (0xC0ULL << 32U);
    check(bus.write64(0xB20003B0U, texa).succeeded() &&
              bus.write64(0xB20001C0U, makeTexclut(1U, 1U, 7U)).succeeded() &&
              bus.write64(0xB2000060U, tex0).succeeded(),
          "write TEXA and load the CSM2 PSMT4 palette through TEXCLUT/TEX0");

    constexpr std::uint32_t expectedIndices[4] = {0U, 1U, 14U, 15U};
    constexpr std::uint32_t expectedRgba[4] = {
        0xC00000F8U, 0x4000F800U, 0x40F80000U, 0x00000000U};
    for (std::uint32_t x = 0U; x < 4U; ++x) {
        GsClutEntry resolved{};
        check(bus.readGsIndexedTexel(
                  tex0, 0x100U, 2U, x, 0U, resolved) &&
                  resolved.rawValue == palette[expectedIndices[x]],
              "EE memory bus resolves a PSMT4 texel through the loaded CLUT");
        std::uint32_t rgba8888 = 0xDEADBEEFU;
        check(bus.readGsIndexedTexelRgba(
                  tex0, 0x100U, 2U, x, 0U, rgba8888) &&
                  rgba8888 == expectedRgba[x],
              "TEXA expands PSMCT16 CLUT entries to RGBA and applies AEM");
    }
}

void testTex0Tex2AndTexclutRegisterIntegration() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    std::array<std::uint16_t, 16U> first{};
    std::array<std::uint16_t, 16U> second{};
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        first[index] = static_cast<std::uint16_t>(0xA100U + index);
        second[index] = static_cast<std::uint16_t>(0xB200U + index);
    }

    uploadPaletteRow(bus, 0x20U, first);
    uploadPaletteRow(bus, 0x21U, second);

    std::uint16_t uploadedFirst = 0U;
    std::uint16_t uploadedLast = 0U;
    check(bus.readGsLocalMemoryPsmct16(
              0x20U, 1U, 16U, 7U, uploadedFirst) &&
              uploadedFirst == first[0],
          "GIF transfer puts the first palette entry at the expected VRAM address");
    check(bus.readGsLocalMemoryPsmct16(
              0x20U, 1U, 31U, 7U, uploadedLast) &&
              uploadedLast == first[15],
          "GIF transfer puts the last palette entry at the expected VRAM address");

    check(bus.write64(0xB20001C0U, makeTexclut(1U, 1U, 7U)).succeeded(),
          "write TEXCLUT before TEX0 selects a CSM2 source row");
    const std::uint64_t tex0 = makeTex0(
        hardware_data::gs::kPsmt4, 0x20U,
        hardware_data::gs::kClutPsmct16, 1U, 0U, 1U);
    check(bus.write64(0xB2000060U, tex0).succeeded(),
          "TEX0_1 triggers the CSM2 PSMT4 palette load");

    GsClutEntry entry{};
    check(bus.readGsClutEntry(0U, entry) &&
              entry.rawValue == first[0] &&
              bus.readGsClutEntry(15U, entry) &&
              entry.rawValue == first[15],
          "TEX0_1 populates the sixteen CSM2 palette entries");

    const std::uint64_t tex2 = makeTex0(
        hardware_data::gs::kPsmt4, 0x21U,
        hardware_data::gs::kClutPsmct16, 1U, 0U, 1U);
    check(bus.write64(0xB2000160U, tex2).succeeded(),
          "TEX2_1 merges CLUT state and triggers the palette reload");
    check(bus.readGsClutEntry(0U, entry) &&
              entry.rawValue == second[0] &&
              bus.readGsClutEntry(15U, entry) &&
              entry.rawValue == second[15],
          "TEX2_1 reloads the palette from its updated CBP");
    check(!bus.readGsClutEntry(16U, entry),
          "CSM2 PSMT4 load touches exactly sixteen palette entries");
}
} // namespace

int main() {
    testCsm1Psmct16And16sUseTheirHalfwordPermutationTables();
    testCsm1Psmct32And24UseTheirWordPermutationTables();
    testPsmt8Csm2Reads256Psmct16Entries();
    testPsmt8Csm2CsaUsesExtendedTemporaryClutAndResolvesIndices();
    testPsmt4Csm2HonorsCsaAndResolvesNibbleIndices();
    testCsm2SupportsPsmct32AndPsmct24Palettes();
    testGsLocalToLocalCopiesPsmct32Rectangle();
    testGsLocalToLocalReverseXPreservesOverlappingCopy();
    testGsLocalToLocalReverseYPreservesOverlappingCopy();
    testGsLocalToHostStreamsPsmct32AndHonorsBusDirection();
    testGsLocalToHostPsmct24CarriesPixelAcrossQwordBoundary();
    testDirectEeHwregWritesFeedPsmct16sTransfer();
    testGifAdHwregStreamsPsmct16sIntoSwizzledLocalMemory();
    testGifImageUploadsPsmct16sThroughItsSwizzledAddressPath();
    testPsmt8hAndPsmt4hExtractIndicesFromPsmct32HighLanes();
    testPsmct16sSwizzleAndCsm2PaletteLookup();
    testTexaExpandsCpsm16AndCpsm24AndPreservesCpsm32();
    testGifImageWritesPsmt8hAndPsmt4HighLanesWithoutClobbering();
    testCldReloadAndBasePointerCacheRules();
    testUnsupportedCsm2InputsFailWithoutCacheMutation();
    testEeMemoryBusResolvesIndexedTexelsFromTheLoadedClut();
    testTex0Tex2AndTexclutRegisterIntegration();
    if (failures != 0) {
        std::cerr << failures << " GS CLUT tests failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 GS CLUT tests passed.\n";
    return 0;
}
