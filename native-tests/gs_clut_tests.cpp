#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"
#include "droidsx2/core/ps2/gs_clut.hpp"
#include "droidsx2/core/ps2/hardware_data.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {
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
    return (static_cast<std::uint64_t>(texturePsm) << 20U) |
           (static_cast<std::uint64_t>(cbp) << 37U) |
           (static_cast<std::uint64_t>(cpsm) << 51U) |
           (static_cast<std::uint64_t>(csm) << 55U) |
           (static_cast<std::uint64_t>(csa) << 56U) |
           (static_cast<std::uint64_t>(cld) << 61U);
}

void testPsmt8Csm2ReadsTheFullHorizontalRow() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory memory;
    constexpr std::uint32_t cbp = 0x21U;
    constexpr std::uint32_t cbw = 5U;
    constexpr std::uint32_t x0 = 16U;
    constexpr std::uint32_t y = 5U;
    for (std::uint32_t i = 0U; i < 256U; ++i) {
        check(memory.writePsmct32Pixel(
                  cbp, cbw, x0 + i, y, 0xA5000000U | i),
              "seed a PSMT8 CSM2 source row in PSMCT32");
    }

    GsClut clut;
    const std::uint64_t texclut =
        cbw | (1ULL << 6U) | (static_cast<std::uint64_t>(y) << 12U);
    check(clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, cbp,
                       hardware_data::gs::kClutPsmct32, 1U, 0U, 1U),
              texclut),
          "PSMT8 CSM2 loads 256 entries from the TEXCLUT row");
    GsClutEntry first{};
    GsClutEntry last{};
    check(clut.readEntry(0U, first) && first.rawValue == 0xA5000000U &&
              first.colorStorageMode == hardware_data::gs::kClutPsmct32,
          "the first PSMT8 entry preserves its raw 32-bit value and CPSM");
    check(clut.readEntry(255U, last) && last.rawValue == 0xA50000FFU,
          "the 256th PSMT8 entry is read from the end of the horizontal row");
    check(!clut.readEntry(256U, last) && clut.lastLoadedEntryCount() == 256U,
          "a PSMT8 load marks exactly 256 entries valid");
}

void testPsmt4Csm2UsesCsaAndKeepsOtherBanks() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory memory;
    constexpr std::uint32_t cbp0 = 0x32U;
    constexpr std::uint32_t cbp1 = 0x33U;
    constexpr std::uint32_t x0 = 32U;
    constexpr std::uint32_t y = 9U;
    for (std::uint32_t i = 0U; i < 16U; ++i) {
        check(memory.writePsmct16Pixel(
                  cbp0, 1U, x0 + i, y,
                  static_cast<std::uint16_t>(0x8000U + i * 0x0311U)),
              "seed the first PSMT4 PSMCT16 row");
        check(memory.writePsmct16Pixel(
                  cbp1, 1U, x0 + i, y,
                  static_cast<std::uint16_t>(0x1234U + i * 0x0101U)),
              "seed a second PSMT4 PSMCT16 row");
    }
    const std::uint64_t texclut =
        1ULL | (2ULL << 6U) | (static_cast<std::uint64_t>(y) << 12U);
    GsClut clut;
    check(clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt4, cbp0,
                       hardware_data::gs::kClutPsmct16, 1U, 31U, 1U),
              texclut),
          "PSMT4 CSM2 loads sixteen PSMCT16 entries into CSA bank 31");
    GsClutEntry first{};
    GsClutEntry last{};
    check(clut.readEntry(496U, first) && first.rawValue == 0x8000U &&
              first.colorStorageMode == hardware_data::gs::kClutPsmct16,
          "CSA 31 begins at entry 496 and retains raw 16-bit values");
    check(clut.readEntry(511U, last) &&
              last.rawValue == 0x8000U + 15U * 0x0311U,
          "CSA 31 fills entry 511 without wrapping");

    check(clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt4, cbp1,
                       hardware_data::gs::kClutPsmct16, 1U, 0U, 1U),
              texclut),
          "a second PSMT4 load fills CSA bank zero");
    check(clut.readEntry(0U, first) && first.rawValue == 0x1234U &&
              clut.readEntry(511U, last) &&
              last.rawValue == 0x8000U + 15U * 0x0311U,
          "loading one PSMT4 bank preserves the unrelated CSA bank");
}

