#pragma once

#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_dmac.hpp"
#include "droidsx2/core/ps2/ee_intc.hpp"
#include "droidsx2/core/ps2/gif_unit.hpp"
#include "droidsx2/core/ps2/gs_local_memory.hpp"
#include "droidsx2/core/ps2/gs_clut.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/iop_memory_bus.hpp"
#include "droidsx2/core/ps2/ee_timers.hpp"

#include <array>
#include <cstdint>

namespace droidsx2::core::ps2 {

enum class EeMemoryFault : std::uint8_t {
    None,
    AddressError,
    TlbMiss,
    TlbInvalid,
    TlbModified,
    BusError
};

struct EeCodePageStamp final {
    std::uint32_t virtualPageBase = 0U;
    std::uint32_t physicalPageBase = 0U;
    std::uint64_t generation = 0U;
    std::uint8_t cacheMode = 0U;
};

enum class EeMmioRegion : std::uint8_t {
    None,
    Timers, Ipu, Gif, Vif0, Vif1,
    Vif0Fifo, Vif1Fifo, GifFifo, IpuFifo,
    Vif0Dma, Vif1Dma, GifDma, FromIpuDma, ToIpuDma,
    Sif0Dma, Sif1Dma, Sif2Dma, FromScratchpadDma, ToScratchpadDma,
    Dmac, Intc, Sio, Sbus, SbusPs1, MemoryController, DmacExtension,
    IopRamAlias, IopHardwarePage3, GsRegisterPage0, GsPrivilegedPage1
};

struct EeMemoryAccessResult final {
    EeMemoryFault fault = EeMemoryFault::BusError;
    std::uint32_t virtualAddress = 0;
    std::uint32_t physicalAddress = 0;
    std::uint8_t cacheMode = 0;
    std::uint8_t tlbIndex = 0xFFU;
    std::uint8_t width = 0U;
    EeTlbAccess access = EeTlbAccess::Read;
    bool directMapped = false;

    constexpr bool succeeded() const noexcept { return fault == EeMemoryFault::None; }
};

/**
 * First-stage EE address translator and memory access path.
 *
 * KSEG0/KSEG1 are translated directly. Other virtual segments go through the
 * current COP0 ASID and the 48-entry EE TLB. The result is then passed to the
 * physical EE memory map. CPU privilege checks, caches and memory-mapped
 * devices remain separate future components. A failed access can be forwarded
 * explicitly to COP0 for R5900 exception entry.
 */
class EeMemoryBus final {
public:
    EeMemoryBus(EeMemory& memory, EeCop0& cop0)
        : memory_(memory), cop0_(cop0), iopMemory_(memory), iopBus_(iopMemory_) {}

    static EeMmioRegion classifyMmioRegion(std::uint32_t physicalAddress) noexcept;
    static const char* mmioRegionName(EeMmioRegion region) noexcept;

    bool getCodePageStamp(std::uint32_t virtualAddress,
                          EeCodePageStamp& stamp) const noexcept;
    bool isCodePageStampCurrent(const EeCodePageStamp& stamp) const noexcept;

    EeMemoryAccessResult translate(
        std::uint32_t virtualAddress,
        std::uint8_t width,
        EeTlbAccess access) const noexcept;

    EeMemoryAccessResult fetch32(
        std::uint32_t virtualAddress,
        std::uint32_t& value) const noexcept;

    EeMemoryAccessResult read8(std::uint32_t virtualAddress, std::uint8_t& value) const noexcept;
    EeMemoryAccessResult read16(std::uint32_t virtualAddress, std::uint16_t& value) const noexcept;
    EeMemoryAccessResult read32(std::uint32_t virtualAddress, std::uint32_t& value) const noexcept;
    EeMemoryAccessResult read64(std::uint32_t virtualAddress, std::uint64_t& value) const noexcept;
    EeMemoryAccessResult read128(
        std::uint32_t virtualAddress,
        std::uint64_t& low,
        std::uint64_t& high) const noexcept;

