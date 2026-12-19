#include "droidsx2/core/ps2/gs_local_memory.hpp"

#include <algorithm>
#include <array>

namespace droidsx2::core::ps2 {

namespace {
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
} // namespace

GsLocalMemory::GsLocalMemory()
    : words_(kWordCount, 0U) {}

void GsLocalMemory::reset() noexcept {
    std::fill(words_.begin(), words_.end(), 0U);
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

} // namespace droidsx2::core::ps2