void testCsm2Psmct24EntriesRemainRaw24BitValues() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory memory;
    constexpr std::uint32_t cbp = 0x28U;
    constexpr std::uint32_t cbw = 4U;
    constexpr std::uint32_t y = 2U;
    for (std::uint32_t index = 0U; index < 256U; ++index) {
        check(memory.writePsmct24Pixel(
                  cbp, cbw, index, y, 0xAB000000U | (0x001234U + index)),
              "seed PSMCT24 palette row data");
    }

    GsClut clut;
    const std::uint64_t texclut =
        cbw | (static_cast<std::uint64_t>(y) << 12U);
    check(clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, cbp,
                       hardware_data::gs::kClutPsmct24, 1U, 0U, 1U),
              texclut),
          "CSM2 accepts PSMCT24 as a palette storage format");
    GsClutEntry entry{};
    check(clut.readEntry(0U, entry) && entry.rawValue == 0x001234U &&
              entry.colorStorageMode == hardware_data::gs::kClutPsmct24,
          "PSMCT24 CLUT entries preserve their raw 24-bit payload");
}

void testCldReloadAndBasePointerCacheRules() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory memory;
    constexpr std::uint32_t cbw = 4U;
    const auto seed = [&memory, cbw](std::uint32_t cbp, std::uint32_t prefix) {
        for (std::uint32_t i = 0U; i < 256U; ++i) {
            check(memory.writePsmct32Pixel(cbp, cbw, i, 0U, prefix | i),
                  "seed one palette row for CLD cache testing");
        }
    };
    seed(0x40U, 0xA0000000U);
    seed(0x41U, 0xB0000000U);
    seed(0x42U, 0xC0000000U);
    seed(0x43U, 0xD0000000U);
    GsClut clut;
    GsClutEntry entry{};
    const auto tex0 = [](std::uint32_t cbp, std::uint32_t cld) {
        return makeTex0(hardware_data::gs::kPsmt8, cbp,
                        hardware_data::gs::kClutPsmct32, 1U, 0U, cld);
    };

    check(clut.loadCsm2(memory, tex0(0x40U, 2U), cbw) &&
              clut.cachedBasePointer0() == 0x40U && clut.loadCount() == 1U,
          "CLD 2 always reloads and records CBP0");
    check(clut.readEntry(0U, entry) && entry.rawValue == 0xA0000000U,
          "CLD 2 populates the CLUT from its selected source");
    check(memory.writePsmct32Pixel(0x40U, cbw, 0U, 0U, 0xEEEE0000U),
          "change data at an already cached CBP0 address");
    check(!clut.loadCsm2(memory, tex0(0x40U, 4U), cbw) &&
              clut.loadCount() == 1U && clut.readEntry(0U, entry) &&
              entry.rawValue == 0xA0000000U,
          "CLD 4 skips loading when CBP equals CBP0");
    check(clut.loadCsm2(memory, tex0(0x41U, 4U), cbw) &&
              clut.cachedBasePointer0() == 0x41U &&
              clut.readEntry(0U, entry) && entry.rawValue == 0xB0000000U,
          "CLD 4 reloads and updates CBP0 when CBP changes");
    check(clut.loadCsm2(memory, tex0(0x42U, 3U), cbw) &&
              clut.cachedBasePointer1() == 0x42U,
          "CLD 3 reloads and updates the independent CBP1 cache");
    check(memory.writePsmct32Pixel(0x42U, cbw, 0U, 0U, 0xEEEE0001U),
          "change data at the cached CBP1 address");
    check(!clut.loadCsm2(memory, tex0(0x42U, 5U), cbw) &&
              clut.readEntry(0U, entry) && entry.rawValue == 0xC0000000U,
          "CLD 5 skips loading when CBP equals CBP1");
    check(clut.loadCsm2(memory, tex0(0x43U, 5U), cbw) &&
              clut.cachedBasePointer1() == 0x43U &&
              clut.readEntry(0U, entry) && entry.rawValue == 0xD0000000U,
          "CLD 5 reloads and updates CBP1 when CBP changes");
    check(memory.writePsmct32Pixel(0x43U, cbw, 0U, 0U, 0xDDDD0002U) &&
              clut.loadCsm2(memory, tex0(0x43U, 1U), cbw) &&
              clut.loadCount() == 5U && clut.readEntry(0U, entry) &&
              entry.rawValue == 0xDDDD0002U,
          "CLD 1 reloads even when the palette base is unchanged");
    const std::uint64_t count = clut.loadCount();
    check(!clut.loadCsm2(memory, tex0(0x43U, 0U), cbw) &&
              !clut.loadCsm2(memory, tex0(0x43U, 6U), cbw) &&
              !clut.loadCsm2(memory, tex0(0x43U, 7U), cbw) &&
              clut.loadCount() == count,
          "CLD 0, 6 and 7 do not reload the palette");
}