    EeMemoryAccessResult write8(std::uint32_t virtualAddress, std::uint8_t value) noexcept;
    EeMemoryAccessResult write16(std::uint32_t virtualAddress, std::uint16_t value) noexcept;
    EeMemoryAccessResult write32(std::uint32_t virtualAddress, std::uint32_t value) noexcept;
    EeMemoryAccessResult write64(std::uint32_t virtualAddress, std::uint64_t value) noexcept;
    EeMemoryAccessResult write128(
        std::uint32_t virtualAddress,
        std::uint64_t low,
        std::uint64_t high) noexcept;

    /** Advances the provisional EE clock and services pending device DMA. */
    void advanceCycles(std::uint32_t cycles) noexcept;
    void advanceIopCycles(std::uint64_t cycles) noexcept;
    const EeTimers& timers() const noexcept { return timers_; }
    const EeIntc& intcUnit() const noexcept { return intc_; }
    const EeDmac& dmacUnit() const noexcept { return dmac_; }
    IopMemory& iopMemory() noexcept { return iopMemory_; }
    const IopMemory& iopMemory() const noexcept { return iopMemory_; }
    IopMemoryBus& iopBus() noexcept { return iopBus_; }
    const IopMemoryBus& iopBus() const noexcept { return iopBus_; }
    void raiseIntcInterrupt(std::uint8_t source) noexcept { intc_.raise(source); }
    std::uint32_t pendingCpuInterruptMask() const noexcept;
    const GifUnit& gifUnit() const noexcept { return gif_; }
    bool gsBusDirectionToEe() const noexcept { return gif_.busDirectionToEe(); }
    bool gsOperationHeld() const noexcept { return gif_.operationHeld(); }
    bool readGsLocalMemoryPsmct32(std::uint32_t basePointer,
                                  std::uint32_t bufferWidthPages,
                                  std::uint32_t x,
                                  std::uint32_t y,
                                  std::uint32_t& pixel) const noexcept;
    bool readGsLocalMemoryPsmct16(std::uint32_t basePointer,
                                  std::uint32_t bufferWidthPages,
                                  std::uint32_t x,
                                  std::uint32_t y,
                                  std::uint16_t& pixel) const noexcept;
    bool readGsLocalMemoryPsmct24(std::uint32_t basePointer,
                                  std::uint32_t bufferWidthPages,
                                  std::uint32_t x,
                                  std::uint32_t y,
                                  std::uint32_t& pixel) const noexcept;
    bool readGsLocalMemoryPsmt8(std::uint32_t basePointer,
                                std::uint32_t bufferWidthUnits64,
                                std::uint32_t x,
                                std::uint32_t y,
                                std::uint8_t& index) const noexcept;
    bool readGsLocalMemoryPsmt4(std::uint32_t basePointer,
                                std::uint32_t bufferWidthUnits64,
                                std::uint32_t x,
                                std::uint32_t y,
                                std::uint8_t& index) const noexcept;
    bool readGsClutEntry(std::uint32_t index,
                         GsClutEntry& entry) const noexcept;
    bool readGsIndexedTexel(std::uint64_t tex0,
                            std::uint32_t textureBasePointer,
                            std::uint32_t textureBufferWidthUnits64,
                            std::uint32_t x,
                            std::uint32_t y,
                            GsClutEntry& entry) const noexcept;
    bool readGsIndexedTexelRgba(std::uint64_t tex0,
                                std::uint32_t textureBasePointer,
                                std::uint32_t textureBufferWidthUnits64,
                                std::uint32_t x,
                                std::uint32_t y,
                                std::uint32_t& rgba8888) const noexcept;
    std::uint64_t gsImageTransferPixelsRemaining() const noexcept;

    /** Reads one GS local-to-host quadword for the VIF1 FDR readback path. */
    bool readGsLocalToHostQword(std::uint64_t& low,
                                std::uint64_t& high) noexcept;
    std::uint64_t gsLocalToHostPixelsRemaining() const noexcept;
    std::uint32_t gsLocalToHostQwordsAvailable() const noexcept;

