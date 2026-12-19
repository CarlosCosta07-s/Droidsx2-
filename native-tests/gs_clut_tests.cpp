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

void testPsmt4Csm2RequiresZeroCsa() {
    GsLocalMemory memory;
    constexpr std::uint32_t cbp0 = 0x32U;
    constexpr std::uint32_t cbp1 = 0x33U;
    constexpr std::uint32_t x0 = 32U;
    constexpr std::uint32_t y = 9U;
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        check(memory.writePsmct16Pixel(
                  cbp0, 1U, x0 + index, y,
                  static_cast<std::uint16_t>(0x8000U + index * 0x0311U)),
              "seed a PSMT4 PSMCT16 CSM2 row");
        check(memory.writePsmct16Pixel(
                  cbp1, 1U, x0 + index, y,
                  static_cast<std::uint16_t>(0x1234U + index * 0x0101U)),
              "seed a second PSMT4 PSMCT16 CSM2 row");
    }

    const std::uint64_t texclut = makeTexclut(1U, 2U, y);
    GsClut clut;
    check(clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt4, cbp0,
                       hardware_data::gs::kClutPsmct16, 1U, 0U, 2U),
              texclut),
          "PSMT4 CSM2 loads sixteen PSMCT16 entries with CSA=0");
    GsClutEntry first{};
    GsClutEntry last{};
    check(clut.readEntry(0U, first) && first.rawValue == 0x8000U &&
              first.colorStorageMode == hardware_data::gs::kClutPsmct16,
          "PSMT4 CSM2 stores its first color at entry zero");
    check(clut.readEntry(15U, last) &&
              last.rawValue == 0x8000U + 15U * 0x0311U &&
              !clut.readEntry(16U, last),
          "PSMT4 CSM2 fills exactly sixteen entries");

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt4, cbp1,
                       hardware_data::gs::kClutPsmct16, 1U, 1U, 2U),
              texclut),
          "CSM2 rejects nonzero CSA rather than selecting a CSM1 bank");
    check(clut.readEntry(0U, first) && first.rawValue == 0x8000U &&
              clut.cachedBasePointer0() == cbp0 && clut.loadCount() == 1U,
          "invalid CSM2 CSA leaves the palette and CLD cache unchanged");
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
                       hardware_data::gs::kClutPsmct32, 1U, 0U, 2U),
              texclut) &&
              clut.cachedBasePointer0() == 0U,
          "CSM2 rejects PSMCT32 palette entries");

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       hardware_data::gs::kClutPsmct24, 1U, 0U, 2U),
              texclut) &&
              clut.cachedBasePointer0() == 0U,
          "CSM2 rejects PSMCT24 palette entries");

    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       hardware_data::gs::kClutPsmct16s, 1U, 0U, 2U),
              texclut) &&
              clut.cachedBasePointer0() == 0U,
          "CSM2 rejects PSMCT16S palette entries");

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
                       hardware_data::gs::kClutPsmct16, 1U, 1U, 2U),
              texclut) &&
              clut.cachedBasePointer0() == 0U,
          "nonzero CSA is rejected in CSM2");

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
    testPsmt8Csm2Reads256Psmct16Entries();
    testPsmt4Csm2RequiresZeroCsa();
    testCldReloadAndBasePointerCacheRules();
    testUnsupportedCsm2InputsFailWithoutCacheMutation();
    testTex0Tex2AndTexclutRegisterIntegration();
    if (failures != 0) {
        std::cerr << failures << " GS CLUT tests failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 GS CLUT tests passed.\n";
    return 0;
}
