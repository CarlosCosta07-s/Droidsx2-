#include "droidsx2/core/ps2/ee_memory_bus.hpp"
#include "droidsx2/core/ps2/ee_dmac.hpp"
#include "droidsx2/core/ps2/hardware_data.hpp"

#include <cstddef>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kKseg0Base = 0x80000000U;
constexpr std::uint32_t kKseg1Base = 0xA0000000U;
constexpr std::uint32_t kKsegEnd = 0xC0000000U;
constexpr std::uint32_t kPhysicalAddressMask = 0x1FFFFFFFU;
constexpr std::uint8_t kKseg0Cached = 3U;
constexpr std::uint8_t kKseg1Uncached = 2U;
constexpr std::uint32_t kIopRamAliasStart = hardware_data::memory::kIopMemoryAliasBase;
constexpr std::uint32_t kIopRamAliasEnd =
    kIopRamAliasStart + hardware_data::memory::kIopMemoryAliasBytes;
constexpr std::uint32_t kIopRamPhysicalMask =
    hardware_data::memory::kIopRamPhysicalMask;
constexpr std::uint32_t kDmacExtensionStart = hardware_data::memory::kDmacExtensionBase;
constexpr std::uint32_t kDmacExtensionEnd = hardware_data::memory::kDmacExtensionEnd;
constexpr std::uint32_t kIopHardwarePage3Start = hardware_data::iop::kHardwarePage3Base;
constexpr std::uint32_t kIopHardwarePage3End = hardware_data::iop::kHardwarePage3End;
constexpr std::uint32_t kGsRegisterPage0Start = hardware_data::gs::kRegisterPage0Base;
constexpr std::uint32_t kGsRegisterPage0End = hardware_data::gs::kRegisterPage0End;
constexpr std::uint32_t kGsPrivilegedPage1Start = hardware_data::gs::kRegisterPage1Base;
constexpr std::uint32_t kGsPrivilegedPage1End = hardware_data::gs::kRegisterPage1End;
constexpr std::uint64_t kGsCsrResetReadback = hardware_data::gs::kCsrResetReadback;
constexpr std::uint32_t kGsBusDirOffset = hardware_data::gs::kBusDirOffset;
constexpr std::uint32_t kGsCsrOffset = hardware_data::gs::kCsrOffset;
constexpr std::uint32_t kGsImrOffset = hardware_data::gs::kImrOffset;
constexpr std::uint32_t kGifRegistersStart = hardware_data::gif::kRegisterBase;
constexpr std::uint32_t kGifRegistersEnd = hardware_data::gif::kRegisterEnd;
constexpr std::uint32_t kGifFifoStart = hardware_data::gif::kFifoBase;
constexpr std::uint32_t kGifFifoEnd = hardware_data::gif::kFifoEnd;
constexpr std::uint32_t kVif1RegisterStart = hardware_data::ee::kVif1Registers[0].address;
constexpr std::uint32_t kVif1RegisterEnd = kVif1RegisterStart + 0x180U;
constexpr std::uint32_t kVif1StatusFdrMask = hardware_data::ee::kVif1StatusFields[11].mask;
constexpr std::uint32_t kVif1StatusFqcMask = hardware_data::ee::kVif1StatusFields[12].mask;
constexpr std::uint32_t kVif1StatusFqcShift = hardware_data::ee::kVif1StatusFields[12].shift;

constexpr bool isSupportedWidth(std::uint8_t width) noexcept {
    return width == 1U || width == 2U || width == 4U || width == 8U || width == 16U;
}
static_assert(GsLocalMemory::kSizeBytes == hardware_data::gs::kLocalMemoryBytes,
              "GS local-memory backing size must match the hardware data table");
} // namespace



EeMmioRegion EeMemoryBus::classifyMmioRegion(std::uint32_t address) noexcept {
    if (address >= 0x10000000U && address < 0x10002000U) return EeMmioRegion::Timers;
    if (address >= 0x10002000U && address < 0x10003000U) return EeMmioRegion::Ipu;
    if (address >= 0x10003000U && address < 0x10003800U) return EeMmioRegion::Gif;
    if (address >= 0x10003800U && address < 0x10003C00U) return EeMmioRegion::Vif0;
    if (address >= 0x10003C00U && address < 0x10004000U) return EeMmioRegion::Vif1;
    if (address >= 0x10004000U && address < 0x10005000U) return EeMmioRegion::Vif0Fifo;
    if (address >= 0x10005000U && address < 0x10006000U) return EeMmioRegion::Vif1Fifo;
    if (address >= 0x10006000U && address < 0x10007000U) return EeMmioRegion::GifFifo;
    if (address >= 0x10007000U && address < 0x10008000U) return EeMmioRegion::IpuFifo;
    if (address >= 0x10008000U && address < 0x10009000U) return EeMmioRegion::Vif0Dma;
    if (address >= 0x10009000U && address < 0x1000A000U) return EeMmioRegion::Vif1Dma;
    if (address >= 0x1000A000U && address < 0x1000B000U) return EeMmioRegion::GifDma;
    if (address >= 0x1000B000U && address < 0x1000B400U) return EeMmioRegion::FromIpuDma;
    if (address >= 0x1000B400U && address < 0x1000C000U) return EeMmioRegion::ToIpuDma;
    if (address >= 0x1000C000U && address < 0x1000C400U) return EeMmioRegion::Sif0Dma;
    if (address >= 0x1000C400U && address < 0x1000C800U) return EeMmioRegion::Sif1Dma;
    if (address >= 0x1000C800U && address < 0x1000D000U) return EeMmioRegion::Sif2Dma;
    if (address >= 0x1000D000U && address < 0x1000D400U) return EeMmioRegion::FromScratchpadDma;
    if (address >= 0x1000D400U && address < 0x1000E000U) return EeMmioRegion::ToScratchpadDma;
    if (address >= 0x1000E000U && address < 0x1000F000U) return EeMmioRegion::Dmac;
    if (address >= 0x1000F000U && address < 0x1000F100U) return EeMmioRegion::Intc;
    if (address >= 0x1000F100U && address < 0x1000F200U) return EeMmioRegion::Sio;
    if (address >= 0x1000F200U && address < 0x1000F300U) return EeMmioRegion::Sbus;
    if (address >= 0x1000F300U && address < 0x1000F400U) return EeMmioRegion::SbusPs1;
    if (address >= 0x1000F400U && address < 0x1000F500U) return EeMmioRegion::MemoryController;
    if (address >= 0x1000F500U && address < 0x1000F600U) return EeMmioRegion::DmacExtension;
    if (address >= kIopRamAliasStart && address < kIopRamAliasEnd) return EeMmioRegion::IopRamAlias;
    if (address >= kIopHardwarePage3Start && address < kIopHardwarePage3End)
        return EeMmioRegion::IopHardwarePage3;
    if (address >= kGsRegisterPage0Start && address < kGsRegisterPage0End)
        return EeMmioRegion::GsRegisterPage0;
    if (address >= kGsPrivilegedPage1Start && address < kGsPrivilegedPage1End)
        return EeMmioRegion::GsPrivilegedPage1;
    return EeMmioRegion::None;
}

const char* EeMemoryBus::mmioRegionName(EeMmioRegion region) noexcept {
    switch (region) {
    case EeMmioRegion::None: return "unmapped";
    case EeMmioRegion::Timers: return "timers";
    case EeMmioRegion::Ipu: return "ipu";
    case EeMmioRegion::Gif: return "gif";
    case EeMmioRegion::Vif0: return "vif0";
    case EeMmioRegion::Vif1: return "vif1";
    case EeMmioRegion::Vif0Fifo: return "vif0_fifo";
    case EeMmioRegion::Vif1Fifo: return "vif1_fifo";
    case EeMmioRegion::GifFifo: return "gif_fifo";
    case EeMmioRegion::IpuFifo: return "ipu_fifo";
    case EeMmioRegion::Vif0Dma: return "vif0_dma";
    case EeMmioRegion::Vif1Dma: return "vif1_dma";
    case EeMmioRegion::GifDma: return "gif_dma";
    case EeMmioRegion::FromIpuDma: return "from_ipu_dma";
    case EeMmioRegion::ToIpuDma: return "to_ipu_dma";
    case EeMmioRegion::Sif0Dma: return "sif0_dma";
    case EeMmioRegion::Sif1Dma: return "sif1_dma";
    case EeMmioRegion::Sif2Dma: return "sif2_dma";
    case EeMmioRegion::FromScratchpadDma: return "from_spr_dma";
    case EeMmioRegion::ToScratchpadDma: return "to_spr_dma";
    case EeMmioRegion::Dmac: return "dmac";
    case EeMmioRegion::Intc: return "intc";
    case EeMmioRegion::Sio: return "sio";
    case EeMmioRegion::Sbus: return "sbus";
    case EeMmioRegion::SbusPs1: return "sbus_ps1";
    case EeMmioRegion::MemoryController: return "mch";
    case EeMmioRegion::DmacExtension: return "dmac_extension";
    case EeMmioRegion::IopRamAlias: return "iop_ram_alias";
    case EeMmioRegion::IopHardwarePage3: return "iop_hw_page3";
    case EeMmioRegion::GsRegisterPage0: return "gs_register_page0";
    case EeMmioRegion::GsPrivilegedPage1: return "gs_privileged_page1";
    }
    return "unknown";
}

bool EeMemoryBus::isDeviceRegion(std::uint32_t physicalAddress) noexcept {
    // Keep per-device classification out of the hot RAM path. The three
    // mapped device windows are checked with fixed range comparisons.
    return (physicalAddress >= 0x10000000U && physicalAddress < 0x1000F600U) ||
           (physicalAddress >= kIopRamAliasStart && physicalAddress < kIopRamAliasEnd) ||
           (physicalAddress >= kIopHardwarePage3Start &&
            physicalAddress < kIopHardwarePage3End) ||
           (physicalAddress >= kGsRegisterPage0Start &&
            physicalAddress < kGsPrivilegedPage1End);
}

bool EeMemoryBus::isIopMemoryAlias(std::uint32_t physicalAddress) noexcept {
    return physicalAddress >= kIopRamAliasStart &&
           physicalAddress < kIopRamAliasEnd;
}

bool EeMemoryBus::readIopMemoryAlias(std::uint32_t physicalAddress,
                                     std::uint8_t width,
                                     std::uint64_t& value) const noexcept {
    if (!isIopMemoryAlias(physicalAddress) ||
        width == 0U || width > 8U ||
        static_cast<std::uint64_t>(physicalAddress) + width > kIopRamAliasEnd) {
        return false;
    }
    const std::uint32_t offset =
        (physicalAddress - kIopRamAliasStart) & kIopRamPhysicalMask;
    switch (width) {
    case 1U: {
        std::uint8_t result = 0U;
        if (!iopMemory_.read8(offset, result)) return false;
        value = result;
        return true;
    }
    case 2U: {
        std::uint16_t result = 0U;
        if (!iopMemory_.read16(offset, result)) return false;
        value = result;
        return true;
    }
    case 4U: {
        std::uint32_t result = 0U;
        if (!iopMemory_.read32(offset, result)) return false;
        value = result;
        return true;
    }
    case 8U:
        return iopMemory_.read64(offset, value);
    default:
        return false;
    }
}