    /** Converts a failed bus access into the corresponding R5900 exception. */
    EeExceptionResult enterExceptionForFault(
        const EeMemoryAccessResult& accessResult,
        EeTlbAccess access,
        std::uint32_t currentPc,
        bool inBranchDelaySlot) noexcept;

private:
    struct Vif1FifoQword final {
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
    };

    static EeMemoryFault mapTlbFault(EeTlbFault fault) noexcept;
    static EeMemoryAccessResult accessFailure(
        std::uint32_t virtualAddress,
        std::uint8_t width,
        EeTlbAccess access,
        EeMemoryFault fault) noexcept;
    static bool isDeviceRegion(std::uint32_t physicalAddress) noexcept;
    static bool isIopMemoryAlias(std::uint32_t physicalAddress) noexcept;
    bool readIopMemoryAlias(std::uint32_t physicalAddress,
                            std::uint8_t width,
                            std::uint64_t& value) const noexcept;
    bool writeIopMemoryAlias(std::uint32_t physicalAddress,
                             std::uint8_t width,
                             std::uint64_t value) noexcept;
    bool readVif1Register(std::uint32_t physicalAddress,
                          std::uint8_t width,
                          std::uint64_t& value) const noexcept;
    bool writeVif1Register(std::uint32_t physicalAddress,
                           std::uint8_t width,
                           std::uint64_t value) noexcept;
    void resetVif1Registers() noexcept;
    void clearVif1ReverseFifo() noexcept;
    void refillVif1ReverseFifo() noexcept;
    bool popVif1ReverseFifoQword(std::uint64_t& low,
                                 std::uint64_t& high) noexcept;
    bool readDevice(
        std::uint32_t physicalAddress,
        std::uint8_t width,
        std::uint64_t& value) const noexcept;
    bool writeDevice(
        std::uint32_t physicalAddress,
        std::uint8_t width,
        std::uint64_t value) noexcept;
    bool readGsRegister(
        std::uint32_t physicalAddress,
        std::uint8_t width,
        std::uint64_t& value) const noexcept;
    bool writeGsRegister(
        std::uint32_t physicalAddress,
        std::uint8_t width,
        std::uint64_t value) noexcept;
    bool readGsRegister128(
        std::uint32_t physicalAddress,
        std::uint64_t& low,
        std::uint64_t& high) const noexcept;
    bool writeGsRegister128(
        std::uint32_t physicalAddress,
        std::uint64_t low,
        std::uint64_t high) noexcept;
    void writeGsCsr(std::uint32_t value) noexcept;
    void writeGsImr(std::uint32_t value) noexcept;
    void refreshGsInterrupt() noexcept;
    void resetGsRegisters() noexcept;
    static void dispatchGifAdWrite(void* context,
                                   std::uint8_t gsRegister,
                                   std::uint64_t value) noexcept;
    static void dispatchGifImageWrite(void* context,
                                      std::uint64_t low,
                                      std::uint64_t high) noexcept;
    void applyGifAdWrite(std::uint8_t gsRegister, std::uint64_t value) noexcept;
    void applyGsRegisterValue(std::uint8_t gsRegister, std::uint64_t value) noexcept;
    void applyGifImageWrite(std::uint64_t low, std::uint64_t high) noexcept;
    void applyGsTransferWord64(std::uint64_t value) noexcept;
    void applyGsTransferPixel(std::uint32_t pixel) noexcept;
    bool performGsLocalToLocalTransfer() noexcept;
    static bool readDmaQword(void* context,
                             std::uint32_t physicalAddress,
                             std::uint64_t& low,
                             std::uint64_t& high) noexcept;
    static bool hasSif0FifoQword(void* context) noexcept;
    static bool readSif0FifoQword(void* context,
                                 std::uint64_t& low,
                                 std::uint64_t& high) noexcept;
    static bool writeSif1FifoQword(void* context,
                                   std::uint64_t low,
                                   std::uint64_t high) noexcept;
    static bool readSif2FifoQword(void* context,
                                  std::uint64_t& low,
                                  std::uint64_t& high) noexcept;
    static bool writeSif2FifoQword(void* context,
                                   std::uint64_t low,
                                   std::uint64_t high) noexcept;
    static std::size_t getSif1FifoFreeQwords(void* context) noexcept;
    static bool writeGifPath3Qword(void* context,
                                   std::uint64_t low,
                                   std::uint64_t high) noexcept;
    static bool hasVif1FifoQword(void* context) noexcept;
    static bool readVif1FifoQword(void* context,
                                  std::uint64_t& low,
                                  std::uint64_t& high) noexcept;
    static bool writeDmaQword(void* context,
                              std::uint32_t physicalAddress,
                              std::uint64_t low,
                              std::uint64_t high) noexcept;
    void serviceDmac() noexcept;

