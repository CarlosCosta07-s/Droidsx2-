#include "droidsx2/core/ps2/gif_unit.hpp"

#include <cstdint>
#include <iostream>

namespace {
using droidsx2::core::ps2::GifUnit;

int failures = 0;
std::uint32_t callbackCount = 0U;
std::uint8_t callbackRegister = 0xFFU;
std::uint64_t callbackValue = 0U;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void captureAdWrite(void*, std::uint8_t reg, std::uint64_t value) noexcept {
    ++callbackCount;
    callbackRegister = reg;
    callbackValue = value;
}

void resetCallback() {
    callbackCount = 0U;
    callbackRegister = 0xFFU;
    callbackValue = 0U;
}

struct RegisterWriteLog final {
    std::uint8_t registers[8]{};
    std::uint64_t values[8]{};
    std::uint8_t count = 0U;
};

struct ImageWriteLog final {
    std::uint64_t low[4]{};
    std::uint64_t high[4]{};
    std::uint8_t count = 0U;
};

void captureImageWrite(
    void* context, std::uint64_t low, std::uint64_t high) noexcept {
    if (context == nullptr) {
        return;
    }
    auto& log = *static_cast<ImageWriteLog*>(context);
    if (log.count < 4U) {
        log.low[log.count] = low;
        log.high[log.count] = high;
        ++log.count;
    }
}

void captureRegisterWrite(
    void* context, std::uint8_t reg, std::uint64_t value) noexcept {
    if (context == nullptr) {
        return;
    }
    auto& log = *static_cast<RegisterWriteLog*>(context);
    if (log.count < 8U) {
        log.registers[log.count] = reg;
        log.values[log.count] = value;
        ++log.count;
    }
}

void testGifControlRegisters() {
    GifUnit gif;
    std::uint64_t value = 0U;

    check(gif.readRegister(GifUnit::kRegisterStatus, 4U, value) && value == 0U,
          "GIF STAT starts clear after reset");

    check(gif.writeRegister(GifUnit::kRegisterMode, 4U, 0xFFFFFFFFU),
          "GIF MODE write is accepted");
    check(gif.readRegister(GifUnit::kRegisterMode, 4U, value) && value == 0x5U,
          "GIF MODE retains only M3R and IMT bits");
    check(gif.readRegister(GifUnit::kRegisterStatus, 4U, value) &&
              (value & 0x5U) == 0x5U,
          "GIF STAT reflects the selected mode bits");

    check(gif.writeRegister(GifUnit::kRegisterControl, 4U, 1U << 3U),
          "GIF CTRL PSE pause bit is accepted");
    check(gif.readRegister(GifUnit::kRegisterControl, 4U, value) &&
              value == (1U << 3U),
          "GIF CTRL reports the retained PSE bit");

    check(gif.writeRegister(GifUnit::kRegisterControl, 4U, 1U),
          "GIF CTRL reset command is accepted");
    check(gif.readRegister(GifUnit::kRegisterMode, 4U, value) && value == 0U,
          "GIF CTRL reset restores MODE");
    check(gif.readRegister(GifUnit::kRegisterControl, 4U, value) && value == 0U,
          "GIF CTRL reset self-clears");
}

void testPackedAdTagAndCallback() {
    GifUnit gif;
    resetCallback();

    constexpr std::uint64_t tag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);
    constexpr std::uint64_t payload = 0x8877665544332211ULL;

    check(gif.writePath2Qword(tag, 0xEU, nullptr, captureAdWrite),
          "Path-2 accepts a packed A+D GIFtag");
    check(gif.path2Format() == GifUnit::Path2Format::Packed &&
              gif.path2Active(),
          "GIFtag starts the packed transfer state");

    check(gif.writePath2Qword(payload, 0x00U, nullptr, captureAdWrite),
          "Path-2 accepts its A+D payload qword");
    check(callbackCount == 1U && callbackRegister == 0U &&
              callbackValue == payload,
          "packed A+D item dispatches the GS register index and 64-bit payload");
    check(gif.adWriteCount() == 1U && gif.lastAdRegister() == 0U &&
              gif.lastAdValue() == payload,
          "GIF records the latest A+D write for diagnostics");
    check(gif.path2Format() == GifUnit::Path2Format::Idle &&
              !gif.path2Active() && gif.fifoQwordCount() == 0U,
          "EOP completes the Path-2 packet and clears its active state");
    check(gif.processedQwords() == 2U,
          "GIF processed both the tag and its payload qword");
}