bool EeMemoryBus::writeIopMemoryAlias(std::uint32_t physicalAddress,
                                      std::uint8_t width,
                                      std::uint64_t value) noexcept {
    if (!isIopMemoryAlias(physicalAddress) ||
        width == 0U || width > 8U ||
        static_cast<std::uint64_t>(physicalAddress) + width > kIopRamAliasEnd) {
        return false;
    }
    const std::uint32_t offset =
        (physicalAddress - kIopRamAliasStart) & kIopRamPhysicalMask;
    switch (width) {
    case 1U:
        return iopMemory_.write8(offset, static_cast<std::uint8_t>(value));
    case 2U:
        return iopMemory_.write16(offset, static_cast<std::uint16_t>(value));
    case 4U:
        return iopMemory_.write32(offset, static_cast<std::uint32_t>(value));
    case 8U:
        return iopMemory_.write64(offset, value);
    default:
        return false;
    }
}

bool EeMemoryBus::readGsRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if (width == 0U || width > 8U) {
        return false;
    }

    const bool page0 = physicalAddress >= kGsRegisterPage0Start &&
                       physicalAddress < kGsRegisterPage0End;
    const bool page1 = physicalAddress >= kGsPrivilegedPage1Start &&
                       physicalAddress < kGsPrivilegedPage1End;
    if (!page0 && !page1) {
        return false;
    }

    const std::uint32_t pageEnd = page0 ? kGsRegisterPage0End : kGsPrivilegedPage1End;
    if (width > pageEnd - physicalAddress) {
        return false;
    }

    if (page1) {
        const std::uint32_t offset = physicalAddress - kGsPrivilegedPage1Start;
        if ((offset & ~0x0FU) == 0x80U) {
            // SIGLBLID is directly readable. Other privileged-page reads
            // follow the established CSR mirror behavior.
            value = 0U;
            for (std::uint8_t byte = 0U; byte < width; ++byte) {
                value |= static_cast<std::uint64_t>(gsPrivilegedPage1_[offset + byte]) <<
                         (static_cast<std::uint32_t>(byte) * 8U);
            }
            return true;
        }
    }

    // The current EE bus model follows the GS's CSR readback behavior for
    // ordinary 32/64-bit page reads. Raw storage inspection is provided by
    // the aligned 128-bit page transfer path used by the diagnostic tests.
    const std::uint32_t offset = physicalAddress - (page0
        ? kGsRegisterPage0Start : kGsPrivilegedPage1Start);
    const std::uint32_t csrLane =
        (offset & 0x0FU) & ~(static_cast<std::uint32_t>(width) - 1U);
    value = csrLane < 8U ? (gsCsrStatus_ >> (csrLane * 8U)) : 0U;
    if (width < 8U) {
        value &= (1ULL << (static_cast<std::uint32_t>(width) * 8U)) - 1ULL;
    }
    return true;
}

bool EeMemoryBus::readGsRegister128(
    std::uint32_t physicalAddress,
    std::uint64_t& low,
    std::uint64_t& high) const noexcept {
    const bool page0 = physicalAddress >= kGsRegisterPage0Start &&
                       physicalAddress <= kGsRegisterPage0End - 16U;
    const bool page1 = physicalAddress >= kGsPrivilegedPage1Start &&
                       physicalAddress <= kGsPrivilegedPage1End - 16U;
    if (!page0 && !page1) {
        return false;
    }

    const auto* bytes = page0
        ? gsRegisterPage0_.data() + (physicalAddress - kGsRegisterPage0Start)
        : gsPrivilegedPage1_.data() + (physicalAddress - kGsPrivilegedPage1Start);

    std::uint64_t lowValue = 0U;
    std::uint64_t highValue = 0U;
    for (std::uint32_t byte = 0U; byte < 8U; ++byte) {
        lowValue |= static_cast<std::uint64_t>(bytes[byte]) << (byte * 8U);
        highValue |= static_cast<std::uint64_t>(bytes[byte + 8U]) << (byte * 8U);
    }

    if (page1) {
        const std::uint32_t offset = physicalAddress - kGsPrivilegedPage1Start;
        if (offset == kGsCsrOffset) {
            lowValue = gsCsrStatus_;
            highValue = 0U;
        } else if (offset == kGsImrOffset) {
            lowValue = gsImr_;
            highValue = 0U;
        }
    }

    low = lowValue;
    high = highValue;
    return true;
}

bool EeMemoryBus::writeGsRegister128(
    std::uint32_t physicalAddress,
    std::uint64_t low,
    std::uint64_t high) noexcept {
    const bool page0 = physicalAddress >= kGsRegisterPage0Start &&
                       physicalAddress <= kGsRegisterPage0End - 16U;
    const bool page1 = physicalAddress >= kGsPrivilegedPage1Start &&
                       physicalAddress <= kGsPrivilegedPage1End - 16U;
    if (!page0 && !page1) {
        return false;
    }

    if (page1) {
        const std::uint32_t offset = physicalAddress - kGsPrivilegedPage1Start;
        // PCSX2's GS page-1 128-bit handler intercepts CSR and IMR only.
        if (offset == kGsCsrOffset) {
            writeGsCsr(static_cast<std::uint32_t>(low));
            return true;
        }
        if (offset == kGsImrOffset) {
            writeGsImr(static_cast<std::uint32_t>(low));
            return true;
        }
    }

    auto* bytes = page0
        ? gsRegisterPage0_.data() + (physicalAddress - kGsRegisterPage0Start)
        : gsPrivilegedPage1_.data() + (physicalAddress - kGsPrivilegedPage1Start);
    for (std::uint32_t byte = 0U; byte < 8U; ++byte) {
        bytes[byte] = static_cast<std::uint8_t>((low >> (byte * 8U)) & 0xFFU);
        bytes[byte + 8U] = static_cast<std::uint8_t>((high >> (byte * 8U)) & 0xFFU);
    }
    if (page0) {
        const std::uint32_t offset = physicalAddress - kGsRegisterPage0Start;
        const std::uint32_t registerIndex = offset >> 4U;
        if (registerIndex <= hardware_data::gs::kRegisterHwreg) {
            applyGsRegisterValue(static_cast<std::uint8_t>(registerIndex), low);
        }
    }
    return true;
}

void EeMemoryBus::resetGsRegisters() noexcept {
    gsRegisterPage0_.fill(0U);
    gsPrivilegedPage1_.fill(0U);
    gsClut_.reset();
    gsTextureRegisters_.fill(0U);
    gsTexclutRegister_ = 0U;
    gsCsrStatus_ = kGsCsrResetReadback;
    gsImr_ = hardware_data::gs::kImrResetValue;
    gsTransferSourceBaseBlock_ = 0U;
    gsTransferSourceBufferWidth_ = 0U;
    gsTransferSourcePixelStorageMode_ = 0U;
    gsTransferSourceX_ = 0U;
    gsTransferSourceY_ = 0U;
    gsTransferBaseBlock_ = 0U;
    gsTransferBufferWidth_ = 0U;
    gsTransferPixelStorageMode_ = 0U;
    gsTransferDestinationX_ = 0U;
    gsTransferDestinationY_ = 0U;
    gsTransferPixelOrder_ = 0U;
    gsTransferWidth_ = 0U;
    gsTransferHeight_ = 0U;
    gsTransferDirection_ = 3U;
    gsTransferPartial24Pixel_ = 0U;
    gsTransferPartial24Bytes_ = 0U;
    gsTransferPixelsTotal_ = 0U;
    gsTransferPixelsWritten_ = 0U;
    gsTransferPixelsRead_ = 0U;
    gsTransferReadCurrentPixel_ = 0U;
    gsTransferReadPixelBitOffset_ = 0U;
    gsHostToLocalTransferActive_ = false;
    gsLocalToHostTransferActive_ = false;
    clearVif1ReverseFifo();
    gif_.setBusDirectionToEe(false);
}

void EeMemoryBus::writeGsCsr(std::uint32_t value) noexcept {
    if ((value & hardware_data::gs::kCsrResetMask) != 0U) {
        resetGsRegisters();
        return;
    }
    // SIGNAL, FINISH, HSINT, VSINT and EDWINT are write-one-to-clear.
    gsCsrStatus_ &= ~static_cast<std::uint64_t>(
        value & hardware_data::gs::kCsrWriteOneToClearMask);
    refreshGsInterrupt();
}

void EeMemoryBus::writeGsImr(std::uint32_t value) noexcept {
    gsImr_ = (value & hardware_data::gs::kImrWritableMask) |
             hardware_data::gs::kImrUndefinedOneMask;
    // Unmasking an already pending GS event must assert the INTC source.
    refreshGsInterrupt();
}

void EeMemoryBus::refreshGsInterrupt() noexcept {
    constexpr std::uint32_t kGsEventMask =
        hardware_data::gs::kCsrWriteOneToClearMask;
    constexpr std::uint32_t kGsInterruptSource =
        hardware_data::ee::kIntcIrqSources[0].value;
    const std::uint32_t pendingEvents =
        static_cast<std::uint32_t>(gsCsrStatus_) & kGsEventMask;
    const std::uint32_t maskedEvents =
        (gsImr_ & hardware_data::gs::kImrWritableMask) >> 8U;
    if ((pendingEvents & ~maskedEvents & kGsEventMask) != 0U) {
        intc_.raise(static_cast<std::uint8_t>(kGsInterruptSource));
    }
}

