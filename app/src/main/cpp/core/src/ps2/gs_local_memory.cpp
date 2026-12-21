#include "droidsx2/core/ps2/gs_local_memory.hpp"

#include <algorithm>
#include <array>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::size_t kDepthBufferWordAddressXor = 0x600U;

constexpr std::array<std::uint8_t, 32> kPsmct32BlockLayout{{
    0U, 1U, 4U, 5U, 16U, 17U, 20U, 21U,
    2U, 3U, 6U, 7U, 18U, 19U, 22U, 23U,
    8U, 9U, 12U, 13U, 24U, 25U, 28U, 29U,
    10U, 11U, 14U, 15U, 26U, 27U, 30U, 31U
}};

constexpr std::array<std::uint8_t, 16> kPsmct32ColumnWord{{
    0U, 1U, 4U, 5U, 8U, 9U, 12U, 13U,
    2U, 3U, 6U, 7U, 10U, 11U, 14U, 15U
}};

constexpr std::array<std::uint8_t, 32> kPsmct16sBlockLayout{{
    0U, 2U, 16U, 18U,
    1U, 3U, 17U, 19U,
    8U, 10U, 24U, 26U,
    9U, 11U, 25U, 27U,
    4U, 6U, 20U, 22U,
    5U, 7U, 21U, 23U,
    12U, 14U, 28U, 30U,
    13U, 15U, 29U, 31U
}};

constexpr std::array<std::uint8_t, 32> kPsmct16BlockLayout{{

    0U, 2U, 8U, 10U,
    1U, 3U, 9U, 11U,
    4U, 6U, 12U, 14U,
    5U, 7U, 13U, 15U,
    16U, 18U, 24U, 26U,
    17U, 19U, 25U, 27U,
    20U, 22U, 28U, 30U,
    21U, 23U, 29U, 31U
}};

constexpr std::array<std::uint8_t, 32> kPsmct16ColumnWord{{
    0U, 1U, 4U, 5U, 8U, 9U, 12U, 13U,
    0U, 1U, 4U, 5U, 8U, 9U, 12U, 13U,
    2U, 3U, 6U, 7U, 10U, 11U, 14U, 15U,
    2U, 3U, 6U, 7U, 10U, 11U, 14U, 15U
}};

constexpr std::array<std::uint8_t, 32> kPsmct16ColumnHalf{{
    0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
    1U, 1U, 1U, 1U, 1U, 1U, 1U, 1U,
    0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
    1U, 1U, 1U, 1U, 1U, 1U, 1U, 1U
}};

constexpr std::array<std::uint8_t, 32> kPsmt8BlockLayout{{
    0U, 1U, 4U, 5U, 16U, 17U, 20U, 21U,
    2U, 3U, 6U, 7U, 18U, 19U, 22U, 23U,
    8U, 9U, 12U, 13U, 24U, 25U, 28U, 29U,
    10U, 11U, 14U, 15U, 26U, 27U, 30U, 31U
}};

constexpr std::uint8_t psmt8ByteOffset(
    std::uint32_t x, std::uint32_t y) noexcept {
    // The eight coordinate bits are permuted/XORed into the byte lane used
    // by the GS's 16x16 PSMT8 block layout.
    return static_cast<std::uint8_t>(
        ((x & 0x01U) != 0U ? 0x04U : 0U) ^
        ((x & 0x02U) != 0U ? 0x10U : 0U) ^
        ((x & 0x04U) != 0U ? 0x20U : 0U) ^
        ((x & 0x08U) != 0U ? 0x02U : 0U) ^
        ((y & 0x01U) != 0U ? 0x08U : 0U) ^
        ((y & 0x02U) != 0U ? 0x21U : 0U) ^
        ((y & 0x04U) != 0U ? 0x60U : 0U) ^
        ((y & 0x08U) != 0U ? 0x80U : 0U));
}

constexpr std::array<std::uint8_t, 32> kPsmt4BlockLayout{{
    0U, 2U, 8U, 10U,
    1U, 3U, 9U, 11U,
    4U, 6U, 12U, 14U,
    5U, 7U, 13U, 15U,
    16U, 18U, 24U, 26U,
    17U, 19U, 25U, 27U,
    20U, 22U, 28U, 30U,
    21U, 23U, 29U, 31U
}};

