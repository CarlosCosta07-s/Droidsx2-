#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace droidsx2::core::ps2 {

class GsLocalMemory final {
public:
    static constexpr std::uint32_t kSizeBytes = 0x00400000U;
    static constexpr std::uint32_t kWordCount = kSizeBytes / sizeof(std::uint32_t);

    GsLocalMemory();

    void reset() noexcept;

    // Raw sequential access inside GS 256-byte blocks. The offset may span
    // multiple adjacent blocks, as the CSM1 palette source does.
    bool writeBlockWord(std::uint32_t baseBlock,
                        std::uint32_t wordOffset,
                        std::uint32_t value) noexcept;
    bool readBlockWord(std::uint32_t baseBlock,
                       std::uint32_t wordOffset,
                       std::uint32_t& value) const noexcept;
    bool writeBlockHalfword(std::uint32_t baseBlock,
                            std::uint32_t halfwordOffset,
                            std::uint16_t value) noexcept;
    bool readBlockHalfword(std::uint32_t baseBlock,
                           std::uint32_t halfwordOffset,
                           std::uint16_t& value) const noexcept;

    bool writePsmct32Pixel(std::uint32_t basePointer,
                           std::uint32_t bufferWidthPages,
                           std::uint32_t x,
                           std::uint32_t y,
                           std::uint32_t pixel) noexcept;

    bool readPsmct32Pixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint32_t& pixel) const noexcept;

    // High-index texture modes address the upper byte/nibbles of PSMCT32
    // pixels, sharing its 64x32 page and 8x8 block address calculation.
    bool writePsmt8hPixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint8_t pixel) noexcept;
    bool readPsmt8hPixel(std::uint32_t basePointer,
                         std::uint32_t bufferWidthPages,
                         std::uint32_t x,
                         std::uint32_t y,
                         std::uint8_t& pixel) const noexcept;
    bool writePsmt4hlPixel(std::uint32_t basePointer,
                           std::uint32_t bufferWidthPages,
                           std::uint32_t x,
                           std::uint32_t y,
                           std::uint8_t pixel) noexcept;
    bool readPsmt4hlPixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint8_t& pixel) const noexcept;
    bool writePsmt4hhPixel(std::uint32_t basePointer,
                           std::uint32_t bufferWidthPages,
                           std::uint32_t x,
                           std::uint32_t y,
                           std::uint8_t pixel) noexcept;
    bool readPsmt4hhPixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint8_t& pixel) const noexcept;

    bool writePsmct24Pixel(std::uint32_t basePointer,
                           std::uint32_t bufferWidthPages,
                           std::uint32_t x,
                           std::uint32_t y,
                           std::uint32_t pixel) noexcept;

    bool readPsmct24Pixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint32_t& pixel) const noexcept;

    bool writePsmz32Pixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint32_t pixel) noexcept;
    bool readPsmz32Pixel(std::uint32_t basePointer,
                         std::uint32_t bufferWidthPages,
                         std::uint32_t x,
                         std::uint32_t y,
                         std::uint32_t& pixel) const noexcept;
    bool writePsmz24Pixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint32_t pixel) noexcept;
    bool readPsmz24Pixel(std::uint32_t basePointer,
                         std::uint32_t bufferWidthPages,
                         std::uint32_t x,
                         std::uint32_t y,
                         std::uint32_t& pixel) const noexcept;

    bool writePsmct16Pixel(std::uint32_t basePointer,
                           std::uint32_t bufferWidthPages,
                           std::uint32_t x,
                           std::uint32_t y,
                           std::uint16_t pixel) noexcept;

    bool readPsmct16Pixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint16_t& pixel) const noexcept;

    bool writePsmct16sPixel(std::uint32_t basePointer,
                            std::uint32_t bufferWidthPages,
                            std::uint32_t x,
                            std::uint32_t y,
                            std::uint16_t pixel) noexcept;

    bool readPsmct16sPixel(std::uint32_t basePointer,
                           std::uint32_t bufferWidthPages,
                           std::uint32_t x,
                           std::uint32_t y,
                           std::uint16_t& pixel) const noexcept;

    bool writePsmz16Pixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint16_t pixel) noexcept;
    bool readPsmz16Pixel(std::uint32_t basePointer,
                         std::uint32_t bufferWidthPages,
                         std::uint32_t x,
                         std::uint32_t y,
                         std::uint16_t& pixel) const noexcept;
    bool writePsmz16sPixel(std::uint32_t basePointer,
                           std::uint32_t bufferWidthPages,
                           std::uint32_t x,
                           std::uint32_t y,
                           std::uint16_t pixel) noexcept;
    bool readPsmz16sPixel(std::uint32_t basePointer,
                          std::uint32_t bufferWidthPages,
                          std::uint32_t x,
                          std::uint32_t y,
                          std::uint16_t& pixel) const noexcept;

    bool writePsmt8Pixel(std::uint32_t basePointer,
                         std::uint32_t bufferWidthUnits64,
                         std::uint32_t x,
                         std::uint32_t y,
                         std::uint8_t pixel) noexcept;

    bool readPsmt8Pixel(std::uint32_t basePointer,
                        std::uint32_t bufferWidthUnits64,
                        std::uint32_t x,
                        std::uint32_t y,
                        std::uint8_t& pixel) const noexcept;

    bool writePsmt4Pixel(std::uint32_t basePointer,
                         std::uint32_t bufferWidthUnits64,
                         std::uint32_t x,
                         std::uint32_t y,
                         std::uint8_t pixel) noexcept;

    bool readPsmt4Pixel(std::uint32_t basePointer,
                        std::uint32_t bufferWidthUnits64,
                        std::uint32_t x,
                        std::uint32_t y,
                        std::uint8_t& pixel) const noexcept;

private:
    static bool pixelByteAddress(std::uint32_t basePointer,
                                 std::uint32_t bufferWidthUnits64,
                                 std::uint32_t x,
                                 std::uint32_t y,
                                 std::size_t& byteAddress) noexcept;
    static bool pixelNibbleAddress(std::uint32_t basePointer,
                                   std::uint32_t bufferWidthUnits64,
                                   std::uint32_t x,
                                   std::uint32_t y,
                                   std::size_t& byteAddress,
                                   std::uint8_t& nibbleLane) noexcept;
    static bool pixelHalfWordAddress(std::uint32_t basePointer,
                                     std::uint32_t bufferWidthPages,
                                     std::uint32_t x,
                                     std::uint32_t y,
                                     std::size_t& wordAddress,
                                     std::uint8_t& halfWord) noexcept;
    static bool pixelHalfWordAddress16s(std::uint32_t basePointer,
                                        std::uint32_t bufferWidthPages,
                                        std::uint32_t x,
                                        std::uint32_t y,
                                        std::size_t& wordAddress,
                                        std::uint8_t& halfWord) noexcept;
    static bool pixelWordAddress(std::uint32_t basePointer,
                                 std::uint32_t bufferWidthPages,
                                 std::uint32_t x,
                                 std::uint32_t y,
                                 std::size_t& wordAddress) noexcept;

    std::vector<std::uint32_t> words_;
};

} // namespace droidsx2::core::ps2