bool EeMemoryBus::writeGsRegister(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    if (width == 0U || width > 8U) {
        return false;
    }

    const bool page0 = physicalAddress >= kGsRegisterPage0Start &&
                       physicalAddress < kGsRegisterPage0End;
    const bool page1 = physicalAddress >= kGsPrivilegedPage1Start &&
                       physicalAddress < kGsPrivilegedPage1End;
    if (!page0 && !page1) {
        return false;
    }

    const std::uint32_t pageEnd = page0 ? kGsRegisterPage0End : kGsPrivilegedPage1End;
    if (width > pageEnd - physicalAddress) {
        return false;
    }

    if (page0) {
        const std::uint32_t offset = physicalAddress - kGsRegisterPage0Start;
        for (std::uint8_t byte = 0U; byte < width; ++byte) {
            gsRegisterPage0_[offset + byte] = static_cast<std::uint8_t>(
                (value >> (static_cast<std::uint32_t>(byte) * 8U)) & 0xFFU);
        }
        if ((offset & 0x0FU) < 8U) {
            const std::uint32_t registerBase = offset & ~0x0FU;
            const std::uint32_t registerIndex = registerBase >> 4U;
            if (registerIndex <= hardware_data::gs::kRegisterHwreg) {
                std::uint64_t registerValue = 0U;
                for (std::uint32_t byte = 0U; byte < 8U; ++byte) {
                    registerValue |=
                        static_cast<std::uint64_t>(gsRegisterPage0_[registerBase + byte]) <<
                        (byte * 8U);
                }
                applyGsRegisterValue(
                    static_cast<std::uint8_t>(registerIndex), registerValue);
            }
        }
        return true;
    }

    const std::uint32_t offset = physicalAddress - kGsPrivilegedPage1Start;
    // BUSDIR is a side-effecting 64-bit write in the PCSX2 GS page-1 handler.
    if (offset == kGsBusDirOffset && width == 8U) {
        const bool directionToEe = (value & 1U) != 0U;
        gif_.setBusDirectionToEe(directionToEe);
        if (!directionToEe) {
            gsLocalToHostTransferActive_ = false;
            clearVif1ReverseFifo();
        }
        for (std::uint8_t byte = 0U; byte < width; ++byte) {
            gsPrivilegedPage1_[offset + byte] = static_cast<std::uint8_t>(
                (value >> (static_cast<std::uint32_t>(byte) * 8U)) & 0xFFU);
        }
        return true;
    }

    // Match the CSR access widths/lanes intercepted by the PCSX2 GS handlers.
    if (offset <= 3U && width == 1U) {
        writeGsCsr(static_cast<std::uint32_t>(value) << (offset * 8U));
        return true;
    }
    if ((offset == 0U || offset == 2U) && width == 2U) {
        writeGsCsr(static_cast<std::uint32_t>(value) << (offset * 8U));
        return true;
    }
    if (offset == 0U && (width == 4U || width == 8U)) {
        writeGsCsr(static_cast<std::uint32_t>(value));
        return true;
    }
    if (offset == 0x10U && (width == 2U || width == 4U || width == 8U)) {
        writeGsImr(static_cast<std::uint32_t>(value));
        return true;
    }

    for (std::uint8_t byte = 0U; byte < width; ++byte) {
        gsPrivilegedPage1_[offset + byte] = static_cast<std::uint8_t>(
            (value >> (static_cast<std::uint32_t>(byte) * 8U)) & 0xFFU);
    }
    return true;
}

void EeMemoryBus::dispatchGifAdWrite(
    void* context,
    std::uint8_t gsRegister,
    std::uint64_t value) noexcept {
    if (context != nullptr) {
        static_cast<EeMemoryBus*>(context)->applyGifAdWrite(gsRegister, value);
    }
}

void EeMemoryBus::dispatchGifImageWrite(
    void* context,
    std::uint64_t low,
    std::uint64_t high) noexcept {
    if (context != nullptr) {
        static_cast<EeMemoryBus*>(context)->applyGifImageWrite(low, high);
    }
}

void EeMemoryBus::advanceCycles(std::uint32_t cycles) noexcept {
    constexpr std::uint32_t kTimerInterruptFlags = (1U << 10U) | (1U << 11U);
    std::uint32_t previousTimerFlags[4]{};
    for (std::uint8_t timer = 0U; timer < 4U; ++timer) {
        previousTimerFlags[timer] = timers_.mode(timer) & kTimerInterruptFlags;
    }

    timers_.advanceCycles(cycles);

    // Root-counter mode flags stay latched until software clears them. Raise
    // INTC only on the 0->1 transition, not on every later EE cycle batch.
    for (std::uint8_t timer = 0U; timer < 4U; ++timer) {
        const std::uint32_t currentFlags =
            timers_.mode(timer) & kTimerInterruptFlags;
        const std::uint32_t newlyRaisedFlags =
            currentFlags & ~previousTimerFlags[timer];
        if (newlyRaisedFlags != 0U) {
            intc_.raise(static_cast<std::uint8_t>(9U + timer));
        }
    }
    serviceDmac();
}

void EeMemoryBus::advanceIopCycles(std::uint64_t cycles) noexcept {
    // Both endpoints advance at the same IOP clock boundary. D7 is serviced
    // first, then IOP DMA2/DMA9/DMA10 and timers, so the shared FIFO sees one
    // deterministic ordering per 8:1 clock-domain tick.
    for (std::uint64_t cycle = 0U; cycle < cycles; ++cycle) {
        dmac_.serviceSif2(this,
                          &EeMemoryBus::readDmaQword,
                          &EeMemoryBus::writeDmaQword,
                          &EeMemoryBus::readSif2FifoQword,
                          &EeMemoryBus::writeSif2FifoQword,
                          1U);
        if (dmac_.sif2TransferActive()) {
            iopBus_.sif().setControlBits(IopSif::kControlSif2EeBusyMask);
        } else {
            iopBus_.sif().clearControlBits(IopSif::kControlSif2EeBusyMask);
        }
        iopBus_.advanceIopCycles(1U);
    }
}

std::uint32_t EeMemoryBus::pendingCpuInterruptMask() const noexcept {
    constexpr std::uint32_t kIntcCpuInterrupt = 1U << 10U;
    constexpr std::uint32_t kDmacCpuInterrupt = 1U << 11U;
    std::uint32_t pending = 0U;
    if (intc_.interruptPending()) {
        pending |= kIntcCpuInterrupt;
    }
    if (dmac_.interruptPending()) {
        pending |= kDmacCpuInterrupt;
    }
    return pending;
}

bool EeMemoryBus::readDmaQword(
    void* context,
    std::uint32_t physicalAddress,
    std::uint64_t& low,
    std::uint64_t& high) noexcept {
    constexpr std::uint32_t kScratchpadFlag =
        hardware_data::ee::kDmaTagFields[5].mask;
    constexpr std::uint32_t kScratchpadOffsetMask =
        static_cast<std::uint32_t>(EeMemory::kScratchpadSize) - 16U;

    if (context == nullptr || (physicalAddress & 0x0FU) != 0U) {
        return false;
    }
    auto& bus = *static_cast<EeMemoryBus*>(context);

    if ((physicalAddress & kScratchpadFlag) != 0U) {
        const std::uint32_t scratchpadAddress =
            EeMemory::kScratchpadBase + (physicalAddress & kScratchpadOffsetMask);
        return bus.memory_.read64(scratchpadAddress, low) &&
               bus.memory_.read64(scratchpadAddress + 8U, high);
    }

    const std::uint32_t ramAddress =
        physicalAddress & hardware_data::ee::kDmaPhysicalAddressMask;
    if (ramAddress > EeMemory::kMainRamSize - 16U) {
        return false;
    }
    return bus.memory_.read64(ramAddress, low) &&
           bus.memory_.read64(ramAddress + 8U, high);
}

bool EeMemoryBus::hasVif1FifoQword(void* context) noexcept {
    if (context == nullptr) {
        return false;
    }
    auto& bus = *static_cast<EeMemoryBus*>(context);
    if ((bus.vif1Registers_[0U] & kVif1StatusFdrMask) == 0U) {
        return false;
    }
    bus.refillVif1ReverseFifo();
    return bus.vif1ReverseFifoCount_ != 0U;
}

bool EeMemoryBus::readVif1FifoQword(
    void* context,
    std::uint64_t& low,
    std::uint64_t& high) noexcept {
    if (context == nullptr) {
        return false;
    }
    auto& bus = *static_cast<EeMemoryBus*>(context);
    if ((bus.vif1Registers_[0U] & kVif1StatusFdrMask) == 0U) {
        return false;
    }
    bus.refillVif1ReverseFifo();
    return bus.popVif1ReverseFifoQword(low, high);
}

bool EeMemoryBus::writeDmaQword(
    void* context,
    std::uint32_t physicalAddress,
    std::uint64_t low,
    std::uint64_t high) noexcept {
    if (context == nullptr ||
        (physicalAddress & hardware_data::ee::kDmaQwordAlignmentMask) != 0U) {
        return false;
    }
    auto& bus = *static_cast<EeMemoryBus*>(context);
    constexpr std::uint32_t kScratchpadFlag = hardware_data::ee::kDmaTagFields[5].mask;
    constexpr std::uint32_t kScratchpadOffsetMask =
        static_cast<std::uint32_t>(EeMemory::kScratchpadSize) - 16U;
    if ((physicalAddress & kScratchpadFlag) != 0U) {
        const std::uint32_t address = EeMemory::kScratchpadBase +
            (physicalAddress & kScratchpadOffsetMask);
        return bus.memory_.write64(address, low) &&
               bus.memory_.write64(address + 8U, high);
    }
    const std::uint32_t address =
        physicalAddress & hardware_data::ee::kDmaPhysicalAddressMask;
    if (address > EeMemory::kMainRamSize - 16U) {
        return false;
    }
    return bus.memory_.write64(address, low) &&
           bus.memory_.write64(address + 8U, high);
}



bool EeMemoryBus::hasSif0FifoQword(void* context) noexcept {
    if (context == nullptr) return false;
    const auto& bus = *static_cast<EeMemoryBus*>(context);
    return bus.iopBus_.sif().sif0WordsAvailable() >= 4U;
}

bool EeMemoryBus::readSif0FifoQword(
    void* context, std::uint64_t& low, std::uint64_t& high) noexcept {
    if (context == nullptr) return false;
    auto& bus = *static_cast<EeMemoryBus*>(context);
    IopSif& sif = bus.iopBus_.sif();
    if (sif.sif0WordsAvailable() < 4U) return false;
    std::uint32_t words[4]{};
    if (sif.popSif0ForEe(words, 4U) != 4U) return false;
    low = static_cast<std::uint64_t>(words[0]) |
          (static_cast<std::uint64_t>(words[1]) << 32U);
    high = static_cast<std::uint64_t>(words[2]) |
           (static_cast<std::uint64_t>(words[3]) << 32U);
    return true;
}

std::size_t EeMemoryBus::getSif1FifoFreeQwords(void* context) noexcept {
    if (context == nullptr) {
        return 0U;
    }
    const auto& bus = *static_cast<const EeMemoryBus*>(context);
    return bus.iopBus_.sif().sif1WordsFree() / 4U;
}

bool EeMemoryBus::writeSif1FifoQword(
    void* context,
    std::uint64_t low,
    std::uint64_t high) noexcept {
    if (context == nullptr) {
        return false;
    }
    auto& bus = *static_cast<EeMemoryBus*>(context);
    IopSif& sif = bus.iopBus_.sif();
    // A DMA quadword is indivisible at this boundary. Check capacity before
    // writing, otherwise a 1-3 word partial enqueue would duplicate data when
    // the DMAC retries the same source quadword after backpressure.
    if (sif.sif1WordsFree() < 4U) {
        return false;
    }
    const std::uint32_t words[4] = {
        static_cast<std::uint32_t>(low),
        static_cast<std::uint32_t>(low >> 32U),
        static_cast<std::uint32_t>(high),
        static_cast<std::uint32_t>(high >> 32U)
    };
    return sif.pushSif1FromEe(words, 4U) == 4U;
}

