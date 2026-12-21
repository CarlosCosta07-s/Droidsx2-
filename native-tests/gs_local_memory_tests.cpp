#include "droidsx2/core/ps2/gs_local_memory.hpp"

#include <cstdint>
#include <iostream>

namespace {
using droidsx2::core::ps2::GsLocalMemory;

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void testPsmz32UsesDepthBlockSwizzle() {
    GsLocalMemory memory;
    constexpr std::uint32_t depth = 0x12345678U;
    std::uint32_t colorAlias = 0U;
    std::uint32_t depthReadback = 0U;

    check(memory.writePsmz32Pixel(0U, 1U, 0U, 0U, depth),
          "PSMZ32 accepts the origin of a valid surface");
    check(memory.readPsmct32Pixel(0U, 1U, 32U, 16U, colorAlias) &&
              colorAlias == depth,
          "PSMZ32 applies the GS Z-block permutation shared with PSMCT32");
    check(memory.readPsmz32Pixel(0U, 1U, 0U, 0U, depthReadback) &&
              depthReadback == depth,
          "PSMZ32 reads back its stored 32-bit depth value");
}

void testPsmz24PreservesTheUnusedByte() {
    GsLocalMemory memory;
    constexpr std::uint32_t initial = 0xAABBCCDDU;
    constexpr std::uint32_t depth = 0x00123456U;
    std::uint32_t colorAlias = 0U;
    std::uint32_t depthReadback = 0U;

    check(memory.writePsmct32Pixel(0U, 1U, 32U, 16U, initial),
          "seed the color/depth shared word");
    check(memory.writePsmz24Pixel(0U, 1U, 0U, 0U, depth),
          "PSMZ24 writes a valid 24-bit depth value");
    check(memory.readPsmct32Pixel(0U, 1U, 32U, 16U, colorAlias) &&
              colorAlias == 0xAA123456U,
          "PSMZ24 preserves the shared word's upper byte");
    check(memory.readPsmz24Pixel(0U, 1U, 0U, 0U, depthReadback) &&
              depthReadback == depth,
          "PSMZ24 reads back only its low 24 depth bits");
}

void testPsmz16UsesStandardSixteenBitDepthSwizzle() {
    GsLocalMemory memory;
    constexpr std::uint16_t depth = 0xBEEFU;
    std::uint16_t colorAlias = 0U;
    std::uint16_t depthReadback = 0U;

    check(memory.writePsmz16Pixel(0U, 1U, 0U, 0U, depth),
          "PSMZ16 accepts a valid depth coordinate");
    check(memory.readPsmct16Pixel(0U, 1U, 32U, 32U, colorAlias) &&
              colorAlias == depth,
          "PSMZ16 uses the Z permutation with the standard 16-bit block table");
    check(memory.readPsmz16Pixel(0U, 1U, 0U, 0U, depthReadback) &&
              depthReadback == depth,
          "PSMZ16 reads back its own depth value");
}

void testPsmz16sUsesSignedSixteenBitDepthSwizzle() {
    GsLocalMemory memory;
    constexpr std::uint16_t depth = 0x8A5CU;
    std::uint16_t colorAlias = 0U;
    std::uint16_t depthReadback = 0U;

    check(memory.writePsmz16sPixel(0U, 1U, 0U, 0U, depth),
          "PSMZ16S accepts a valid depth coordinate");
    check(memory.readPsmct16sPixel(0U, 1U, 32U, 16U, colorAlias) &&
              colorAlias == depth,
          "PSMZ16S uses the Z permutation with the signed 16-bit block table");
    check(memory.readPsmz16sPixel(0U, 1U, 0U, 0U, depthReadback) &&
              depthReadback == depth,
          "PSMZ16S reads back its own depth value");
}

void testDepthSurfacesRejectInvalidCoordinates() {
    GsLocalMemory memory;
    std::uint32_t word = 0U;
    std::uint16_t half = 0U;

    check(!memory.writePsmz32Pixel(0U, 0U, 0U, 0U, 1U),
          "PSMZ32 rejects a zero-width surface");
    check(!memory.readPsmz24Pixel(0U, 1U, 2048U, 0U, word),
          "PSMZ24 rejects an out-of-range x coordinate");
    check(!memory.writePsmz16Pixel(0U, 1U, 0U, 2048U, 1U),
          "PSMZ16 rejects an out-of-range y coordinate");
    check(!memory.readPsmz16sPixel(0x4000U, 1U, 0U, 0U, half),
          "PSMZ16S rejects an out-of-range base pointer");
    check(!memory.writePsmz24Pixel(0U, 64U, 0U, 0U, 1U),
          "PSMZ24 rejects a buffer width beyond the GS field");
}

} // namespace

int main() {
    testPsmz32UsesDepthBlockSwizzle();
    testPsmz24PreservesTheUnusedByte();
    testPsmz16UsesStandardSixteenBitDepthSwizzle();
    testPsmz16sUsesSignedSixteenBitDepthSwizzle();
    testDepthSurfacesRejectInvalidCoordinates();

    if (failures != 0) {
        std::cerr << failures << " GS local-memory test(s) failed.\n";
        return 1;
    }

    std::cout << "All GS local-memory depth-swizzle tests passed.\n";
    return 0;
}