constexpr std::uint16_t psmt4NibbleOffset(
    std::uint32_t x, std::uint32_t y) noexcept {
    // This is the GS 32x16 PSMT4 block permutation in nibble units.
    // The bit contributions were checked against every entry of the
    // 16x32 column table, including its alternating row-table pattern.
    return static_cast<std::uint16_t>(
        ((x & 0x01U) != 0U ? 0x008U : 0U) ^
        ((x & 0x02U) != 0U ? 0x020U : 0U) ^
        ((x & 0x04U) != 0U ? 0x040U : 0U) ^
        ((x & 0x08U) != 0U ? 0x002U : 0U) ^
        ((x & 0x10U) != 0U ? 0x004U : 0U) ^
        ((y & 0x01U) != 0U ? 0x010U : 0U) ^
        ((y & 0x02U) != 0U ? 0x041U : 0U) ^
        ((y & 0x04U) != 0U ? 0x0C0U : 0U) ^
        ((y & 0x08U) != 0U ? 0x100U : 0U));
}
} // namespace

GsLocalMemory::GsLocalMemory()
    : words_(kWordCount, 0U) {}

void GsLocalMemory::reset() noexcept {
    std::fill(words_.begin(), words_.end(), 0U);
}

bool GsLocalMemory::writeBlockWord(
    std::uint32_t baseBlock,
    std::uint32_t wordOffset,
    std::uint32_t value) noexcept {
    if (baseBlock > 0x3FFFU || wordOffset >= kWordCount) {
        return false;
    }
    const std::uint64_t address =
        static_cast<std::uint64_t>(baseBlock) * 64U + wordOffset;
    words_[static_cast<std::size_t>(address & (kWordCount - 1U))] = value;
    return true;
}

bool GsLocalMemory::readBlockWord(
    std::uint32_t baseBlock,
    std::uint32_t wordOffset,
    std::uint32_t& value) const noexcept {
    if (baseBlock > 0x3FFFU || wordOffset >= kWordCount) {
        return false;
    }
    const std::uint64_t address =
        static_cast<std::uint64_t>(baseBlock) * 64U + wordOffset;
    value = words_[static_cast<std::size_t>(address & (kWordCount - 1U))];
    return true;
}

bool GsLocalMemory::writeBlockHalfword(
    std::uint32_t baseBlock,
    std::uint32_t halfwordOffset,
    std::uint16_t value) noexcept {
    if (baseBlock > 0x3FFFU || halfwordOffset >= kWordCount * 2U) {
        return false;
    }
    const std::uint64_t address =
        static_cast<std::uint64_t>(baseBlock) * 64U + halfwordOffset / 2U;
    const std::size_t wordAddress =
        static_cast<std::size_t>(address & (kWordCount - 1U));
    const std::uint32_t shift = (halfwordOffset & 1U) * 16U;
    const std::uint32_t mask = 0xFFFFU << shift;
    words_[wordAddress] = (words_[wordAddress] & ~mask) |
                          (static_cast<std::uint32_t>(value) << shift);
    return true;
}

bool GsLocalMemory::readBlockHalfword(
    std::uint32_t baseBlock,
    std::uint32_t halfwordOffset,
    std::uint16_t& value) const noexcept {
    if (baseBlock > 0x3FFFU || halfwordOffset >= kWordCount * 2U) {
        return false;
    }
    const std::uint64_t address =
        static_cast<std::uint64_t>(baseBlock) * 64U + halfwordOffset / 2U;
    const std::uint32_t word =
        words_[static_cast<std::size_t>(address & (kWordCount - 1U))];
    const std::uint32_t shift = (halfwordOffset & 1U) * 16U;
    value = static_cast<std::uint16_t>((word >> shift) & 0xFFFFU);
    return true;
}

