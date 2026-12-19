#pragma once

#include "droidsx2/core/ps2/hardware_data.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace droidsx2::core::ps2 {

/**
 * First-stage PlayStation 2 GIF front end.
 *
 * This unit models the GIF control/status registers, the shared 16-QW input
 * FIFO, Path-2 EE writes and Path-3 DMA writes, plus incremental GIFtag
 * decoding. It dispatches PACKED A+D and REGLIST GS register writes through a
 * callback. IMAGE/IMAGE2 payload uploads, VIF Path 1, and rasterization remain
 * outside this first stage.
 */
class GifUnit final {
public:
    static constexpr std::uint32_t kRegisterControl = hardware_data::gif::kRegisterControl;
    static constexpr std::uint32_t kRegisterMode = hardware_data::gif::kRegisterMode;
    static constexpr std::uint32_t kRegisterStatus = hardware_data::gif::kRegisterStatus;
    static constexpr std::uint32_t kRegisterTag0 = hardware_data::gif::kRegisterTag0;
    static constexpr std::uint32_t kRegisterTag1 = hardware_data::gif::kRegisterTag1;
    static constexpr std::uint32_t kRegisterTag2 = hardware_data::gif::kRegisterTag2;
    static constexpr std::uint32_t kRegisterTag3 = hardware_data::gif::kRegisterTag3;
    static constexpr std::uint32_t kRegisterCount = hardware_data::gif::kRegisterCount;
    static constexpr std::uint32_t kRegisterPath3Count = hardware_data::gif::kRegisterPath3Count;
    static constexpr std::uint32_t kRegisterPath3Tag = hardware_data::gif::kRegisterPath3Tag;

    static constexpr std::size_t kFifoCapacityQwords = hardware_data::gif::kFifoCapacityQwords;

    using AdWriteCallback = void (*)(void* context,
                                     std::uint8_t gsRegister,
                                     std::uint64_t value) noexcept;
    using ImageWriteCallback = void (*)(void* context,
                                        std::uint64_t low,
                                        std::uint64_t high) noexcept;

    enum class Path2Format : std::uint8_t {
        Idle = 0,
        Packed = 1,
        RegList = 2,
        Image = 3
    };

    GifUnit() noexcept = default;

    void reset() noexcept;

    bool readRegister(
        std::uint32_t offset,
        std::uint8_t width,
        std::uint64_t& value) const noexcept;

    bool writeRegister(
        std::uint32_t offset,
        std::uint8_t width,
        std::uint64_t value,
        void* callbackContext = nullptr,
        AdWriteCallback callback = nullptr,
        ImageWriteCallback imageCallback = nullptr) noexcept;

    bool writePath2Qword(
        std::uint64_t low,
        std::uint64_t high,
        void* callbackContext = nullptr,
        AdWriteCallback callback = nullptr,
        ImageWriteCallback imageCallback = nullptr) noexcept;
    bool writePath3Qword(
        std::uint64_t low,
        std::uint64_t high,
        void* callbackContext = nullptr,
        AdWriteCallback callback = nullptr,
        ImageWriteCallback imageCallback = nullptr) noexcept;

    void setBusDirectionToEe(bool enabled) noexcept;

    bool busDirectionToEe() const noexcept { return busDirectionToEe_; }
    bool operationHeld() const noexcept { return operationHeld_; }
    std::uint8_t fifoQwordCount() const noexcept {
        return static_cast<std::uint8_t>(fifoCount_);
    }
    bool path2Active() const noexcept { return path2Active_; }
    bool path3Active() const noexcept { return path3Active_; }
    std::uint8_t activePath() const noexcept {
        return static_cast<std::uint8_t>(activePath_);
    }
    Path2Format path2Format() const noexcept { return path2Format_; }
    std::uint64_t processedQwords() const noexcept { return processedQwords_; }
    std::uint64_t adWriteCount() const noexcept { return adWriteCount_; }
    std::uint8_t lastAdRegister() const noexcept { return lastAdRegister_; }
    std::uint64_t lastAdValue() const noexcept { return lastAdValue_; }

private:
    enum class PathOwner : std::uint8_t {
        None = 0U,
        Path2 = 2U,
        Path3 = 3U
    };

    struct Qword final {
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
    };

    bool paused() const noexcept { return (control_ & (1U << 3U)) != 0U; }
    bool writePathQword(PathOwner path,
                        std::uint64_t low,
                        std::uint64_t high,
                        void* callbackContext,
                        AdWriteCallback callback,
                        ImageWriteCallback imageCallback) noexcept;
    void drainFifo(void* callbackContext,
                   AdWriteCallback callback,
                   ImageWriteCallback imageCallback) noexcept;
    void consumeQword(
        const Qword& qword,
        void* callbackContext,
        AdWriteCallback callback,
        ImageWriteCallback imageCallback) noexcept;
    void beginTag(const Qword& qword) noexcept;
    void consumePackedQword(
        const Qword& qword,
        void* callbackContext,
        AdWriteCallback callback) noexcept;
    void consumeRegListQword(
        const Qword& qword,
        void* callbackContext,
        AdWriteCallback callback) noexcept;
    void finishTag() noexcept;
    std::uint32_t statusRegister() const noexcept;
    std::uint32_t registerValue(std::uint32_t registerOffset) const noexcept;
    bool mergeRegisterWrite(std::uint32_t registerOffset,
                            std::uint8_t lane,
                            std::uint8_t width,
                            std::uint32_t value) noexcept;

    std::array<Qword, kFifoCapacityQwords> fifo_{};
    std::size_t fifoRead_ = 0U;
    std::size_t fifoWrite_ = 0U;
    std::size_t fifoCount_ = 0U;

    std::uint32_t control_ = 0U;
    std::uint32_t mode_ = 0U;
    std::uint32_t tag0_ = 0U;
    std::uint32_t tag1_ = 0U;
    std::uint32_t tag2_ = 0U;
    std::uint32_t tag3_ = 0U;
    std::uint32_t path3Count_ = 0U;
    std::uint32_t path3Tag_ = 0U;

    Path2Format path2Format_ = Path2Format::Idle;
    std::uint64_t registerDescriptors_ = 0U;
    std::uint32_t loopsRemaining_ = 0U;
    std::uint32_t valuesRemaining_ = 0U;
    std::uint32_t qwordsRemaining_ = 0U;
    std::uint8_t registerCount_ = 0U;
    std::uint8_t registerIndex_ = 0U;
    bool tagEndOfPacket_ = false;
    bool path2Active_ = false;
    bool path3Active_ = false;
    PathOwner activePath_ = PathOwner::None;
    PathOwner fifoPath_ = PathOwner::None;

    bool busDirectionToEe_ = false;
    bool operationHeld_ = false;

    std::uint64_t processedQwords_ = 0U;
    std::uint64_t adWriteCount_ = 0U;
    std::uint64_t lastAdValue_ = 0U;
    std::uint8_t lastAdRegister_ = 0xFFU;
};

} // namespace droidsx2::core::ps2