void testUnsupportedClutInputsFailWithoutChangingCaches() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory memory;
    GsClut clut;
    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmct32, 0x55U,
                       hardware_data::gs::kClutPsmct32, 1U, 0U, 2U),
              1U) &&
              clut.cachedBasePointer0() == 0U,
          "non-indexed textures do not trigger CLUT loads or CBP updates");
    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       hardware_data::gs::kClutPsmct32, 0U, 0U, 2U),
              1U) &&
              clut.cachedBasePointer0() == 0U,
          "CSM1 is not mistaken for a supported CSM2 load");
    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       hardware_data::gs::kClutPsmct16s, 1U, 0U, 2U),
              1U) &&
              clut.cachedBasePointer0() == 0U,
          "PSMCT16S is rejected until its distinct swizzle is implemented");
    check(!clut.loadCsm2(
              memory,
              makeTex0(hardware_data::gs::kPsmt8, 0x55U,
                       hardware_data::gs::kClutPsmct32, 1U, 0U, 2U),
              0U) &&
              clut.cachedBasePointer0() == 0U && clut.loadCount() == 0U,
          "zero-width TEXCLUT input fails atomically without cache mutation");
}

void configureHostToLocal32(
    droidsx2::core::ps2::EeMemoryBus& bus,
    std::uint32_t basePointer,
    std::uint32_t x,
    std::uint32_t y) {
    using namespace droidsx2::core::ps2;
    const std::uint64_t bitbltbuf =
        (static_cast<std::uint64_t>(basePointer) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    const std::uint64_t trxpos =
        (static_cast<std::uint64_t>(x) << 32U) |
        (static_cast<std::uint64_t>(y) << 48U);
    const std::uint64_t trxreg = 16ULL | (1ULL << 32U);
    check(bus.write64(0xB2000500U, bitbltbuf).succeeded(),
          "configure the source palette upload's BITBLTBUF");
    check(bus.write64(0xB2000510U, trxpos).succeeded(),
          "configure the source palette upload's TRXPOS");
    check(bus.write64(0xB2000520U, trxreg).succeeded(),
          "configure the source palette upload's TRXREG");
    check(bus.write64(0xB2000530U, 0U).succeeded(),
          "start the source palette upload in host-to-local direction");
}

void uploadPaletteRow(
    droidsx2::core::ps2::EeMemoryBus& bus,
    std::uint32_t basePointer,
    const std::array<std::uint32_t, 16U>& values) {
    configureHostToLocal32(bus, basePointer, 16U, 7U);
    constexpr std::uint64_t imageTag =
        4ULL | (1ULL << 15U) | (2ULL << 58U);
    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "begin four-QW GIF IMAGE for a CLUT source row");
    for (std::uint32_t qword = 0U; qword < 4U; ++qword) {
        const std::uint32_t offset = qword * 4U;
        const std::uint64_t low =
            values[offset] |
            (static_cast<std::uint64_t>(values[offset + 1U]) << 32U);
        const std::uint64_t high =
            values[offset + 2U] |
            (static_cast<std::uint64_t>(values[offset + 3U]) << 32U);
        check(bus.write128(0xB0006000U, low, high).succeeded(),
              "upload one GIF IMAGE quadword of CLUT source data");
    }
}