bool GsLocalMemory::pixelWordAddress(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::size_t& wordAddress) noexcept {
    if (basePointer > 0x3FFFU || bufferWidthPages == 0U ||
        bufferWidthPages > 0x3FU || x > 0x7FFU || y > 0x7FFU) {
        return false;
    }

    const std::uint32_t pageX = x / 64U;
    const std::uint32_t pageY = y / 32U;
    const std::uint32_t page = pageX + pageY * bufferWidthPages;
    const std::uint32_t pageXPixel = x - pageX * 64U;
    const std::uint32_t pageYPixel = y - pageY * 32U;

    const std::uint32_t blockX = pageXPixel / 8U;
    const std::uint32_t blockY = pageYPixel / 8U;
    const std::uint32_t block = kPsmct32BlockLayout[blockX + blockY * 8U];
    const std::uint32_t blockXPixel = pageXPixel - blockX * 8U;
    const std::uint32_t blockYPixel = pageYPixel - blockY * 8U;

    const std::uint32_t column = blockYPixel / 2U;
    const std::uint32_t columnY = blockYPixel - column * 2U;
    const std::uint32_t columnWord =
        kPsmct32ColumnWord[blockXPixel + columnY * 8U];

    const std::uint64_t address =
        static_cast<std::uint64_t>(basePointer) * 64U +
        static_cast<std::uint64_t>(page) * 2048U +
        static_cast<std::uint64_t>(block) * 64U +
        static_cast<std::uint64_t>(column) * 16U +
        columnWord;

    wordAddress = static_cast<std::size_t>(address & (kWordCount - 1U));
    return true;
}

bool GsLocalMemory::writePsmct32Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    words_[address] = pixel;
    return true;
}

bool GsLocalMemory::readPsmct32Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    pixel = words_[address];
    return true;
}

bool GsLocalMemory::writePsmt8hPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(
            basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    words_[address] = (words_[address] & 0x00FFFFFFU) |
                      (static_cast<std::uint32_t>(pixel) << 24U);
    return true;
}

bool GsLocalMemory::readPsmt8hPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(
            basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    pixel = static_cast<std::uint8_t>((words_[address] >> 24U) & 0xFFU);
    return true;
}

bool GsLocalMemory::writePsmt4hlPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(
            basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    words_[address] = (words_[address] & 0xF0FFFFFFU) |
                      ((static_cast<std::uint32_t>(pixel) & 0x0FU) << 24U);
    return true;
}

bool GsLocalMemory::readPsmt4hlPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(
            basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    pixel = static_cast<std::uint8_t>((words_[address] >> 24U) & 0x0FU);
    return true;
}

bool GsLocalMemory::writePsmt4hhPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(
            basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    words_[address] = (words_[address] & 0x0FFFFFFFU) |
                      ((static_cast<std::uint32_t>(pixel) & 0x0FU) << 28U);
    return true;
}

bool GsLocalMemory::readPsmt4hhPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(
            basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    pixel = static_cast<std::uint8_t>((words_[address] >> 28U) & 0x0FU);
    return true;
}

bool GsLocalMemory::writePsmct24Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }

    words_[address] = (words_[address] & 0xFF000000U) |
                      (pixel & 0x00FFFFFFU);
    return true;
}

bool GsLocalMemory::readPsmct24Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    pixel = words_[address] & 0x00FFFFFFU;
    return true;
}

bool GsLocalMemory::pixelHalfWordAddress(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::size_t& wordAddress,
    std::uint8_t& halfWord) noexcept {
    if (basePointer > 0x3FFFU || bufferWidthPages == 0U ||
        bufferWidthPages > 0x3FU || x > 0x7FFU || y > 0x7FFU) {
        return false;
    }

    // PSMCT16 uses 64x64-pixel pages, 16x8-pixel blocks and 16x2-pixel
    // columns. Each 32-bit local-memory word contains two adjacent pixels.
    const std::uint32_t pageX = x / 64U;
    const std::uint32_t pageY = y / 64U;
    const std::uint32_t page = pageX + pageY * bufferWidthPages;
    const std::uint32_t pageXPixel = x - pageX * 64U;
    const std::uint32_t pageYPixel = y - pageY * 64U;

    const std::uint32_t blockX = pageXPixel / 16U;
    const std::uint32_t blockY = pageYPixel / 8U;
    const std::uint32_t block = kPsmct16BlockLayout[blockX + blockY * 4U];
    const std::uint32_t blockXPixel = pageXPixel - blockX * 16U;
    const std::uint32_t blockYPixel = pageYPixel - blockY * 8U;

    const std::uint32_t column = blockYPixel / 2U;
    const std::uint32_t columnY = blockYPixel - column * 2U;
    const std::uint32_t pixelIndex = blockXPixel + columnY * 16U;
    const std::uint32_t columnWord = kPsmct16ColumnWord[pixelIndex];

    const std::uint64_t address =
        static_cast<std::uint64_t>(basePointer) * 64U +
        static_cast<std::uint64_t>(page) * 2048U +
        static_cast<std::uint64_t>(block) * 64U +
        static_cast<std::uint64_t>(column) * 16U +
        columnWord;

    wordAddress = static_cast<std::size_t>(address & (kWordCount - 1U));
    halfWord = kPsmct16ColumnHalf[pixelIndex];
    return true;
}