bool EeMemoryBus::readSif2FifoQword(
    void* context, std::uint64_t& low, std::uint64_t& high) noexcept {
    if (context == nullptr) return false;
    auto& sif = static_cast<EeMemoryBus*>(context)->iopBus_.sif();
    if (sif.sif2WordsAvailable() < 4U) return false;
    std::uint32_t words[4]{};
    if (sif.popSif2ForEe(words, 4U) != 4U) return false;
    low = static_cast<std::uint64_t>(words[0]) |
          (static_cast<std::uint64_t>(words[1]) << 32U);
    high = static_cast<std::uint64_t>(words[2]) |
           (static_cast<std::uint64_t>(words[3]) << 32U);
    return true;
}

bool EeMemoryBus::writeSif2FifoQword(
    void* context, std::uint64_t low, std::uint64_t high) noexcept {
    if (context == nullptr) return false;
    auto& sif = static_cast<EeMemoryBus*>(context)->iopBus_.sif();
    if (sif.sif2WordsFree() < 4U) return false;
    const std::uint32_t words[4] = {
        static_cast<std::uint32_t>(low),
        static_cast<std::uint32_t>(low >> 32U),
        static_cast<std::uint32_t>(high),
        static_cast<std::uint32_t>(high >> 32U)
    };
    return sif.pushSif2FromEe(words, 4U) == 4U;
}

bool EeMemoryBus::writeGifPath3Qword(
    void* context,
    std::uint64_t low,
    std::uint64_t high) noexcept {
    if (context == nullptr) {
        return false;
    }
    auto& bus = *static_cast<EeMemoryBus*>(context);
    return bus.gif_.writePath3Qword(
        low, high, &bus, &EeMemoryBus::dispatchGifAdWrite,
        &EeMemoryBus::dispatchGifImageWrite);
}

void EeMemoryBus::serviceDmac() noexcept {
    refillVif1ReverseFifo();
    dmac_.service(
        this,
        &EeMemoryBus::readDmaQword,
        &EeMemoryBus::writeGifPath3Qword);
    dmac_.serviceVif1Readback(
        this,
        &EeMemoryBus::hasVif1FifoQword,
        &EeMemoryBus::readVif1FifoQword,
        &EeMemoryBus::writeDmaQword);
    dmac_.serviceSif0(
        this,
        &EeMemoryBus::hasSif0FifoQword,
        &EeMemoryBus::readSif0FifoQword,
        &EeMemoryBus::writeDmaQword);
    dmac_.serviceSif1(
        this,
        &EeMemoryBus::readDmaQword,
        &EeMemoryBus::writeSif1FifoQword,
        &EeMemoryBus::getSif1FifoFreeQwords);
    dmac_.serviceScratchpad(
        this,
        &EeMemoryBus::readDmaQword,
        &EeMemoryBus::writeDmaQword);
}

void EeMemoryBus::applyGifAdWrite(
    std::uint8_t gsRegister,
    std::uint64_t value) noexcept {
    if (gsRegister <= hardware_data::gs::kRegisterHwreg) {
        applyGsRegisterValue(gsRegister, value);
        return;
    }

    if (gsRegister == hardware_data::gs::kAdRegisterSignal) { // SIGNAL
        const std::uint32_t signalId = static_cast<std::uint32_t>(value);
        for (std::uint32_t byte = 0U; byte < 4U; ++byte) {
            gsPrivilegedPage1_[0x80U + byte] = static_cast<std::uint8_t>(
                (signalId >> (byte * 8U)) & 0xFFU);
        }
        gsCsrStatus_ |= 1U << 0U;
    } else if (gsRegister == hardware_data::gs::kAdRegisterFinish) { // FINISH
        gsCsrStatus_ |= 1U << 1U;
    } else if (gsRegister == hardware_data::gs::kAdRegisterLabel) { // LABEL
        const std::uint32_t label = static_cast<std::uint32_t>(value);
        for (std::uint32_t byte = 0U; byte < 4U; ++byte) {
            gsPrivilegedPage1_[0x84U + byte] = static_cast<std::uint8_t>(
                (label >> (byte * 8U)) & 0xFFU);
        }
    }

    // SIGNAL/FINISH are observable immediately in this diagnostic GS model.
    // The GS IMR mask gates the source before it is latched by the INTC.
    refreshGsInterrupt();
}

void EeMemoryBus::applyGsRegisterValue(
    std::uint8_t gsRegister,
    std::uint64_t value) noexcept {
    if (gsRegister > hardware_data::gs::kRegisterHwreg) {
        return;
    }

    const std::uint32_t offset = static_cast<std::uint32_t>(gsRegister) * 0x10U;
    for (std::uint32_t byte = 0U; byte < 8U; ++byte) {
        gsRegisterPage0_[offset + byte] = static_cast<std::uint8_t>(
            (value >> (byte * 8U)) & 0xFFU);
    }

    switch (gsRegister) {
    case hardware_data::gs::kRegisterTex0_1:
        gsTextureRegisters_[0] = value;
        (void)gsClut_.load(
            gsLocalMemory_, gsTextureRegisters_[0], gsTexclutRegister_);
        break;
    case hardware_data::gs::kRegisterTex0_2:
        gsTextureRegisters_[1] = value;
        (void)gsClut_.load(
            gsLocalMemory_, gsTextureRegisters_[1], gsTexclutRegister_);
        break;
    case hardware_data::gs::kRegisterTex2_1:
        gsTextureRegisters_[0] =
            (gsTextureRegisters_[0] & ~hardware_data::gs::kTex2RegisterUpdateMask) |
            (value & hardware_data::gs::kTex2RegisterUpdateMask);
        (void)gsClut_.load(
            gsLocalMemory_, gsTextureRegisters_[0], gsTexclutRegister_);
        break;
    case hardware_data::gs::kRegisterTex2_2:
        gsTextureRegisters_[1] =
            (gsTextureRegisters_[1] & ~hardware_data::gs::kTex2RegisterUpdateMask) |
            (value & hardware_data::gs::kTex2RegisterUpdateMask);
        (void)gsClut_.load(
            gsLocalMemory_, gsTextureRegisters_[1], gsTexclutRegister_);
        break;
    case hardware_data::gs::kRegisterTexclut:
        gsTexclutRegister_ = value;
        break;
    case hardware_data::gs::kRegisterBitbltbuf:
        gsTransferSourceBaseBlock_ =
            static_cast<std::uint32_t>(value & 0x3FFFU);
        gsTransferSourceBufferWidth_ =
            static_cast<std::uint32_t>((value >> 16U) & 0x3FU);
        gsTransferSourcePixelStorageMode_ =
            static_cast<std::uint32_t>((value >> 24U) & 0x3FU);
        gsTransferBaseBlock_ =
            static_cast<std::uint32_t>((value >> 32U) & 0x3FFFU);
        gsTransferBufferWidth_ =
            static_cast<std::uint32_t>((value >> 48U) & 0x3FU);
        gsTransferPixelStorageMode_ =
            static_cast<std::uint32_t>((value >> 56U) & 0x3FU);
        break;
    case hardware_data::gs::kRegisterTrxpos:
        gsTransferSourceX_ = static_cast<std::uint32_t>(value & 0x7FFU);
        gsTransferSourceY_ =
            static_cast<std::uint32_t>((value >> 16U) & 0x7FFU);
        gsTransferDestinationX_ =
            static_cast<std::uint32_t>((value >> 32U) & 0x7FFU);
        gsTransferDestinationY_ =
            static_cast<std::uint32_t>((value >> 48U) & 0x7FFU);
        gsTransferPixelOrder_ =
            static_cast<std::uint32_t>((value >> 59U) & 0x03U);
        break;
    case hardware_data::gs::kRegisterTrxreg:
        gsTransferWidth_ = static_cast<std::uint32_t>(value & 0x0FFFU);
        gsTransferHeight_ =
            static_cast<std::uint32_t>((value >> 32U) & 0x0FFFU);
        break;
    case hardware_data::gs::kRegisterTrxdir: {
        clearVif1ReverseFifo();
        gsTransferDirection_ = static_cast<std::uint32_t>(value & 0x03U);
        gsTransferPixelsWritten_ = 0U;
        gsTransferPixelsRead_ = 0U;
        gsTransferReadCurrentPixel_ = 0U;
        gsTransferReadPixelBitOffset_ = 0U;
        gsTransferPartial24Pixel_ = 0U;
        gsTransferPartial24Bytes_ = 0U;
        gsHostToLocalTransferActive_ = false;
        gsLocalToHostTransferActive_ = false;
        gsTransferPixelsTotal_ =
            static_cast<std::uint64_t>(gsTransferWidth_) * gsTransferHeight_;
        bool validTransferGeometry = false;
        switch (gsTransferPixelStorageMode_) {
        case hardware_data::gs::kPsmct32:
            validTransferGeometry = (gsTransferWidth_ & 1U) == 0U;
            break;
        case hardware_data::gs::kPsmct24:
            validTransferGeometry = (gsTransferWidth_ & 7U) == 0U;
            break;
        case hardware_data::gs::kPsmct16:
        case hardware_data::gs::kPsmct16s:
            validTransferGeometry = (gsTransferWidth_ & 3U) == 0U;
            break;
        case hardware_data::gs::kPsmt8:
        case hardware_data::gs::kPsmt8h:
            validTransferGeometry =
                gsTransferBufferWidth_ >= 2U &&
                (gsTransferBufferWidth_ & 1U) == 0U &&
                (gsTransferDestinationX_ & 1U) == 0U &&
                (gsTransferWidth_ & 7U) == 0U;
            break;
        case hardware_data::gs::kPsmt4:
        case hardware_data::gs::kPsmt4hl:
        case hardware_data::gs::kPsmt4hh:
            validTransferGeometry =
                gsTransferBufferWidth_ >= 2U &&
                (gsTransferBufferWidth_ & 1U) == 0U &&
                (gsTransferDestinationX_ & 3U) == 0U &&
                (gsTransferWidth_ & 7U) == 0U;
            break;
        default:
            break;
        }
        gsHostToLocalTransferActive_ =
            gsTransferDirection_ == 0U && validTransferGeometry &&
            gsTransferBufferWidth_ != 0U &&
            gsTransferWidth_ != 0U && gsTransferHeight_ != 0U &&
            gsTransferPixelOrder_ == 0U;
        if (gsTransferDirection_ == 1U &&
            gsTransferSourceBufferWidth_ != 0U &&
            gsTransferWidth_ != 0U && gsTransferHeight_ != 0U) {
            switch (gsTransferSourcePixelStorageMode_) {
            case hardware_data::gs::kPsmct32:
            case hardware_data::gs::kPsmct24:
            case hardware_data::gs::kPsmct16:
            case hardware_data::gs::kPsmct16s:
                gsLocalToHostTransferActive_ = true;
                break;
            case hardware_data::gs::kPsmt8:
            case hardware_data::gs::kPsmt8h:
            case hardware_data::gs::kPsmt4:
            case hardware_data::gs::kPsmt4hl:
            case hardware_data::gs::kPsmt4hh:
                gsLocalToHostTransferActive_ =
                    gsTransferSourceBufferWidth_ >= 2U &&
                    (gsTransferSourceBufferWidth_ & 1U) == 0U;
                break;
            default:
                break;
            }
        }
        if (gsTransferDirection_ == 2U) {
            gsHostToLocalTransferActive_ = false;
            gsLocalToHostTransferActive_ = false;
            (void)performGsLocalToLocalTransfer();
        }
        break;
    }
    case hardware_data::gs::kRegisterHwreg:
        // HWREG is a 64-bit host-to-local data port, not a normal state register.
        applyGsTransferWord64(value);
        break;
    default:
        break;
    }
}