void testTex0AndTex2RegisterIntegration() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    std::array<std::uint32_t, 16U> first{};
    std::array<std::uint32_t, 16U> second{};
    for (std::uint32_t i = 0U; i < 16U; ++i) {
        first[i] = 0xA1000000U | i;
        second[i] = 0xB2000000U | i;
    }
    uploadPaletteRow(bus, 0x20U, first);
    uploadPaletteRow(bus, 0x21U, second);

    std::uint32_t uploadedFirst = 0U;
    std::uint32_t uploadedLast = 0U;
    check(bus.readGsLocalMemoryPsmct32(
              0x20U, 1U, 16U, 7U, uploadedFirst) &&
              uploadedFirst == first[0],
          "GIF upload places the first source color at BP 0x20");
    check(bus.readGsLocalMemoryPsmct32(
              0x20U, 1U, 31U, 7U, uploadedLast) &&
              uploadedLast == first[15],
          "GIF upload places the last source color at BP 0x20");

    const std::uint64_t texclut =
        1ULL | (1ULL << 6U) | (7ULL << 12U);
    check(bus.write64(0xB20001C0U, texclut).succeeded(),
          "write TEXCLUT before selecting the indexed texture");
    const std::uint64_t tex0 =
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmt4) << 20U) |
        (0x20ULL << 37U) | (1ULL << 55U) |
        (2ULL << 56U) | (1ULL << 61U);
    check(bus.write64(0xB2000060U, tex0).succeeded(),
          "TEX0_1 write triggers a CSM2 PSMT4 palette load");

    GsClutEntry entry32{};
    GsClutEntry entry47{};
    const bool bank32Valid = bus.readGsClutEntry(32U, entry32);
    const bool bank47Valid = bus.readGsClutEntry(47U, entry47);
    if (!bank32Valid || !bank47Valid ||
        entry32.rawValue != first[0] || entry47.rawValue != first[15]) {
        std::cerr << "CLUT integration debug: valid32=" << bank32Valid
                  << " value32=0x" << std::hex << entry32.rawValue
                  << " expected32=0x" << first[0]
                  << " valid47=" << bank47Valid
                  << " value47=0x" << entry47.rawValue
                  << " expected47=0x" << first[15] << std::dec << '\\n';
    }
    check(bank32Valid && entry32.rawValue == first[0] &&
              bank47Valid && entry47.rawValue == first[15],
          "TEX0_1 fills only the selected CSA bank");
    const std::uint64_t tex2 =
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmt4) << 20U) |
        (0x21ULL << 37U) | (1ULL << 55U) |
        (2ULL << 56U) | (1ULL << 61U);
    check(bus.write64(0xB2000160U, tex2).succeeded(),
          "TEX2_1 merges its subset into TEX0_1 and requests a reload");
    check(bus.readGsClutEntry(32U, entry) &&
              entry.rawValue == second[0] &&
              bus.readGsClutEntry(47U, entry) &&
              entry.rawValue == second[15],
          "TEX2_1 reloads the palette from its updated CBP");
    check(!bus.readGsClutEntry(31U, entry) &&
              !bus.readGsClutEntry(48U, entry),
          "register-driven PSMT4 loading preserves the adjacent CSA banks");
}
} // namespace

int main() {
    testPsmt8Csm2ReadsTheFullHorizontalRow();
    testPsmt4Csm2UsesCsaAndKeepsOtherBanks();
    testCsm2Psmct24EntriesRemainRaw24BitValues();
    testCldReloadAndBasePointerCacheRules();
    testUnsupportedClutInputsFailWithoutChangingCaches();
    testTex0AndTex2RegisterIntegration();
    if (failures != 0) {
        std::cerr << failures << " GS CLUT test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 GS CLUT tests passed.\n";
    return 0;
}