bool GsLocalMemory::pixelHalfWordAddress16s(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::size_t& wordAddress,
    std::uint8_t& halfWord) noexcept {
    if (basePointer > 0x3FFFU || bufferWidthPages == 0U ||
        bufferWidthPages > 0x3FU || x > 0x7FFU || y > 0x7FFU) {
        return false;
    }

    // PSMCT16S keeps 64x64 pages and 16x8 blocks, but uses its own
    // block-number permutation. Pixel-column and halfword lanes match PSMCT16.
    const std::uint32_t pageX = x / 64U;
    const std::uint32_t pageY = y / 64U;
    const std::uint32_t page = pageX + pageY * bufferWidthPages;
    const std::uint32_t pageXPixel = x - pageX * 64U;
    const std::uint32_t pageYPixel = y - pageY * 64U;

    const std::uint32_t blockX = pageXPixel / 16U;
    const std::uint32_t blockY = pageYPixel / 8U;
    const std::uint32_t block = kPsmct16sBlockLayout[blockX + blockY * 4U];
    const std::uint32_t blockXPixel = pageXPixel - blockX * 16U;
    const std::uint32_t blockYPixel = pageYPixel - blockY * 8U;

    const std::uint32_t column = blockYPixel / 2U;
    const std::uint32_t columnY = blockYPixel - column * 2U;
    const std::uint32_t pixelIndex = blockXPixel + columnY * 16U;
    const std::uint32_t columnWord = kPsmct16ColumnWord[pixelIndex];

    const std::uint64_t address =
        static_cast<std::uint64_t>(basePointer) * 64U +
        static_cast<std::uint64_t>(page) * 2048U +
        static_cast<std::uint64_t>(block) * 64U +
        static_cast<std::uint64_t>(column) * 16U +
        columnWord;

    wordAddress = static_cast<std::size_t>(address & (kWordCount - 1U));
    halfWord = kPsmct16ColumnHalf[pixelIndex];
    return true;
}

bool GsLocalMemory::writePsmct16Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t pixel) noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }

    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    const std::uint32_t mask = 0xFFFFU << shift;
    words_[address] = (words_[address] & ~mask) |
                      (static_cast<std::uint32_t>(pixel) << shift);
    return true;
}

bool GsLocalMemory::readPsmct16Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t& pixel) const noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }

    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    pixel = static_cast<std::uint16_t>((words_[address] >> shift) & 0xFFFFU);
    return true;
}

bool GsLocalMemory::writePsmct16sPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t pixel) noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress16s(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }

    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    const std::uint32_t mask = 0xFFFFU << shift;
    words_[address] = (words_[address] & ~mask) |
                      (static_cast<std::uint32_t>(pixel) << shift);
    return true;
}

bool GsLocalMemory::readPsmct16sPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t& pixel) const noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress16s(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }

    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    pixel = static_cast<std::uint16_t>((words_[address] >> shift) & 0xFFFFU);
    return true;
}