bool EeMemoryBus::performGsLocalToLocalTransfer() noexcept {
    if (gsTransferSourcePixelStorageMode_ != gsTransferPixelStorageMode_ ||
        gsTransferSourceBufferWidth_ == 0U ||
        gsTransferBufferWidth_ == 0U ||
        gsTransferWidth_ == 0U || gsTransferHeight_ == 0U ||
        gsTransferPixelOrder_ > 3U) {
        return false;
    }

    // This first local-copy path deliberately supports same-format copies.
    // Cross-format conversion, format-dependent masking, and depth conversion
    // remain separate work; rejecting them avoids silently corrupting VRAM.
    const std::uint32_t psm = gsTransferPixelStorageMode_;
    switch (psm) {
    case hardware_data::gs::kPsmct32:
    case hardware_data::gs::kPsmct24:
    case hardware_data::gs::kPsmct16:
    case hardware_data::gs::kPsmct16s:
        break;
    case hardware_data::gs::kPsmt8:
    case hardware_data::gs::kPsmt8h:
    case hardware_data::gs::kPsmt4:
    case hardware_data::gs::kPsmt4hl:
    case hardware_data::gs::kPsmt4hh:
        if (gsTransferSourceBufferWidth_ < 2U ||
            gsTransferBufferWidth_ < 2U ||
            (gsTransferSourceBufferWidth_ & 1U) != 0U ||
            (gsTransferBufferWidth_ & 1U) != 0U) {
            return false;
        }
        break;
    default:
        return false;
    }

    const auto readPixel = [this, psm](
        std::uint32_t x, std::uint32_t y, std::uint32_t& pixel) noexcept {
        switch (psm) {
        case hardware_data::gs::kPsmct32:
            return gsLocalMemory_.readPsmct32Pixel(
                gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                x, y, pixel);
        case hardware_data::gs::kPsmct24:
            return gsLocalMemory_.readPsmct24Pixel(
                gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                x, y, pixel);
        case hardware_data::gs::kPsmct16: {
            std::uint16_t value = 0U;
            if (!gsLocalMemory_.readPsmct16Pixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmct16s: {
            std::uint16_t value = 0U;
            if (!gsLocalMemory_.readPsmct16sPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt8: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt8Pixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt8h: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt8hPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt4: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt4Pixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt4hl: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt4hlPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt4hh: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt4hhPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        default:
            return false;
        }
    };

    const auto writePixel = [this, psm](
        std::uint32_t x, std::uint32_t y, std::uint32_t pixel) noexcept {
        switch (psm) {
        case hardware_data::gs::kPsmct32:
            return gsLocalMemory_.writePsmct32Pixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y, pixel);
        case hardware_data::gs::kPsmct24:
            return gsLocalMemory_.writePsmct24Pixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y, pixel);
        case hardware_data::gs::kPsmct16:
            return gsLocalMemory_.writePsmct16Pixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
                static_cast<std::uint16_t>(pixel));
        case hardware_data::gs::kPsmct16s:
            return gsLocalMemory_.writePsmct16sPixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
                static_cast<std::uint16_t>(pixel));
        case hardware_data::gs::kPsmt8:
            return gsLocalMemory_.writePsmt8Pixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
                static_cast<std::uint8_t>(pixel));
        case hardware_data::gs::kPsmt8h:
            return gsLocalMemory_.writePsmt8hPixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
                static_cast<std::uint8_t>(pixel));
        case hardware_data::gs::kPsmt4:
            return gsLocalMemory_.writePsmt4Pixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
                static_cast<std::uint8_t>(pixel));
        case hardware_data::gs::kPsmt4hl:
            return gsLocalMemory_.writePsmt4hlPixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
                static_cast<std::uint8_t>(pixel));
        case hardware_data::gs::kPsmt4hh:
            return gsLocalMemory_.writePsmt4hhPixel(
                gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
                static_cast<std::uint8_t>(pixel));
        default:
            return false;
        }
    };

    // TRXPOS DIR=00 scans upper-left to lower-right; bit 0 reverses rows
    // and bit 1 reverses columns. Coordinates in TRXPOS remain upper-left
    // rectangle coordinates regardless of scan order.
    const bool reverseRows = (gsTransferPixelOrder_ & 0x01U) != 0U;
    const bool reverseColumns = (gsTransferPixelOrder_ & 0x02U) != 0U;
    for (std::uint32_t row = 0U; row < gsTransferHeight_; ++row) {
        const std::uint32_t rowOffset =
            reverseRows ? gsTransferHeight_ - 1U - row : row;
        const std::uint32_t sourceY =
            (gsTransferSourceY_ + rowOffset) & 0x7FFU;
        const std::uint32_t destinationY =
            (gsTransferDestinationY_ + rowOffset) & 0x7FFU;
        for (std::uint32_t column = 0U; column < gsTransferWidth_; ++column) {
            const std::uint32_t columnOffset =
                reverseColumns ? gsTransferWidth_ - 1U - column : column;
            const std::uint32_t sourceX =
                (gsTransferSourceX_ + columnOffset) & 0x7FFU;
            const std::uint32_t destinationX =
                (gsTransferDestinationX_ + columnOffset) & 0x7FFU;
            std::uint32_t pixel = 0U;
            if (!readPixel(sourceX, sourceY, pixel) ||
                !writePixel(destinationX, destinationY, pixel)) {
                return false;
            }
        }
    }
    return true;
}

void EeMemoryBus::applyGifImageWrite(
    std::uint64_t low,
    std::uint64_t high) noexcept {
    applyGsTransferWord64(low);
    applyGsTransferWord64(high);
}

void EeMemoryBus::applyGsTransferWord64(std::uint64_t value) noexcept {
    if (!gsHostToLocalTransferActive_ || gsTransferDirection_ != 0U) {
        return;
    }

    switch (gsTransferPixelStorageMode_) {
    case hardware_data::gs::kPsmt8:
    case hardware_data::gs::kPsmt8h:
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            applyGsTransferPixel(static_cast<std::uint8_t>(value >> (lane * 8U)));
            if (!gsHostToLocalTransferActive_) {
                break;
            }
        }
        return;

    case hardware_data::gs::kPsmt4:
    case hardware_data::gs::kPsmt4hl:
    case hardware_data::gs::kPsmt4hh:
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            const auto packed = static_cast<std::uint8_t>(value >> (lane * 8U));
            applyGsTransferPixel(packed & 0x0FU);
            if (!gsHostToLocalTransferActive_) {
                break;
            }
            applyGsTransferPixel(packed >> 4U);
            if (!gsHostToLocalTransferActive_) {
                break;
            }
        }
        return;

    case hardware_data::gs::kPsmct16:
    case hardware_data::gs::kPsmct16s:
        for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
            applyGsTransferPixel(static_cast<std::uint16_t>(value >> (lane * 16U)));
            if (!gsHostToLocalTransferActive_) {
                break;
            }
        }
        return;

    case hardware_data::gs::kPsmct24:
        for (std::uint32_t lane = 0U; lane < 8U; ++lane) {
            if (!gsHostToLocalTransferActive_) {
                break;
            }
            const auto byte = static_cast<std::uint8_t>(value >> (lane * 8U));
            gsTransferPartial24Pixel_ |=
                static_cast<std::uint32_t>(byte) <<
                (static_cast<std::uint32_t>(gsTransferPartial24Bytes_) * 8U);
            ++gsTransferPartial24Bytes_;
            if (gsTransferPartial24Bytes_ == 3U) {
                applyGsTransferPixel(gsTransferPartial24Pixel_);
                gsTransferPartial24Pixel_ = 0U;
                gsTransferPartial24Bytes_ = 0U;
            }
        }
        return;

    default:
        for (std::uint32_t lane = 0U; lane < 2U; ++lane) {
            applyGsTransferPixel(
                static_cast<std::uint32_t>(value >> (lane * 32U)));
            if (!gsHostToLocalTransferActive_) {
                break;
            }
        }
        return;
    }
}

void EeMemoryBus::applyGsTransferPixel(std::uint32_t pixel) noexcept {
    if (!gsHostToLocalTransferActive_ ||
        gsTransferPixelsWritten_ >= gsTransferPixelsTotal_) {
        gsHostToLocalTransferActive_ = false;
        return;
    }

    const std::uint32_t row =
        static_cast<std::uint32_t>(gsTransferPixelsWritten_ / gsTransferWidth_);
    const std::uint32_t column =
        static_cast<std::uint32_t>(gsTransferPixelsWritten_ % gsTransferWidth_);
    const std::uint32_t x = (gsTransferDestinationX_ + column) & 0x7FFU;
    const std::uint32_t y = (gsTransferDestinationY_ + row) & 0x7FFU;

    bool stored = false;
    switch (gsTransferPixelStorageMode_) {
    case hardware_data::gs::kPsmt8:
        stored = gsLocalMemory_.writePsmt8Pixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
            static_cast<std::uint8_t>(pixel));
        break;
    case hardware_data::gs::kPsmt8h:
        stored = gsLocalMemory_.writePsmt8hPixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
            static_cast<std::uint8_t>(pixel));
        break;
    case hardware_data::gs::kPsmt4hl:
        stored = gsLocalMemory_.writePsmt4hlPixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
            static_cast<std::uint8_t>(pixel));
        break;
    case hardware_data::gs::kPsmt4hh:
        stored = gsLocalMemory_.writePsmt4hhPixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
            static_cast<std::uint8_t>(pixel));
        break;
    case hardware_data::gs::kPsmt4:
        stored = gsLocalMemory_.writePsmt4Pixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
            static_cast<std::uint8_t>(pixel));
        break;
    case hardware_data::gs::kPsmct16:
        stored = gsLocalMemory_.writePsmct16Pixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
            static_cast<std::uint16_t>(pixel));
        break;
    case hardware_data::gs::kPsmct16s:
        stored = gsLocalMemory_.writePsmct16sPixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y,
            static_cast<std::uint16_t>(pixel));
        break;
    case hardware_data::gs::kPsmct24:
        stored = gsLocalMemory_.writePsmct24Pixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y, pixel);
        break;
    default:
        stored = gsLocalMemory_.writePsmct32Pixel(
            gsTransferBaseBlock_, gsTransferBufferWidth_, x, y, pixel);
        break;
    }
    if (!stored) {
        gsHostToLocalTransferActive_ = false;
        return;
    }

    ++gsTransferPixelsWritten_;
    if (gsTransferPixelsWritten_ >= gsTransferPixelsTotal_) {
        gsHostToLocalTransferActive_ = false;
    }
}