void testRegListAndImagePacketLengths() {
    GifUnit gif;
    RegisterWriteLog writes{};

    const std::uint64_t regListTag =
        1ULL | (1ULL << 15U) | (1ULL << 58U) | (3ULL << 60U);
    check(gif.writePath2Qword(regListTag, 0x321U, &writes, captureRegisterWrite),
          "Path-2 accepts a REGLIST tag with three GS register descriptors");
    check(gif.path2Format() == GifUnit::Path2Format::RegList,
          "REGLIST tag selects the register-list parser state");
    check(gif.writePath2Qword(0x1111U, 0x2222U, &writes, captureRegisterWrite) &&
              gif.writePath2Qword(0x3333U, 0x4444U, &writes, captureRegisterWrite),
          "REGLIST parser consumes two 64-bit values per qword and pads odd counts");
    check(writes.count == 3U &&
              writes.registers[0] == 1U && writes.values[0] == 0x1111U &&
              writes.registers[1] == 2U && writes.values[1] == 0x2222U &&
              writes.registers[2] == 3U && writes.values[2] == 0x3333U,
          "REGLIST dispatches descriptor-selected GS registers in order and ignores padding");
    check(gif.path2Format() == GifUnit::Path2Format::Idle &&
              !gif.path2Active(),
          "odd-sized REGLIST packet ends after its padded final qword");

    writes = {};
    const std::uint64_t path3RegListTag =
        1ULL | (1ULL << 15U) | (1ULL << 58U) | (2ULL << 60U);
    check(gif.writePath3Qword(
              path3RegListTag, 0x54U, &writes, captureRegisterWrite),
          "Path-3 accepts a REGLIST tag with two GS register descriptors");
    check(gif.writePath3Qword(
              0xAAAAAAAAAAAAAAAAULL, 0xBBBBBBBBBBBBBBBBULL,
              &writes, captureRegisterWrite),
          "Path-3 consumes its REGLIST register payload qword");
    check(writes.count == 2U &&
              writes.registers[0] == 4U &&
              writes.values[0] == 0xAAAAAAAAAAAAAAAAULL &&
              writes.registers[1] == 5U &&
              writes.values[1] == 0xBBBBBBBBBBBBBBBBULL &&
              !gif.path3Active(),
          "Path-3 dispatches both REGLIST values and releases ownership at EOP");

    writes = {};
    const std::uint64_t ignoredDescriptorsTag =
        1ULL | (1ULL << 15U) | (1ULL << 58U) | (3ULL << 60U);
    check(gif.writePath2Qword(
              ignoredDescriptorsTag, 0xBFEU, &writes, captureRegisterWrite) &&
              gif.writePath2Qword(
                  0x1111222233334444ULL, 0x5555666677778888ULL,
                  &writes, captureRegisterWrite) &&
              gif.writePath2Qword(
                  0x9999AAAABBBBCCCCULL, 0xDDDDEEEEFFFF0000ULL,
                  &writes, captureRegisterWrite),
          "REGLIST consumes all qwords for A+D, reserved and NOP descriptor slots");
    check(writes.count == 0U && gif.path2Format() == GifUnit::Path2Format::Idle,
          "REGLIST does not misinterpret special, reserved or NOP descriptors as GS register IDs");

    const std::uint64_t imageTag =
        2ULL | (1ULL << 15U) | (2ULL << 58U);
    ImageWriteLog imageWrites{};
    check(gif.writePath2Qword(
              imageTag, 0U, &imageWrites, nullptr, captureImageWrite),
          "Path-2 accepts an IMAGE GIFtag");
    check(gif.path2Format() == GifUnit::Path2Format::Image,
          "IMAGE tag selects image payload state");
    check(gif.writePath2Qword(
              0xAAU, 0xBBU, &imageWrites, nullptr, captureImageWrite) &&
              gif.path2Format() == GifUnit::Path2Format::Image,
          "IMAGE parser retains state until NLOOP qwords are consumed");
    check(imageWrites.count == 1U &&
              imageWrites.low[0] == 0xAAU &&
              imageWrites.high[0] == 0xBBU,
          "IMAGE forwards the first complete 128-bit payload qword");
    check(gif.writePath2Qword(
              0xCCU, 0xDDU, &imageWrites, nullptr, captureImageWrite) &&
              gif.path2Format() == GifUnit::Path2Format::Idle &&
              !gif.path2Active(),
          "IMAGE packet completes after its declared qword count");
    check(imageWrites.count == 2U &&
              imageWrites.low[1] == 0xCCU &&
              imageWrites.high[1] == 0xDDU,
          "IMAGE forwards the final qword before releasing the GIF path");

    gif.reset();
    imageWrites = {};
    const std::uint64_t image2Tag =
        1ULL | (1ULL << 15U) | (3ULL << 58U);
    check(gif.writePath2Qword(
              image2Tag, 0U, &imageWrites, nullptr, captureImageWrite) &&
              gif.path2Format() == GifUnit::Path2Format::Image,
          "Path-2 IMAGE2 tag selects the shared image payload state");
    check(gif.writePath2Qword(
              0x123456789ABCDEF0ULL, 0x0FEDCBA987654321ULL,
              &imageWrites, nullptr, captureImageWrite) &&
              imageWrites.count == 1U &&
              imageWrites.low[0] == 0x123456789ABCDEF0ULL &&
              imageWrites.high[0] == 0x0FEDCBA987654321ULL &&
              gif.path2Format() == GifUnit::Path2Format::Idle,
          "IMAGE2 forwards its payload qword through the same callback");
}