bool GsLocalMemory::pixelByteAddress(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::size_t& byteAddress) noexcept {
    // DBW is expressed in 64-pixel units. PSMT8 pages are 128 pixels wide,
    // so a valid row pitch uses an even DBW and contains DBW / 2 pages.
    if (basePointer > 0x3FFFU || bufferWidthUnits64 < 2U ||
        bufferWidthUnits64 > 0x3FU || (bufferWidthUnits64 & 1U) != 0U ||
        x > 0x7FFU || y > 0x7FFU) {
        return false;
    }

    const std::uint32_t pagesPerRow = bufferWidthUnits64 / 2U;
    const std::uint32_t pageX = x / 128U;
    const std::uint32_t pageY = y / 64U;
    const std::uint32_t page = pageX + pageY * pagesPerRow;
    const std::uint32_t pageXPixel = x % 128U;
    const std::uint32_t pageYPixel = y % 64U;

    const std::uint32_t blockX = pageXPixel / 16U;
    const std::uint32_t blockY = pageYPixel / 16U;
    const std::uint32_t block =
        kPsmt8BlockLayout[blockX + blockY * 8U];
    const std::uint32_t blockXPixel = pageXPixel % 16U;
    const std::uint32_t blockYPixel = pageYPixel % 16U;
    const std::uint32_t pixelOffset =
        psmt8ByteOffset(blockXPixel, blockYPixel);

    const std::uint64_t address =
        static_cast<std::uint64_t>(basePointer) * 256U +
        static_cast<std::uint64_t>(page) * 8192U +
        static_cast<std::uint64_t>(block) * 256U +
        pixelOffset;
    byteAddress = static_cast<std::size_t>(
        address & (static_cast<std::uint64_t>(kSizeBytes) - 1U));
    return true;
}

bool GsLocalMemory::pixelNibbleAddress(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::size_t& byteAddress,
    std::uint8_t& nibbleLane) noexcept {
    // PSMT4 pages are 128x128 pixels (8 KiB). DBW remains measured in
    // 64-pixel units, so DBW / 2 is the number of pages per row.
    if (basePointer > 0x3FFFU || bufferWidthUnits64 < 2U ||
        bufferWidthUnits64 > 0x3FU || (bufferWidthUnits64 & 1U) != 0U ||
        x > 0x7FFU || y > 0x7FFU) {
        return false;
    }

    const std::uint32_t pagesPerRow = bufferWidthUnits64 / 2U;
    const std::uint32_t pageX = x / 128U;
    const std::uint32_t pageY = y / 128U;
    const std::uint32_t page = pageX + pageY * pagesPerRow;
    const std::uint32_t pageXPixel = x % 128U;
    const std::uint32_t pageYPixel = y % 128U;

    const std::uint32_t blockX = pageXPixel / 32U;
    const std::uint32_t blockY = pageYPixel / 16U;
    const std::uint32_t block =
        kPsmt4BlockLayout[blockX + blockY * 4U];
    const std::uint32_t blockXPixel = pageXPixel % 32U;
    const std::uint32_t blockYPixel = pageYPixel % 16U;
    const std::uint32_t pixelNibbleOffset =
        psmt4NibbleOffset(blockXPixel, blockYPixel);

    const std::uint64_t nibbleAddress =
        static_cast<std::uint64_t>(basePointer) * 512U +
        static_cast<std::uint64_t>(page) * 16384U +
        static_cast<std::uint64_t>(block) * 512U +
        pixelNibbleOffset;
    const std::uint64_t wrappedNibbleAddress =
        nibbleAddress & (static_cast<std::uint64_t>(kSizeBytes) * 2U - 1U);
    byteAddress = static_cast<std::size_t>(wrappedNibbleAddress >> 1U);
    nibbleLane = static_cast<std::uint8_t>(wrappedNibbleAddress & 1U);
    return true;
}

bool GsLocalMemory::writePsmt4Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t pixel) noexcept {
    std::size_t byteAddress = 0U;
    std::uint8_t nibbleLane = 0U;
    if (!pixelNibbleAddress(
            basePointer, bufferWidthUnits64, x, y, byteAddress, nibbleLane)) {
        return false;
    }

    const std::size_t word = byteAddress >> 2U;
    const std::uint32_t shift =
        static_cast<std::uint32_t>(byteAddress & 0x03U) * 8U +
        static_cast<std::uint32_t>(nibbleLane) * 4U;
    const std::uint32_t mask = 0x0FU << shift;
    words_[word] = (words_[word] & ~mask) |
                   ((static_cast<std::uint32_t>(pixel) & 0x0FU) << shift);
    return true;
}