bool EeMemoryBus::readGsLocalMemoryPsmct32(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t& pixel) const noexcept {
    return gsLocalMemory_.readPsmct32Pixel(
        basePointer, bufferWidthPages, x, y, pixel);
}

bool EeMemoryBus::readGsLocalMemoryPsmct16(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t& pixel) const noexcept {
    return gsLocalMemory_.readPsmct16Pixel(
        basePointer, bufferWidthPages, x, y, pixel);
}

bool EeMemoryBus::readGsLocalMemoryPsmct24(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t& pixel) const noexcept {
    return gsLocalMemory_.readPsmct24Pixel(
        basePointer, bufferWidthPages, x, y, pixel);
}

bool EeMemoryBus::readGsLocalMemoryPsmt8(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t& index) const noexcept {
    return gsLocalMemory_.readPsmt8Pixel(
        basePointer, bufferWidthUnits64, x, y, index);
}

bool EeMemoryBus::readGsLocalMemoryPsmt4(
    std::uint32_t basePointer,
    std::uint32_t bufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::uint8_t& index) const noexcept {
    return gsLocalMemory_.readPsmt4Pixel(
        basePointer, bufferWidthUnits64, x, y, index);
}

bool EeMemoryBus::readGsClutEntry(
    std::uint32_t index,
    GsClutEntry& entry) const noexcept {
    return gsClut_.readEntry(index, entry);
}

bool EeMemoryBus::readGsIndexedTexel(
    std::uint64_t tex0,
    std::uint32_t textureBasePointer,
    std::uint32_t textureBufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    GsClutEntry& entry) const noexcept {
    return gsClut_.resolveIndexedTexel(
        gsLocalMemory_, tex0, textureBasePointer,
        textureBufferWidthUnits64, x, y, entry);
}

bool EeMemoryBus::readGsIndexedTexelRgba(
    std::uint64_t tex0,
    std::uint32_t textureBasePointer,
    std::uint32_t textureBufferWidthUnits64,
    std::uint32_t x,
    std::uint32_t y,
    std::uint32_t& rgba8888) const noexcept {
    GsClutEntry entry{};
    if (!gsClut_.resolveIndexedTexel(
            gsLocalMemory_, tex0, textureBasePointer,
            textureBufferWidthUnits64, x, y, entry)) {
        return false;
    }

    std::uint64_t texa = 0U;
    const std::uint32_t texaOffset =
        static_cast<std::uint32_t>(hardware_data::gs::kRegisterTexa) * 0x10U;
    for (std::uint32_t byte = 0U; byte < 8U; ++byte) {
        texa |= static_cast<std::uint64_t>(
                    gsRegisterPage0_[texaOffset + byte]) << (byte * 8U);
    }
    return GsClut::expandEntryToRgba(entry, texa, rgba8888);
}

std::uint64_t EeMemoryBus::gsImageTransferPixelsRemaining() const noexcept {
    if (!gsHostToLocalTransferActive_ ||
        gsTransferPixelsWritten_ >= gsTransferPixelsTotal_) {
        return 0U;
    }
    return gsTransferPixelsTotal_ - gsTransferPixelsWritten_;
}