void testPath3InputAndPathArbitration() {
    GifUnit gif;
    resetCallback();

    // Leave Path 2 active across the end of a non-EOP tag.
    constexpr std::uint64_t path2Tag = 1ULL | (1ULL << 60U);
    check(gif.writePath2Qword(path2Tag, 0xEU, nullptr, captureAdWrite),
          "Path 2 accepts a non-EOP packed GIFtag");
    check(gif.path2Active() && gif.activePath() == 2U,
          "Path 2 remains the active GIF input owner until EOP");
    check(!gif.writePath3Qword(path2Tag, 0xEU, nullptr, captureAdWrite),
          "Path 3 cannot interleave a packet while Path 2 owns the GIF");

    check(gif.writePath2Qword(0x1111222233334444ULL, 0U,
                              nullptr, captureAdWrite),
          "Path 2 consumes the payload of its non-EOP tag");
    const std::uint64_t emptyEopTag = (1ULL << 15U) | (1ULL << 60U);
    check(gif.writePath2Qword(emptyEopTag, 0U, nullptr, captureAdWrite),
          "Path 2 accepts a zero-loop EOP tag to release arbitration");
    check(!gif.path2Active() && gif.activePath() == 0U,
          "Path 2 releases the GIF after the EOP tag");
    resetCallback();

    constexpr std::uint64_t path3Tag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);
    constexpr std::uint64_t signalValue = 0x123456789ABCDEF0ULL;
    check(gif.writePath3Qword(path3Tag, 0xEU, nullptr, captureAdWrite),
          "Path 3 accepts a packed A+D GIFtag");
    check(gif.path3Active() && gif.activePath() == 3U,
          "Path 3 becomes the active GIF input owner");
    check(gif.writePath3Qword(signalValue, 0x60U, nullptr, captureAdWrite),
          "Path 3 accepts its A+D payload qword");
    check(callbackCount == 1U && callbackRegister == 0x60U &&
              callbackValue == signalValue,
          "Path 3 A+D packet reports its GS register and value");
    check(!gif.path3Active() && gif.activePath() == 0U,
          "Path 3 EOP releases GIF arbitration");
}

void testFifoBackpressureAndBusDirection() {
    GifUnit gif;
    resetCallback();
    check(gif.writeRegister(GifUnit::kRegisterControl, 4U, 1U << 3U),
          "GIF FIFO test pauses packet consumption");
    for (std::size_t i = 0U; i < GifUnit::kFifoCapacityQwords; ++i) {
        check(gif.writePath2Qword(i, i + 1U, nullptr, captureAdWrite),
              "GIF FIFO accepts data up to its 16-QW capacity while paused");
    }
    check(!gif.writePath2Qword(0xAAU, 0xBBU, nullptr, captureAdWrite),
          "GIF FIFO rejects a seventeenth queued qword while full");
    check(gif.fifoQwordCount() == GifUnit::kFifoCapacityQwords,
          "GIF FIFO count is capped at 16 QW");

    std::uint64_t status = 0U;
    check(gif.readRegister(GifUnit::kRegisterStatus, 4U, status) &&
              ((status >> 24U) & 0x1FU) == 16U &&
              (status & (1U << 7U)) != 0U,
          "GIF STAT reports full FIFO occupancy and P2Q");

    check(gif.writeRegister(GifUnit::kRegisterControl, 4U, 1U),
          "GIF CTRL reset clears a full paused FIFO");
    check(gif.fifoQwordCount() == 0U,
          "GIF reset clears the FIFO count");

    gif.setBusDirectionToEe(true);
    check(gif.busDirectionToEe() && gif.operationHeld(),
          "BUSDIR GS-to-EE direction sets GIF DIR and OPH");
    check(!gif.writePath2Qword(1U, 2U),
          "Path-2 upload is rejected while GIF direction is GS-to-EE");
    gif.setBusDirectionToEe(false);
    check(!gif.busDirectionToEe() && !gif.operationHeld(),
          "BUSDIR EE-to-GS direction clears the output-held state");
}

} // namespace

int main() {
    testGifControlRegisters();
    testPackedAdTagAndCallback();
    testRegListAndImagePacketLengths();
    testPath3InputAndPathArbitration();
    testFifoBackpressureAndBusDirection();

    if (failures != 0) {
        std::cerr << failures << " GIF unit test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 GIF unit tests passed.\n";
    return 0;
}