bool GsLocalMemory::readPsmt4Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t& pixel) const noexcept {
    std::size_t byteAddress = 0U;
    std::uint8_t nibbleLane = 0U;
    if (!pixelNibbleAddress(
            basePointer, bufferWidthUnits64, x, y, byteAddress, nibbleLane)) {
        return false;
    }

    const std::uint32_t shift =
        static_cast<std::uint32_t>(byteAddress & 0x03U) * 8U +
        static_cast<std::uint32_t>(nibbleLane) * 4U;
    pixel = static_cast<std::uint8_t>(
        (words_[byteAddress >> 2U] >> shift) & 0x0FU);
    return true;
}

bool GsLocalMemory::writePsmt8Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelByteAddress(
            basePointer, bufferWidthUnits64, x, y, address)) {
        return false;
    }

    const std::size_t word = address >> 2U;
    const std::uint32_t shift =
        static_cast<std::uint32_t>(address & 0x03U) * 8U;
    const std::uint32_t mask = 0xFFU << shift;
    words_[word] = (words_[word] & ~mask) |
                   (static_cast<std::uint32_t>(pixel) << shift);
    return true;
}

bool GsLocalMemory::readPsmt8Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelByteAddress(
            basePointer, bufferWidthUnits64, x, y, address)) {
        return false;
    }

    const std::uint32_t shift =
        static_cast<std::uint32_t>(address & 0x03U) * 8U;
    pixel = static_cast<std::uint8_t>(
        (words_[address >> 2U] >> shift) & 0xFFU);
    return true;
}


bool GsLocalMemory::writePsmz32Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    words_[address ^ kDepthBufferWordAddressXor] = pixel;
    return true;
}

bool GsLocalMemory::readPsmz32Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    pixel = words_[address ^ kDepthBufferWordAddressXor];
    return true;
}

bool GsLocalMemory::writePsmz24Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t pixel) noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    auto& word = words_[address ^ kDepthBufferWordAddressXor];
    word = (word & 0xFF000000U) | (pixel & 0x00FFFFFFU);
    return true;
}

bool GsLocalMemory::readPsmz24Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t& pixel) const noexcept {
    std::size_t address = 0U;
    if (!pixelWordAddress(basePointer, bufferWidthPages, x, y, address)) {
        return false;
    }
    pixel = words_[address ^ kDepthBufferWordAddressXor] & 0x00FFFFFFU;
    return true;
}

bool GsLocalMemory::writePsmz16Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t pixel) noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }
    address ^= kDepthBufferWordAddressXor;
    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    const std::uint32_t mask = 0xFFFFU << shift;
    words_[address] = (words_[address] & ~mask) |
                      (static_cast<std::uint32_t>(pixel) << shift);
    return true;
}

bool GsLocalMemory::readPsmz16Pixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t& pixel) const noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }
    address ^= kDepthBufferWordAddressXor;
    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    pixel = static_cast<std::uint16_t>((words_[address] >> shift) & 0xFFFFU);
    return true;
}

bool GsLocalMemory::writePsmz16sPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t pixel) noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress16s(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }
    address ^= kDepthBufferWordAddressXor;
    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    const std::uint32_t mask = 0xFFFFU << shift;
    words_[address] = (words_[address] & ~mask) |
                      (static_cast<std::uint32_t>(pixel) << shift);
    return true;
}

bool GsLocalMemory::readPsmz16sPixel(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t& pixel) const noexcept {
    std::size_t address = 0U;
    std::uint8_t halfWord = 0U;
    if (!pixelHalfWordAddress16s(
            basePointer, bufferWidthPages, x, y, address, halfWord)) {
        return false;
    }
    address ^= kDepthBufferWordAddressXor;
    const std::uint32_t shift = static_cast<std::uint32_t>(halfWord) * 16U;
    pixel = static_cast<std::uint16_t>((words_[address] >> shift) & 0xFFFFU);
    return true;
}


} // namespace droidsx2::core::ps2