bool EeMemoryBus::readGsLocalToHostQword(
    std::uint64_t& low,
    std::uint64_t& high) noexcept {
    low = 0U;
    high = 0U;
    if (!gsLocalToHostTransferActive_ ||
        gsTransferDirection_ != 1U ||
        !gif_.busDirectionToEe() ||
        gsTransferPixelsRead_ >= gsTransferPixelsTotal_) {
        return false;
    }

    const std::uint32_t psm = gsTransferSourcePixelStorageMode_;
    std::uint32_t bitsPerPixel = 0U;
    switch (psm) {
    case hardware_data::gs::kPsmct32: bitsPerPixel = 32U; break;
    case hardware_data::gs::kPsmct24: bitsPerPixel = 24U; break;
    case hardware_data::gs::kPsmct16:
    case hardware_data::gs::kPsmct16s: bitsPerPixel = 16U; break;
    case hardware_data::gs::kPsmt8:
    case hardware_data::gs::kPsmt8h: bitsPerPixel = 8U; break;
    case hardware_data::gs::kPsmt4:
    case hardware_data::gs::kPsmt4hl:
    case hardware_data::gs::kPsmt4hh: bitsPerPixel = 4U; break;
    default:
        gsLocalToHostTransferActive_ = false;
        return false;
    }

    const auto readSourcePixel = [this, psm](
        std::uint32_t x, std::uint32_t y,
        std::uint32_t& pixel) noexcept {
        switch (psm) {
        case hardware_data::gs::kPsmct32:
            return gsLocalMemory_.readPsmct32Pixel(
                gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                x, y, pixel);
        case hardware_data::gs::kPsmct24:
            return gsLocalMemory_.readPsmct24Pixel(
                gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                x, y, pixel);
        case hardware_data::gs::kPsmct16: {
            std::uint16_t value = 0U;
            if (!gsLocalMemory_.readPsmct16Pixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmct16s: {
            std::uint16_t value = 0U;
            if (!gsLocalMemory_.readPsmct16sPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt8: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt8Pixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt8h: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt8hPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt4: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt4Pixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt4hl: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt4hlPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        case hardware_data::gs::kPsmt4hh: {
            std::uint8_t value = 0U;
            if (!gsLocalMemory_.readPsmt4hhPixel(
                    gsTransferSourceBaseBlock_, gsTransferSourceBufferWidth_,
                    x, y, value)) {
                return false;
            }
            pixel = value;
            return true;
        }
        default:
            return false;
        }
    };

    std::uint32_t outputBitOffset = 0U;
    while (outputBitOffset < 128U &&
           gsTransferPixelsRead_ < gsTransferPixelsTotal_) {
        if (gsTransferReadPixelBitOffset_ == 0U) {
            const std::uint64_t linearPixel = gsTransferPixelsRead_;
            const std::uint32_t x = static_cast<std::uint32_t>(
                (gsTransferSourceX_ + linearPixel % gsTransferWidth_) & 0x7FFU);
            const std::uint32_t y = static_cast<std::uint32_t>(
                (gsTransferSourceY_ + linearPixel / gsTransferWidth_) & 0x7FFU);
            if (!readSourcePixel(x, y, gsTransferReadCurrentPixel_)) {
                gsLocalToHostTransferActive_ = false;
                low = 0U;
                high = 0U;
                return false;
            }
        }

        const std::uint32_t bitsRemaining =
            bitsPerPixel - gsTransferReadPixelBitOffset_;
        const std::uint32_t outputBitsRemaining = 128U - outputBitOffset;
        const std::uint32_t bitsToCopy =
            bitsRemaining < outputBitsRemaining
                ? bitsRemaining : outputBitsRemaining;
        for (std::uint32_t bit = 0U; bit < bitsToCopy; ++bit) {
            const std::uint32_t sourceBit =
                gsTransferReadPixelBitOffset_ + bit;
            if (((gsTransferReadCurrentPixel_ >> sourceBit) & 1U) != 0U) {
                const std::uint32_t destinationBit = outputBitOffset + bit;
                if (destinationBit < 64U) {
                    low |= 1ULL << destinationBit;
                } else {
                    high |= 1ULL << (destinationBit - 64U);
                }
            }
        }

        gsTransferReadPixelBitOffset_ = static_cast<std::uint8_t>(
            gsTransferReadPixelBitOffset_ + bitsToCopy);
        outputBitOffset += bitsToCopy;
        if (gsTransferReadPixelBitOffset_ == bitsPerPixel) {
            gsTransferReadPixelBitOffset_ = 0U;
            ++gsTransferPixelsRead_;
            gsTransferReadCurrentPixel_ = 0U;
        }
    }

    if (gsTransferPixelsRead_ >= gsTransferPixelsTotal_ &&
        gsTransferReadPixelBitOffset_ == 0U) {
        gsLocalToHostTransferActive_ = false;
    }
    return true;
}

std::uint64_t EeMemoryBus::gsLocalToHostPixelsRemaining() const noexcept {
    if (!gsLocalToHostTransferActive_ ||
        gsTransferPixelsRead_ >= gsTransferPixelsTotal_) {
        return 0U;
    }
    return gsTransferPixelsTotal_ - gsTransferPixelsRead_;
}

std::uint32_t EeMemoryBus::gsLocalToHostQwordsAvailable() const noexcept {
    if (!gsLocalToHostTransferActive_ || gsTransferDirection_ != 1U ||
        !gif_.busDirectionToEe() ||
        gsTransferPixelsRead_ >= gsTransferPixelsTotal_) {
        return 0U;
    }

    std::uint32_t bitsPerPixel = 0U;
    switch (gsTransferSourcePixelStorageMode_) {
    case hardware_data::gs::kPsmct32: bitsPerPixel = 32U; break;
    case hardware_data::gs::kPsmct24: bitsPerPixel = 24U; break;
    case hardware_data::gs::kPsmct16:
    case hardware_data::gs::kPsmct16s: bitsPerPixel = 16U; break;
    case hardware_data::gs::kPsmt8:
    case hardware_data::gs::kPsmt8h: bitsPerPixel = 8U; break;
    case hardware_data::gs::kPsmt4:
    case hardware_data::gs::kPsmt4hl:
    case hardware_data::gs::kPsmt4hh: bitsPerPixel = 4U; break;
    default: return 0U;
    }

    const std::uint64_t remainingPixels =
        gsTransferPixelsTotal_ - gsTransferPixelsRead_;
    const std::uint64_t remainingBits =
        remainingPixels * bitsPerPixel - gsTransferReadPixelBitOffset_;
    const std::uint64_t qwords = (remainingBits + 127U) / 128U;
    return static_cast<std::uint32_t>(qwords > hardware_data::ee::kVif1FifoQwordCapacity
        ? hardware_data::ee::kVif1FifoQwordCapacity
        : qwords);
}

bool EeMemoryBus::readVif1Register(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if ((width != 1U && width != 2U && width != 4U) ||
        physicalAddress < kVif1RegisterStart ||
        physicalAddress >= kVif1RegisterEnd) {
        return false;
    }
    const std::uint32_t offset = physicalAddress - kVif1RegisterStart;
    const std::uint32_t lane = offset & 0x03U;
    if (lane + width > 4U || (offset & 0x0CU) != 0U) {
        return false;
    }
    const std::uint32_t registerIndex = offset >> 4U;
    if (registerIndex >= vif1Registers_.size()) {
        return false;
    }

    std::uint32_t raw = vif1Registers_[registerIndex];
    if (registerIndex == 0U) {
        // FDR is software-selected. FQC reports actual occupancy of the
        // reverse FIFO, not the full size of the remaining GS rectangle.
        raw &= ~kVif1StatusFqcMask;
        if ((raw & kVif1StatusFdrMask) != 0U && gif_.busDirectionToEe()) {
            raw |= (vif1ReverseFifoCount_ << kVif1StatusFqcShift) &
                   kVif1StatusFqcMask;
        }
    }
    const std::uint32_t shift = lane * 8U;
    const std::uint32_t mask = width == 4U
        ? 0xFFFFFFFFU
        : ((1U << (static_cast<std::uint32_t>(width) * 8U)) - 1U);
    value = (raw >> shift) & mask;
    return true;
}

bool EeMemoryBus::writeVif1Register(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    if ((width != 1U && width != 2U && width != 4U) ||
        physicalAddress < kVif1RegisterStart ||
        physicalAddress >= kVif1RegisterEnd) {
        return false;
    }
    const std::uint32_t offset = physicalAddress - kVif1RegisterStart;
    const std::uint32_t lane = offset & 0x03U;
    if (lane + width > 4U || (offset & 0x0CU) != 0U) {
        return false;
    }
    const std::uint32_t registerIndex = offset >> 4U;
    if (registerIndex >= vif1Registers_.size()) {
        return false;
    }

    const std::uint32_t shift = lane * 8U;
    const std::uint32_t mask = width == 4U
        ? 0xFFFFFFFFU
        : ((1U << (static_cast<std::uint32_t>(width) * 8U)) - 1U);
    const std::uint32_t merged =
        (vif1Registers_[registerIndex] & ~(mask << shift)) |
        ((static_cast<std::uint32_t>(value) & mask) << shift);
    if (registerIndex == 0U) {
        // Only FDR is writable in STAT; the remaining status fields are
        // maintained by the VIF/GS data path.
        const std::uint32_t previousFdr =
            vif1Registers_[0U] & kVif1StatusFdrMask;
        const std::uint32_t nextFdr = merged & kVif1StatusFdrMask;
        if (previousFdr != nextFdr) {
            clearVif1ReverseFifo();
        }
        vif1Registers_[0U] =
            (vif1Registers_[0U] & ~kVif1StatusFdrMask) | nextFdr;
        return true;
    }
    if (registerIndex == 1U &&
        (merged & hardware_data::ee::kVifFbrstFields[0].mask) != 0U) {
        resetVif1Registers();
        return true;
    }
    vif1Registers_[registerIndex] = merged;
    return true;
}

void EeMemoryBus::resetVif1Registers() noexcept {
    vif1Registers_.fill(0U);
    clearVif1ReverseFifo();
}

void EeMemoryBus::clearVif1ReverseFifo() noexcept {
    vif1ReverseFifo_.fill(Vif1FifoQword{});
    vif1ReverseFifoReadIndex_ = 0U;
    vif1ReverseFifoWriteIndex_ = 0U;
    vif1ReverseFifoCount_ = 0U;
}

void EeMemoryBus::refillVif1ReverseFifo() noexcept {
    if ((vif1Registers_[0U] & kVif1StatusFdrMask) == 0U ||
        !gif_.busDirectionToEe() || gsTransferDirection_ != 1U ||
        !gsLocalToHostTransferActive_) {
        return;
    }

    constexpr std::uint32_t kCapacity =
        hardware_data::ee::kVif1FifoQwordCapacity;
    while (vif1ReverseFifoCount_ < kCapacity) {
        std::uint64_t low = 0U;
        std::uint64_t high = 0U;
        if (!readGsLocalToHostQword(low, high)) {
            break;
        }
        vif1ReverseFifo_[vif1ReverseFifoWriteIndex_] = {low, high};
        vif1ReverseFifoWriteIndex_ =
            (vif1ReverseFifoWriteIndex_ + 1U) % kCapacity;
        ++vif1ReverseFifoCount_;
    }
}

bool EeMemoryBus::popVif1ReverseFifoQword(
    std::uint64_t& low,
    std::uint64_t& high) noexcept {
    if (vif1ReverseFifoCount_ == 0U) {
        return false;
    }
    const Vif1FifoQword& qword = vif1ReverseFifo_[vif1ReverseFifoReadIndex_];
    low = qword.low;
    high = qword.high;
    vif1ReverseFifoReadIndex_ =
        (vif1ReverseFifoReadIndex_ + 1U) %
        hardware_data::ee::kVif1FifoQwordCapacity;
    --vif1ReverseFifoCount_;
    return true;
}

bool EeMemoryBus::readDevice(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t& value) const noexcept {
    if (physicalAddress >= IopSif::kEeRegisterBase &&
        physicalAddress < IopSif::kEeRegisterBase +
                              IopSif::kRegisterWindowEndOffset) {
        return iopBus_.readEeSifRegister(physicalAddress, width, value);
    }
    if (isIopMemoryAlias(physicalAddress)) {
        return readIopMemoryAlias(physicalAddress, width, value);
    }
    if (intc_.readRegister(physicalAddress, width, value)) {
        return true;
    }
    if (dmac_.readRegister(physicalAddress, width, value)) {
        return true;
    }
    if (timers_.read(physicalAddress, width, value)) {
        return true;
    }

    if (physicalAddress >= kVif1RegisterStart && physicalAddress < kVif1RegisterEnd) {
        return readVif1Register(physicalAddress, width, value);
    }

    if (physicalAddress >= kGifRegistersStart && physicalAddress < kGifRegistersEnd) {
        return gif_.readRegister(physicalAddress - kGifRegistersStart, width, value);
    }

    if ((physicalAddress >= kGsRegisterPage0Start &&
         physicalAddress < kGsRegisterPage0End) ||
        (physicalAddress >= kGsPrivilegedPage1Start &&
         physicalAddress < kGsPrivilegedPage1End)) {
        return readGsRegister(physicalAddress, width, value);
    }

    if (physicalAddress >= kIopHardwarePage3Start &&
        physicalAddress < kIopHardwarePage3End) {
        return iopBus_.read(physicalAddress, width, value);
    }

    if (physicalAddress >= kDmacExtensionStart &&
        physicalAddress < kDmacExtensionEnd &&
        width <= 8U &&
        physicalAddress + width <= kDmacExtensionEnd) {
        value = 0U;
        const std::size_t offset = physicalAddress - kDmacExtensionStart;
        for (std::uint8_t byte = 0U; byte < width; ++byte) {
            value |= static_cast<std::uint64_t>(dmacExtension_[offset + byte]) <<
                     (static_cast<std::uint32_t>(byte) * 8U);
        }
        return true;
    }
    return false;
}

bool EeMemoryBus::writeDevice(
    std::uint32_t physicalAddress,
    std::uint8_t width,
    std::uint64_t value) noexcept {
    if (physicalAddress >= IopSif::kEeRegisterBase &&
        physicalAddress < IopSif::kEeRegisterBase +
                              IopSif::kRegisterWindowEndOffset) {
        return iopBus_.writeEeSifRegister(physicalAddress, width, value);
    }
    if (isIopMemoryAlias(physicalAddress)) {
        return writeIopMemoryAlias(physicalAddress, width, value);
    }
    if (intc_.writeRegister(physicalAddress, width, value)) {
        return true;
    }
    if (dmac_.writeRegister(physicalAddress, width, value)) {
        serviceDmac();
        if (dmac_.sif2TransferActive()) {
            iopBus_.sif().setControlBits(IopSif::kControlSif2EeBusyMask);
        } else {
            iopBus_.sif().clearControlBits(IopSif::kControlSif2EeBusyMask);
        }
        return true;
    }
    if (timers_.write(physicalAddress, width, value)) {
        return true;
    }

    if (physicalAddress >= kVif1RegisterStart && physicalAddress < kVif1RegisterEnd) {
        const bool written = writeVif1Register(physicalAddress, width, value);
        if (written) serviceDmac();
        return written;
    }

    if (physicalAddress >= kGifRegistersStart && physicalAddress < kGifRegistersEnd) {
        const bool written = gif_.writeRegister(
            physicalAddress - kGifRegistersStart,
            width,
            value,
            this,
            &EeMemoryBus::dispatchGifAdWrite,
            &EeMemoryBus::dispatchGifImageWrite);
        if (written) {
            serviceDmac();
        }
        return written;
    }

    if ((physicalAddress >= kGsRegisterPage0Start &&
         physicalAddress < kGsRegisterPage0End) ||
        (physicalAddress >= kGsPrivilegedPage1Start &&
         physicalAddress < kGsPrivilegedPage1End)) {
        const bool written = writeGsRegister(physicalAddress, width, value);
        if (written) serviceDmac();
        return written;
    }

    if (physicalAddress >= kIopHardwarePage3Start &&
        physicalAddress < kIopHardwarePage3End) {
        return iopBus_.write(physicalAddress, width, value);
    }

    if (physicalAddress >= kDmacExtensionStart &&
        physicalAddress < kDmacExtensionEnd &&
        width <= 8U &&
        physicalAddress + width <= kDmacExtensionEnd) {
        const std::size_t offset = physicalAddress - kDmacExtensionStart;
        for (std::uint8_t byte = 0U; byte < width; ++byte) {
            dmacExtension_[offset + byte] = static_cast<std::uint8_t>(
                (value >> (static_cast<std::uint32_t>(byte) * 8U)) & 0xFFU);
        }
        return true;
    }
    return false;
}

EeMemoryFault EeMemoryBus::mapTlbFault(EeTlbFault fault) noexcept {
    switch (fault) {
    case EeTlbFault::None: return EeMemoryFault::None;
    case EeTlbFault::Miss: return EeMemoryFault::TlbMiss;
    case EeTlbFault::Invalid: return EeMemoryFault::TlbInvalid;
    case EeTlbFault::Modified: return EeMemoryFault::TlbModified;
    }
    return EeMemoryFault::BusError;
}

EeMemoryAccessResult EeMemoryBus::accessFailure(
    std::uint32_t virtualAddress,
    std::uint8_t width,
    EeTlbAccess access,
    EeMemoryFault fault) noexcept {
    EeMemoryAccessResult result{};
    result.fault = fault;
    result.virtualAddress = virtualAddress;
    result.width = width;
    result.access = access;
    return result;
}

EeMemoryAccessResult EeMemoryBus::translate(
    std::uint32_t virtualAddress,
    std::uint8_t width,
    EeTlbAccess access) const noexcept {
    if (!isSupportedWidth(width)) {
        return accessFailure(virtualAddress, width, access, EeMemoryFault::BusError);
    }

    if (width > 1U && (virtualAddress & (static_cast<std::uint32_t>(width) - 1U)) != 0U) {
        return accessFailure(virtualAddress, width, access, EeMemoryFault::AddressError);
    }

    // KSEG0 and KSEG1 are the EE's direct-mapped kernel segments.
    if (virtualAddress >= kKseg0Base && virtualAddress < kKsegEnd) {
        EeMemoryAccessResult result{};
        result.fault = EeMemoryFault::None;
        result.virtualAddress = virtualAddress;
        result.physicalAddress = virtualAddress & kPhysicalAddressMask;
        result.width = width;
        result.access = access;
        result.cacheMode = virtualAddress < kKseg1Base ? kKseg0Cached : kKseg1Uncached;
        result.directMapped = true;
        return result;
    }

    const EeTlbResult translated = cop0_.translate(virtualAddress, access);
    const EeMemoryFault fault = mapTlbFault(translated.fault);
    if (fault != EeMemoryFault::None) {
        EeMemoryAccessResult result = accessFailure(virtualAddress, width, access, fault);
        result.tlbIndex = translated.index;
        return result;
    }

    EeMemoryAccessResult result{};
    result.fault = EeMemoryFault::None;
    result.virtualAddress = virtualAddress;
    result.physicalAddress = translated.physicalAddress;
    result.width = width;
    result.access = access;
    result.cacheMode = translated.cacheMode;
    result.tlbIndex = translated.index;
    return result;
}

bool EeMemoryBus::getCodePageStamp(std::uint32_t virtualAddress,
                                   EeCodePageStamp& stamp) const noexcept {
    const EeMemoryAccessResult translated =
        translate(virtualAddress, 1U, EeTlbAccess::Execute);
    if (!translated.succeeded() || isDeviceRegion(translated.physicalAddress)) {
        return false;
    }

    std::uint64_t generation = 0U;
    if (!memory_.getCodePageVersion(translated.physicalAddress, generation)) {
        return false;
    }
    constexpr std::uint32_t pageMask =
        ~static_cast<std::uint32_t>(EeMemory::kCodePageSize - 1U);
    stamp.virtualPageBase = virtualAddress & pageMask;
    stamp.physicalPageBase = translated.physicalAddress & pageMask;
    stamp.generation = generation;
    stamp.cacheMode = translated.cacheMode;
    return true;
}

bool EeMemoryBus::isCodePageStampCurrent(const EeCodePageStamp& stamp) const noexcept {
    EeCodePageStamp current{};
    return getCodePageStamp(stamp.virtualPageBase, current) &&
           current.virtualPageBase == stamp.virtualPageBase &&
           current.physicalPageBase == stamp.physicalPageBase &&
           current.generation == stamp.generation &&
           current.cacheMode == stamp.cacheMode;
}

EeExceptionResult EeMemoryBus::enterExceptionForFault(
    const EeMemoryAccessResult& accessResult,
    EeTlbAccess access,
    std::uint32_t currentPc,
    bool inBranchDelaySlot) noexcept {
    if (accessResult.succeeded()) {
        return {false, false, false, currentPc};
    }

    EeExceptionCode code = EeExceptionCode::DataBus;
    bool hasBadAddress = false;

    switch (accessResult.fault) {
    case EeMemoryFault::None:
        return {false, false, false, currentPc};

    case EeMemoryFault::AddressError:
        code = access == EeTlbAccess::Write ?
            EeExceptionCode::AddressStore : EeExceptionCode::AddressLoad;
        hasBadAddress = true;
        break;

    case EeMemoryFault::TlbMiss:
    case EeMemoryFault::TlbInvalid:
        code = access == EeTlbAccess::Write ?
            EeExceptionCode::TlbStore : EeExceptionCode::TlbLoad;
        hasBadAddress = true;
        break;

    case EeMemoryFault::TlbModified:
        code = EeExceptionCode::TlbModified;
        hasBadAddress = true;
        break;

    case EeMemoryFault::BusError:
        code = access == EeTlbAccess::Execute ?
            EeExceptionCode::InstructionBus : EeExceptionCode::DataBus;
        break;
    }

    return cop0_.enterException(
        code,
        currentPc,
        inBranchDelaySlot,
        hasBadAddress,
        accessResult.virtualAddress);
}

EeMemoryAccessResult EeMemoryBus::fetch32(
    std::uint32_t virtualAddress,
    std::uint32_t& value) const noexcept {
    auto result = translate(virtualAddress, 4U, EeTlbAccess::Execute);
    if (!result.succeeded()) return result;
    if (isIopMemoryAlias(result.physicalAddress)) {
        std::uint64_t opcode = 0U;
        if (!readIopMemoryAlias(result.physicalAddress, 4U, opcode))
            result.fault = EeMemoryFault::BusError;
        else
            value = static_cast<std::uint32_t>(opcode);
    } else if (isDeviceRegion(result.physicalAddress) ||
               !memory_.read32(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}

EeMemoryAccessResult EeMemoryBus::read8(
    std::uint32_t virtualAddress, std::uint8_t& value) const noexcept {
    auto result = translate(virtualAddress, 1U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        std::uint64_t deviceValue = 0U;
        if (!readDevice(result.physicalAddress, 1U, deviceValue))
            result.fault = EeMemoryFault::BusError;
        else
            value = static_cast<std::uint8_t>(deviceValue);
    } else if (!memory_.read8(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::read16(
    std::uint32_t virtualAddress, std::uint16_t& value) const noexcept {
    auto result = translate(virtualAddress, 2U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        std::uint64_t deviceValue = 0U;
        if (!readDevice(result.physicalAddress, 2U, deviceValue))
            result.fault = EeMemoryFault::BusError;
        else
            value = static_cast<std::uint16_t>(deviceValue);
    } else if (!memory_.read16(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::read32(
    std::uint32_t virtualAddress, std::uint32_t& value) const noexcept {
    auto result = translate(virtualAddress, 4U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        std::uint64_t deviceValue = 0U;
        if (!readDevice(result.physicalAddress, 4U, deviceValue))
            result.fault = EeMemoryFault::BusError;
        else
            value = static_cast<std::uint32_t>(deviceValue);
    } else if (!memory_.read32(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::read64(
    std::uint32_t virtualAddress, std::uint64_t& value) const noexcept {
    auto result = translate(virtualAddress, 8U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!readDevice(result.physicalAddress, 8U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.read64(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}

EeMemoryAccessResult EeMemoryBus::read128(
    std::uint32_t virtualAddress,
    std::uint64_t& low,
    std::uint64_t& high) const noexcept {
    auto result = translate(virtualAddress, 16U, EeTlbAccess::Read);
    if (!result.succeeded()) return result;

    if (result.physicalAddress > 0xFFFFFFF7U) {
        result.fault = EeMemoryFault::BusError;
        return result;
    }

    if (isIopMemoryAlias(result.physicalAddress)) {
        const std::uint32_t offset =
            (result.physicalAddress - kIopRamAliasStart) & kIopRamPhysicalMask;
        if (!iopMemory_.read128(offset, low, high))
            result.fault = EeMemoryFault::BusError;
        return result;
    }
    if (isDeviceRegion(result.physicalAddress) ||
        isDeviceRegion(result.physicalAddress + 8U)) {
        if (readGsRegister128(result.physicalAddress, low, high)) {
            return result;
        }
        result.fault = EeMemoryFault::BusError;
        return result;
    }

    std::uint64_t lowValue = 0U;
    std::uint64_t highValue = 0U;
    if (!memory_.read64(result.physicalAddress, lowValue) ||
        !memory_.read64(result.physicalAddress + 8U, highValue)) {
        result.fault = EeMemoryFault::BusError;
        return result;
    }

    low = lowValue;
    high = highValue;
    return result;
}


EeMemoryAccessResult EeMemoryBus::write8(
    std::uint32_t virtualAddress, std::uint8_t value) noexcept {
    auto result = translate(virtualAddress, 1U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 1U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write8(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::write16(
    std::uint32_t virtualAddress, std::uint16_t value) noexcept {
    auto result = translate(virtualAddress, 2U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 2U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write16(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::write32(
    std::uint32_t virtualAddress, std::uint32_t value) noexcept {
    auto result = translate(virtualAddress, 4U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 4U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write32(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}
EeMemoryAccessResult EeMemoryBus::write64(
    std::uint32_t virtualAddress, std::uint64_t value) noexcept {
    auto result = translate(virtualAddress, 8U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;
    if (isDeviceRegion(result.physicalAddress)) {
        if (!writeDevice(result.physicalAddress, 8U, value))
            result.fault = EeMemoryFault::BusError;
    } else if (!memory_.write64(result.physicalAddress, value)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}

EeMemoryAccessResult EeMemoryBus::write128(
    std::uint32_t virtualAddress,
    std::uint64_t low,
    std::uint64_t high) noexcept {
    auto result = translate(virtualAddress, 16U, EeTlbAccess::Write);
    if (!result.succeeded()) return result;

    if (result.physicalAddress >= kGifFifoStart &&
        result.physicalAddress < kGifFifoEnd) {
        if ((result.physicalAddress & 0x0FU) != 0U ||
            !gif_.writePath2Qword(
                low, high, this, &EeMemoryBus::dispatchGifAdWrite,
                &EeMemoryBus::dispatchGifImageWrite)) {
            result.fault = EeMemoryFault::BusError;
        } else {
            serviceDmac();
        }
        return result;
    }

    if (result.physicalAddress > 0xFFFFFFF7U) {
        result.fault = EeMemoryFault::BusError;
        return result;
    }
    if (isIopMemoryAlias(result.physicalAddress)) {
        const std::uint32_t offset =
            (result.physicalAddress - kIopRamAliasStart) & kIopRamPhysicalMask;
        if (!iopMemory_.write128(offset, low, high))
            result.fault = EeMemoryFault::BusError;
        return result;
    }
    if (isDeviceRegion(result.physicalAddress) ||
        isDeviceRegion(result.physicalAddress + 8U)) {
        if (!writeGsRegister128(result.physicalAddress, low, high)) {
            result.fault = EeMemoryFault::BusError;
        } else {
            serviceDmac();
        }
        return result;
    }

    if (!memory_.write64(result.physicalAddress, low) ||
        !memory_.write64(result.physicalAddress + 8U, high)) {
        result.fault = EeMemoryFault::BusError;
    }
    return result;
}


} // namespace droidsx2::core::ps2