    EeMemory& memory_;
    EeCop0& cop0_;
    IopMemory iopMemory_;
    IopMemoryBus iopBus_;
    EeTimers timers_{};
    EeIntc intc_{};
    std::array<std::uint8_t, 0x100U> dmacExtension_{};
    std::array<std::uint8_t, 0x1000U> gsRegisterPage0_{};
    std::array<std::uint32_t, 24U> vif1Registers_{};
    std::array<Vif1FifoQword, hardware_data::ee::kVif1FifoQwordCapacity>
        vif1ReverseFifo_{};
    std::uint32_t vif1ReverseFifoReadIndex_ = 0U;
    std::uint32_t vif1ReverseFifoWriteIndex_ = 0U;
    std::uint32_t vif1ReverseFifoCount_ = 0U;
    std::array<std::uint8_t, 0x1000U> gsPrivilegedPage1_{};
    GsLocalMemory gsLocalMemory_{};
    GsClut gsClut_{};
    std::array<std::uint64_t, 2U> gsTextureRegisters_{};
    std::uint64_t gsTexclutRegister_ = 0U;
    std::uint32_t gsTransferSourceBaseBlock_ = 0U;
    std::uint32_t gsTransferSourceBufferWidth_ = 0U;
    std::uint32_t gsTransferSourcePixelStorageMode_ = 0U;
    std::uint32_t gsTransferSourceX_ = 0U;
    std::uint32_t gsTransferSourceY_ = 0U;
    std::uint32_t gsTransferBaseBlock_ = 0U;
    std::uint32_t gsTransferBufferWidth_ = 0U;
    std::uint32_t gsTransferPixelStorageMode_ = 0U;
    std::uint32_t gsTransferDestinationX_ = 0U;
    std::uint32_t gsTransferDestinationY_ = 0U;
    std::uint32_t gsTransferPixelOrder_ = 0U;
    std::uint32_t gsTransferWidth_ = 0U;
    std::uint32_t gsTransferHeight_ = 0U;
    std::uint32_t gsTransferDirection_ = 3U;
    std::uint32_t gsTransferPartial24Pixel_ = 0U;
    std::uint8_t gsTransferPartial24Bytes_ = 0U;
    std::uint64_t gsTransferPixelsTotal_ = 0U;
    std::uint64_t gsTransferPixelsWritten_ = 0U;
    std::uint64_t gsTransferPixelsRead_ = 0U;
    std::uint32_t gsTransferReadCurrentPixel_ = 0U;
    std::uint8_t gsTransferReadPixelBitOffset_ = 0U;
    bool gsHostToLocalTransferActive_ = false;
    bool gsLocalToHostTransferActive_ = false;
    std::uint64_t gsCsrStatus_ = 0x00000000551B4000ULL;
    std::uint32_t gsImr_ = 0x00007F00U;
    GifUnit gif_{};
    EeDmac dmac_{};

};

} // namespace droidsx2::core::ps2
