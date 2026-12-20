#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void enableIopSifCompletionInterrupt(
    droidsx2::core::ps2::IopMemoryBus& bus,
    bool sif1,
    const char* description) {
    using droidsx2::core::ps2::IopSifDma;
    const std::uint32_t channelMask = sif1
        ? IopSifDma::kDma2Channel10Mask
        : IopSifDma::kDma2Channel9Mask;
    check(
        bus.write32(IopSifDma::kDmaInterruptControlGlobal,
                    IopSifDma::kDmaGlobalInterruptEnableMask) &&
        bus.write32(IopSifDma::kDmaInterruptControl,
                    IopSifDma::kDmaMasterEnableMask) &&
        bus.write32(IopSifDma::kDmaInterruptControl2, channelMask),
        description);
}

void installMapping(droidsx2::core::ps2::EeCop0& cop0,
                    std::uint32_t index,
                    std::uint32_t virtualBase,
                    std::uint32_t physicalEven,
                    std::uint32_t physicalOdd,
                    std::uint32_t entryLoFlags) {
    using droidsx2::core::ps2::EeCop0;
    cop0.writeRegister(EeCop0::Index, index);
    cop0.writeRegister(EeCop0::PageMask, 0U);
    cop0.writeRegister(EeCop0::EntryHi, virtualBase);
    cop0.writeRegister(EeCop0::EntryLo0, (physicalEven << 6U) | entryLoFlags);
    cop0.writeRegister(EeCop0::EntryLo1, (physicalOdd << 6U) | entryLoFlags);
    check(cop0.tlbWriteIndexed(), "install a virtual-to-physical TLB mapping");
}

void writeDmaTestQword(
    droidsx2::core::ps2::EeMemory& memory,
    std::uint32_t address,
    std::uint64_t low,
    std::uint64_t high,
    const char* description);

void testDirectMappedKernelSegments() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    check(memory.write32(0x00100020U, 0xA1B2C3D4U), "seed physical RAM for KSEG test");

    std::uint32_t value = 0;
    auto cached = bus.read32(0x80100020U, value);
    check(cached.succeeded() && cached.directMapped &&
              cached.physicalAddress == 0x00100020U && cached.cacheMode == 3U &&
              value == 0xA1B2C3D4U,
          "KSEG0 bypasses TLB and uses cached direct mapping");

    auto uncached = bus.read32(0xA0100020U, value);
    check(uncached.succeeded() && uncached.directMapped &&
              uncached.physicalAddress == 0x00100020U && uncached.cacheMode == 2U &&
              value == 0xA1B2C3D4U,
          "KSEG1 bypasses TLB and uses uncached direct mapping");

    std::vector<std::uint8_t> bios(EeMemory::kBiosSize, 0U);
    bios[0] = 0x78U;
    bios[1] = 0x56U;
    bios[2] = 0x34U;
    bios[3] = 0x12U;
    check(memory.loadBiosBytes(bios.data(), bios.size()), "load a synthetic BIOS image");

    auto resetVector = bus.fetch32(0xBFC00000U, value);
    check(resetVector.succeeded() && resetVector.directMapped &&
              resetVector.physicalAddress == EeMemory::kBiosBase &&
              value == 0x12345678U,
          "EE reset vector fetch reaches primary BIOS through KSEG1");

    const auto romWrite = bus.write32(0xBFC00000U, 0xFFFFFFFFU);
    check(romWrite.fault == EeMemoryFault::BusError,
          "write to direct-mapped BIOS ROM reports a physical bus error");
}

void testCodePageStampTracksWritesAndTlbRemaps() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t virtualBase = 0x80100000U;
    EeCodePageStamp stamp{};
    check(bus.getCodePageStamp(virtualBase + 0x20U, stamp),
          "KSEG0 code address produces a physical page stamp");
    check(stamp.virtualPageBase == virtualBase &&
              stamp.physicalPageBase == 0x00100000U &&
              stamp.cacheMode == 3U,
          "code page stamp captures virtual and physical pages plus cache mode");
    check(bus.isCodePageStampCurrent(stamp),
          "new code page stamp validates before any write");

    check(bus.write32(virtualBase + 0x20U, 0x24020001U).succeeded(),
          "self-modifying EE code write reaches RAM");
    check(!bus.isCodePageStampCurrent(stamp),
          "write to a compiled code page invalidates its old stamp");
    EeCodePageStamp updated{};
    check(bus.getCodePageStamp(virtualBase, updated) &&
              bus.isCodePageStampCurrent(updated),
          "fresh code page stamp validates after a code write");

    check(bus.write32(virtualBase + static_cast<std::uint32_t>(EeMemory::kCodePageSize),
                      0x24030002U).succeeded(),
          "write to a neighboring code page succeeds");
    check(bus.isCodePageStampCurrent(updated),
          "write to a neighboring page leaves this page stamp valid");

    constexpr std::uint32_t tlbVirtualBase = 0x00400000U;
    constexpr std::uint32_t flags = (3U << 3U) | 0x6U;
    installMapping(cop0, 7U, tlbVirtualBase, 0x10U, 0x11U, flags);
    EeCodePageStamp tlbStamp{};
    check(bus.getCodePageStamp(tlbVirtualBase, tlbStamp) &&
              tlbStamp.physicalPageBase == 0x00010000U,
          "translated code page stamp records the current TLB physical mapping");

    installMapping(cop0, 7U, tlbVirtualBase, 0x20U, 0x21U, flags);
    check(!bus.isCodePageStampCurrent(tlbStamp),
          "TLB remapping invalidates a stamp even when neither RAM page was written");
}

void testTlbReadWritePath() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t virtualBase = 0x00400000U;
    constexpr std::uint32_t physicalBase = 0x00010000U;
    constexpr std::uint32_t flags = (3U << 3U) | 0x6U; // cached, valid, dirty.
    installMapping(cop0, 4U, virtualBase, 0x10U, 0x20U, flags);
    check(memory.write32(physicalBase, 0x0BADF00DU), "seed physical page for TLB access");

    std::uint32_t value = 0;
    const auto read = bus.read32(virtualBase, value);
    check(read.succeeded() && !read.directMapped &&
              read.physicalAddress == physicalBase && read.tlbIndex == 4U &&
              value == 0x0BADF00DU,
          "virtual load uses current COP0 ASID and EE TLB");

    const auto write = bus.write32(virtualBase + 4U, 0xCAFEBABEU);
    check(write.succeeded() && write.physicalAddress == physicalBase + 4U,
          "virtual store uses the translated physical page");
    check(memory.read32(physicalBase + 4U, value) && value == 0xCAFEBABEU,
          "translated store updates physical EE RAM");

    const auto oddPage = bus.translate(virtualBase + 0x1000U, 4U, EeTlbAccess::Read);
    check(oddPage.succeeded() && oddPage.physicalAddress == 0x00020000U,
          "odd half of a TLB pair selects EntryLo1");
}

void testTranslationAndMemoryFaults() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    std::uint32_t value = 0;
    auto miss = bus.read32(0x00004000U, value);
    check(miss.fault == EeMemoryFault::TlbMiss,
          "unmapped kuseg access reports a TLB miss");

    cop0.writeRegister(EeCop0::Status, cop0.readRegister(EeCop0::Status) & ~EeCop0::kStatusErl);
    const auto missException = bus.enterExceptionForFault(
        miss, EeTlbAccess::Read, 0x80005000U, false);
    check(missException.entered && missException.vectorAddress == 0xBFC00200U,
          "TLB load miss enters the bootstrap refill exception vector");
    check(cop0.readRegister(EeCop0::BadVAddr) == 0x00004000U &&
              cop0.readRegister(EeCop0::Epc) == 0x80005000U,
          "TLB miss propagates faulting address and PC to COP0");
    EeMemoryAccessResult successfulAccess{};
    successfulAccess.fault = EeMemoryFault::None;
    const auto noException = bus.enterExceptionForFault(
        successfulAccess, EeTlbAccess::Read, 0U, false);
    check(!noException.entered, "successful memory access does not raise an exception");
    const auto eret = cop0.returnFromException();
    check(eret.returned && eret.targetAddress == 0x80005000U,
          "test returns from the generated TLB exception");

    installMapping(cop0, 1U, 0x00800000U, 0x30U, 0x31U, 0x0U);
    auto invalid = bus.read32(0x00800000U, value);
    check(invalid.fault == EeMemoryFault::TlbInvalid,
          "invalid TLB page reports an invalid fault");

    installMapping(cop0, 2U, 0x00C00000U, 0x40U, 0x41U, 0x2U);
    auto modified = bus.write32(0x00C00000U, 0x12345678U);
    check(modified.fault == EeMemoryFault::TlbModified,
          "store to clean TLB page reports a modified fault");

    const auto modifiedException = bus.enterExceptionForFault(
        modified, EeTlbAccess::Write, 0x80006000U, false);
    check(modifiedException.entered &&
              modifiedException.vectorAddress == 0xBFC00380U &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 1U,
          "TLB modification fault enters the general exception vector");
    cop0.returnFromException();

    auto alignment = bus.read32(0x80100002U, value);
    check(alignment.fault == EeMemoryFault::AddressError,
          "misaligned word load reports address error");
    const auto addressException = bus.enterExceptionForFault(
        alignment, EeTlbAccess::Read, 0x80007000U, false);
    check(addressException.entered &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 4U &&
              cop0.readRegister(EeCop0::BadVAddr) == 0x80100002U,
          "unaligned read raises AdEL and records BadVAddr");
    cop0.returnFromException();

    auto unmappedKernelSegment = bus.read32(0xF0000000U, value);
    check(unmappedKernelSegment.fault == EeMemoryFault::TlbMiss,
          "unmapped KSEG2/KSEG3 address reports a TLB miss");

    installMapping(cop0, 3U, 0x01000000U, 0x20000U, 0x20001U, 0x6U);
    auto busError = bus.read32(0x01000000U, value);
    check(busError.fault == EeMemoryFault::BusError,
          "valid TLB translation to an unmapped physical region reports bus error");
    const auto dataBusException = bus.enterExceptionForFault(
        busError, EeTlbAccess::Read, 0x80008000U, false);
    check(dataBusException.entered &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 7U,
          "data bus fault raises DBE");
    cop0.returnFromException();

    auto instructionBusError = bus.fetch32(0x01000000U, value);
    check(instructionBusError.fault == EeMemoryFault::BusError,
          "instruction fetch from an unmapped physical page reports bus error");
    const auto instructionBusException = bus.enterExceptionForFault(
        instructionBusError, EeTlbAccess::Execute, 0x80009000U, false);
    check(instructionBusException.entered &&
              ((cop0.readRegister(EeCop0::Cause) >> 2U) & 0x1FU) == 6U,
          "instruction bus fault raises IBE");
    cop0.returnFromException();
}


void test128BitAlignedMemoryAccess() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint64_t low = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t high = 0xFEDCBA9876543210ULL;
    const auto write = bus.write128(0x80100000U, low, high);
    check(write.succeeded() && write.physicalAddress == 0x00100000U,
          "128-bit store translates KSEG0 and writes the aligned quadword");
    std::uint64_t readLow = 0U;
    std::uint64_t readHigh = 0U;
    const auto read = bus.read128(0x80100000U, readLow, readHigh);
    check(read.succeeded() && readLow == low && readHigh == high,
          "128-bit load round-trips both 64-bit lanes");
    const auto misaligned = bus.translate(0x80100008U, 16U, EeTlbAccess::Read);
    check(misaligned.fault == EeMemoryFault::AddressError,
          "128-bit bus access rejects addresses that are not 16-byte aligned");
}

void testScratchpadTlbMapping() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    cop0.writeRegister(EeCop0::Index, 3U);
    cop0.writeRegister(EeCop0::PageMask, 0U);
    cop0.writeRegister(EeCop0::EntryHi, 0x70000055U);
    cop0.writeRegister(EeCop0::EntryLo0, 1U << 31U); // SPR.
    cop0.writeRegister(EeCop0::EntryLo1, 0U);
    check(cop0.tlbWriteIndexed(), "install the EE scratchpad TLB entry");

    const auto write = bus.write16(0x70000024U, 0xBEEFU);
    check(write.succeeded() && write.physicalAddress == 0x70000024U,
          "scratchpad virtual address resolves through SPR mapping");
    std::uint16_t readBack = 0;
    const auto read = bus.read16(0x70000024U, readBack);
    check(read.succeeded() && readBack == 0xBEEFU,
          "scratchpad bus round-trips data through translated mapping");
}

void testPcsx2EeMmioMapClassification() {
    using namespace droidsx2::core::ps2;
    struct RegionCase final { std::uint32_t address; EeMmioRegion expected; };
    const RegionCase cases[] = {
        {0x00100000U, EeMmioRegion::None},
        {0x10000000U, EeMmioRegion::Timers},
        {0x10001FFFU, EeMmioRegion::Timers},
        {0x10002000U, EeMmioRegion::Ipu},
        {0x10003000U, EeMmioRegion::Gif},
        {0x10003800U, EeMmioRegion::Vif0},
        {0x10003C00U, EeMmioRegion::Vif1},
        {0x10004000U, EeMmioRegion::Vif0Fifo},
        {0x10005000U, EeMmioRegion::Vif1Fifo},
        {0x10006000U, EeMmioRegion::GifFifo},
        {0x10007000U, EeMmioRegion::IpuFifo},
        {0x10008000U, EeMmioRegion::Vif0Dma},
        {0x10009000U, EeMmioRegion::Vif1Dma},
        {0x1000A000U, EeMmioRegion::GifDma},
        {0x1000B000U, EeMmioRegion::FromIpuDma},
        {0x1000B400U, EeMmioRegion::ToIpuDma},
        {0x1000C000U, EeMmioRegion::Sif0Dma},
        {0x1000C400U, EeMmioRegion::Sif1Dma},
        {0x1000C800U, EeMmioRegion::Sif2Dma},
        {0x1000D000U, EeMmioRegion::FromScratchpadDma},
        {0x1000D400U, EeMmioRegion::ToScratchpadDma},
        {0x1000E000U, EeMmioRegion::Dmac},
        {0x1000F000U, EeMmioRegion::Intc},
        {0x1000F100U, EeMmioRegion::Sio},
        {0x1000F200U, EeMmioRegion::Sbus},
        {0x1000F300U, EeMmioRegion::SbusPs1},
        {0x1000F400U, EeMmioRegion::MemoryController},
        {0x1000F500U, EeMmioRegion::DmacExtension},
        {0x1000F5FFU, EeMmioRegion::DmacExtension},
        {0x1000F600U, EeMmioRegion::None}
    };

    for (const auto& item : cases) {
        check(EeMemoryBus::classifyMmioRegion(item.address) == item.expected,
              "EE MMIO boundary matches the established PS2 hardware map");
    }
}

void testUnimplementedMmioReportsKnownRegionAndBusError() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    std::uint8_t value = 0U;
    const auto read = bus.read8(0xB0002000U, value);
    check(read.fault == EeMemoryFault::BusError &&
              read.physicalAddress == 0x10002000U &&
              read.width == 1U && read.access == EeTlbAccess::Read,
          "unimplemented IPU access stays a bus error and reports its exact access shape");
    check(EeMemoryBus::classifyMmioRegion(read.physicalAddress) == EeMmioRegion::Ipu &&
              std::string(EeMemoryBus::mmioRegionName(
                  EeMemoryBus::classifyMmioRegion(read.physicalAddress))) == "ipu",
          "faulting MMIO address is identified as IPU");
}

void testPcsx2Gs128BitRegisterAccessAndBusDirection() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t gsSmode1 = 0xB2000010U;
    constexpr std::uint64_t smodeLow = 0x0000000740834504ULL;
    constexpr std::uint64_t smodeHigh = 0xA1B2C3D4E5F60718ULL;
    const auto smodeWrite = bus.write128(gsSmode1, smodeLow, smodeHigh);
    check(smodeWrite.succeeded() && smodeWrite.width == 16U,
          "GS page-0 accepts a 128-bit register write");

    std::uint64_t readLow = 0U;
    std::uint64_t readHigh = 0U;
    const auto smodeRead = bus.read128(gsSmode1, readLow, readHigh);
    check(smodeRead.succeeded() && readLow == smodeLow && readHigh == smodeHigh,
          "GS page-0 128-bit reads return raw stored register pairs");

    constexpr std::uint32_t gsCsr = 0xB2001000U;
    check(bus.write128(gsCsr, 1U << 9U, 0xFFFFFFFFFFFFFFFFULL).succeeded(),
          "GS page-1 128-bit CSR writes use the CSR command handler");
    std::uint64_t csr = 0U;
    check(bus.read64(gsCsr, csr).succeeded() && csr == 0x551B4000ULL,
          "GS 128-bit CSR reset restores status without storing its ignored upper half");

    constexpr std::uint32_t gsImr = 0xB2001010U;
    check(bus.write128(gsImr, 0xFFFFFFFFU, 0xAAAAAAAAAAAAAAAAULL).succeeded(),
          "GS page-1 128-bit IMR writes use the IMR mask handler");
    readLow = 0U;
    readHigh = 0U;
    check(bus.read128(gsImr, readLow, readHigh).succeeded() &&
              readLow == 0x7F00U && readHigh == 0U,
          "GS IMR 128-bit readback contains the writable mask and reserved-bit values");

    constexpr std::uint32_t gsBusDir = 0xB2001040U;
    check(bus.write64(gsBusDir, 1U).succeeded(),
          "GS BUSDIR accepts a 64-bit direction write");
    check(bus.gsBusDirectionToEe() && bus.gsOperationHeld(),
          "GS BUSDIR records EE download direction and held-operation control state");
    readLow = 0U;
    readHigh = 0U;
    check(bus.read128(gsBusDir, readLow, readHigh).succeeded() && readLow == 1U,
          "GS BUSDIR state is retained in the raw privileged register bank");
}

void testPcsx2GsPrivilegedRegisters() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t gsCsr = 0xB2001000U;
    constexpr std::uint32_t gsImr = 0xB2001010U;
    constexpr std::uint32_t gsSigLblId = 0xB2001080U;

    std::uint64_t csr = 0U;
    const auto initialCsr = bus.read64(gsCsr, csr);
    check(initialCsr.succeeded() && csr == 0x551B4000ULL,
          "GS privileged CSR starts with reset FIFO/revision/ID readback");

    std::uint8_t csrByte = 0U;
    const auto csrByteRead = bus.read8(gsCsr + 1U, csrByte);
    check(csrByteRead.succeeded() && csrByte == 0x40U,
          "GS CSR byte reads select the correct little-endian byte lane");
    std::uint16_t csrHalf = 0U;
    const auto csrHalfRead = bus.read16(gsCsr + 2U, csrHalf);
    check(csrHalfRead.succeeded() && csrHalf == 0x551BU,
          "GS CSR halfword reads select the correct upper halfword lane");

    const auto imrWrite = bus.write32(gsImr, 0xFFFFFFFFU);
    check(imrWrite.succeeded() && imrWrite.physicalAddress == 0x12001010U,
          "GS IMR accepts a 32-bit write at the privileged register address");
    std::uint32_t imrReadMirror = 0U;
    const auto imrRead = bus.read32(gsImr, imrReadMirror);
    check(imrRead.succeeded() && imrReadMirror == 0x551B4000U,
          "GS IMR read mirrors CSR rather than returning the write-only mask");

    check(bus.write64(gsSigLblId, 0x12345678ABCDEF01ULL).succeeded(),
          "GS SIGLBLID accepts a 64-bit write");
    std::uint64_t sigLblId = 0U;
    const auto sigRead = bus.read64(gsSigLblId, sigLblId);
    check(sigRead.succeeded() && sigLblId == 0x12345678ABCDEF01ULL,
          "GS SIGLBLID is directly readable and retains its register value");

    check(bus.write32(gsCsr, 1U).succeeded(),
          "GS CSR accepts write-one-to-clear interrupt status bits");
    check(bus.write32(gsCsr, 1U << 9U).succeeded(),
          "GS CSR reset command is accepted");
    const auto csrAfterReset = bus.read64(gsCsr, csr);
    check(csrAfterReset.succeeded() && csr == 0x551B4000ULL,
          "GS CSR reset restores the documented reset status");
    sigLblId = 0xFFFFFFFFFFFFFFFFULL;
    const auto sigAfterReset = bus.read64(gsSigLblId, sigLblId);
    check(sigAfterReset.succeeded() && sigLblId == 0U,
          "GS reset clears privileged SIGLBLID storage");
}

void testPcsx2GsRegisterPage0SMode1Write() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t smode1 = 0xB2000010U;
    constexpr std::uint64_t biosVideoMode = 0x0000000740834504ULL;
    const auto write = bus.write64(smode1, biosVideoMode);
    check(write.succeeded() && write.physicalAddress == 0x12000010U &&
              write.width == 8U && write.access == EeTlbAccess::Write,
          "EE SD to GS SMODE1 is accepted and translated to the GS page-0 register bank");

    check(EeMemoryBus::classifyMmioRegion(0x12000010U) ==
              EeMmioRegion::GsRegisterPage0 &&
              std::string(EeMemoryBus::mmioRegionName(
                  EeMemoryBus::classifyMmioRegion(0x12000010U))) == "gs_register_page0",
          "GS SMODE1 address is identified in the physical device map");

    std::uint64_t csrReadback = 0U;
    const auto read = bus.read64(smode1, csrReadback);
    check(read.succeeded() && csrReadback == 0x551B4000ULL,
          "ordinary GS page-0 64-bit reads mirror the reset CSR value like PCSX2");
}

void testPcsx2IopHardwarePage3ToolRegisters() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    std::uint8_t value = 0xFFU;
    const auto boardId = bus.read8(0xBF803204U, value);
    check(boardId.succeeded() && boardId.physicalAddress == 0x1F803204U &&
              value == 0x7CU,
          "IOP page-3 TOOL board-ID byte read returns the established 0x7C value");

    value = 0xFFU;
    const auto configSwitches = bus.read8(0xBF803100U, value);
    check(configSwitches.succeeded() && configSwitches.physicalAddress == 0x1F803100U &&
              value == 0U,
          "IOP page-3 TOOL configuration-switch byte read returns zero");

    check(EeMemoryBus::classifyMmioRegion(0x1F803204U) ==
              EeMmioRegion::IopHardwarePage3 &&
              std::string(EeMemoryBus::mmioRegionName(
                  EeMemoryBus::classifyMmioRegion(0x1F803204U))) == "iop_hw_page3",
          "IOP hardware page-3 is identified in the physical address map");

    check(bus.write8(0xBF803220U, 0xA5U).succeeded(),
          "IOP page-3 generic hardware byte can be written");
    value = 0U;
    check(bus.read8(0xBF803220U, value).succeeded() && value == 0xA5U,
          "IOP page-3 generic hardware byte round-trips through private backing storage");
}

void testGifRegistersAndPath2Fifo() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    std::uint32_t mode = 0U;
    check(bus.write32(0xB0003010U, 0x5U).succeeded(),
          "GIF MODE accepts M3R and IMT mode bits");
    check(bus.read32(0xB0003010U, mode).succeeded() && mode == 0x5U,
          "GIF MODE readback retains supported mode bits");

    std::uint32_t status = 0U;
    check(bus.read32(0xB0003020U, status).succeeded() &&
              (status & 0x5U) == 0x5U,
          "GIF STAT reflects M3R and IMT mode state");

    check(bus.write32(0xB0003000U, 1U << 3U).succeeded(),
          "GIF CTRL pauses Path-2 packet consumption");
    constexpr std::uint64_t packedAdTag =
        1ULL | (1ULL << 15U) | (1ULL << 60U); // NLOOP=1, EOP=1, NREG=1.
    check(bus.write128(0xB0006000U, packedAdTag, 0xEU).succeeded(),
          "GIF FIFO accepts a 128-bit packed A+D tag");
    constexpr std::uint64_t gsRegisterValue = 0x1122334455667788ULL;
    check(bus.write128(0xB0006000U, gsRegisterValue, 0x00U).succeeded(),
          "GIF FIFO queues a packed A+D payload qword");
    check(bus.gifUnit().fifoQwordCount() == 2U &&
              bus.gifUnit().adWriteCount() == 0U,
          "paused GIF retains two qwords without consuming the packet");

    check(bus.read32(0xB0003020U, status).succeeded() &&
              ((status >> 24U) & 0x1FU) == 2U &&
              (status & (1U << 7U)) != 0U &&
              (status & (1U << 3U)) != 0U,
          "GIF STAT reports Path-2 queued state, pause and FIFO occupancy");

    check(bus.write32(0xB0003000U, 0U).succeeded(),
          "clearing GIF CTRL PSE resumes Path-2 packet consumption");
    check(bus.gifUnit().fifoQwordCount() == 0U &&
              bus.gifUnit().adWriteCount() == 1U &&
              bus.gifUnit().lastAdRegister() == 0U &&
              bus.gifUnit().lastAdValue() == gsRegisterValue,
          "Path-2 parser dispatches the packed A+D GS register write");
    check(bus.read32(0xB0003020U, status).succeeded() &&
              ((status >> 24U) & 0x1FU) == 0U &&
              (status & (1U << 7U)) == 0U,
          "GIF STAT clears FIFO occupancy when queued packet data is consumed");

    constexpr std::uint64_t gsBusDir = 0xB2001040ULL;
    check(bus.write64(static_cast<std::uint32_t>(gsBusDir), 1U).succeeded() &&
              bus.gsBusDirectionToEe() && bus.gsOperationHeld(),
          "GS BUSDIR changes the integrated GIF unit to GS-to-EE direction");
    check(!bus.write128(0xB0006000U, packedAdTag, 0xEU).succeeded(),
          "GIF Path-2 writes are blocked while BUSDIR selects GS-to-EE");
    check(bus.write64(static_cast<std::uint32_t>(gsBusDir), 0U).succeeded() &&
              !bus.gsBusDirectionToEe() && !bus.gsOperationHeld(),
          "GS BUSDIR restores EE-to-GS Path-2 direction");
}

void testVif1D1DmaReadsGsLocalToHostIntoEeRam() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x1D0U;
    constexpr std::uint32_t destinationRam = 0x2000U;
    constexpr std::array<std::uint32_t, 8U> pixels{{
        0x10293847U, 0x213A4958U, 0x324B5A69U, 0x435C6B7AU,
        0x546D7C8BU, 0x657E8D9CU, 0x768F9EADU, 0x8790AFBEU
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded(),
          "D1 readback setup selects a PSMCT32 source allocation");
    check(bus.write64(trxpos, 0U).succeeded(),
          "D1 readback setup selects the source upload origin");
    check(bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded(),
          "D1 readback setup selects eight PSMCT32 pixels");
    check(bus.write64(trxdir, 0U).succeeded(),
          "D1 readback setup enters host-to-local mode");
    const std::array<std::uint64_t, 4U> packed{{
        pixels[0U] | (static_cast<std::uint64_t>(pixels[1U]) << 32U),
        pixels[2U] | (static_cast<std::uint64_t>(pixels[3U]) << 32U),
        pixels[4U] | (static_cast<std::uint64_t>(pixels[5U]) << 32U),
        pixels[6U] | (static_cast<std::uint64_t>(pixels[7U]) << 32U)
    }};
    bool sourceUploaded = true;
    for (const std::uint64_t word : packed) {
        sourceUploaded = bus.write64(hwreg, word).succeeded() && sourceUploaded;
    }
    check(sourceUploaded,
          "D1 readback setup seeds eight pixels in GS local memory");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded(),
          "BITBLTBUF selects the local-to-host source buffer");
    check(bus.write64(trxpos, 0U).succeeded(),
          "TRXPOS selects the upper-left readback origin");
    check(bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded(),
          "TRXREG selects the eight-pixel readback rectangle");
    // Program the DMA/FDR direction first; TRXDIR will later release this wait.
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr, destinationRam).succeeded() &&
              bus.write32(vif1Qwc, 1U).succeeded() &&
              bus.write32(vif1Chcr, EeDmac::kChcrStartMask).succeeded(),
          "D1 normal-mode device-to-RAM transfer is configured and started");
    std::uint32_t chcr = 0U;
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) != 0U,
          "D1 remains active while the GS readback bus direction is not ready");
    std::uint32_t stat = 0U;
    check(bus.read32(dmacStat, stat).succeeded() &&
              (stat & EeDmac::kBusErrorInterruptMask) == 0U,
          "waiting for GS FDR data does not turn into a DMAC bus error");

    check(bus.write64(busdir, 1U).succeeded(),
          "BUSDIR directs GS readback data toward the EE");
    check(bus.read32(vif1Stat, stat).succeeded() &&
              (stat & hardware_data::ee::kVif1StatusFields[11].mask) == 0U,
          "VIF1_STAT keeps FDR clear until software selects FIFO-to-memory");
    check(bus.write32(vif1Stat,
                      hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "software selects VIF1 FIFO-to-memory direction through FDR");
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) != 0U,
          "D1 continues waiting until the GS local-to-host transfer is armed");
    check(bus.write64(trxdir, 1U).succeeded(),
          "TRXDIR=1 releases the waiting VIF1 D1 readback transfer");

    std::uint64_t actualLow = 0U;
    std::uint64_t actualHigh = 0U;
    check(bus.read128(0x80002000U, actualLow, actualHigh).succeeded() &&
              actualLow == packed[0U] && actualHigh == packed[1U],
          "D1 writes the first GS readback quadword into EE RAM");
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) == 0U,
          "D1 clears CHCR.STR after completing its first quadword");
    check(bus.read32(vif1Stat, stat).succeeded() &&
              (stat & hardware_data::ee::kVif1StatusFields[11].mask) != 0U &&
              ((stat & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) == 1U,
          "VIF1 FDR remains asserted and FQC reports one remaining quadword");

    check(bus.write32(vif1Madr, destinationRam + 16U).succeeded() &&
              bus.write32(vif1Qwc, 1U).succeeded() &&
              bus.write32(vif1Chcr, EeDmac::kChcrStartMask).succeeded(),
          "D1 restarts for the remaining readback quadword");
    check(bus.read128(0x80002010U, actualLow, actualHigh).succeeded() &&
              actualLow == packed[2U] && actualHigh == packed[3U],
          "D1 writes the second GS readback quadword into the next EE RAM slot");
    check(bus.read32(dmacStat, stat).succeeded() && (stat & (1U << 1U)) != 0U,
          "D1 completion sets the channel-1 DMAC interrupt flag");
    check(bus.readGsLocalToHostQword(actualLow, actualHigh) == false,
          "GS readback stream is exhausted after D1 consumes the rectangle");
    check(bus.write32(vif1Stat, 0U).succeeded(),
          "software returns VIF1_STAT.FDR to memory-to-FIFO direction");
    check(bus.read32(vif1Stat, stat).succeeded() &&
              (stat & hardware_data::ee::kVif1StatusFields[11].mask) == 0U,
          "VIF1_STAT exposes the cleared FDR direction");
    check(bus.write64(busdir, 0U).succeeded(),
          "BUSDIR returns to the normal host-to-GS direction after DMA");
}

void testVif1D1ReadbacksPsmct16AndPsmct16sToRamAndScratchpad() {
    using namespace droidsx2::core::ps2;

    constexpr std::array<std::uint16_t, 8U> pixels{{
        0x0123U, 0x1456U, 0x2789U, 0x3ABCU,
        0x4DEFU, 0x5012U, 0x6345U, 0x7678U
    }};

    const auto runFormat = [&pixels](
        std::uint32_t psm,
        std::uint32_t sourceBlock,
        std::uint32_t destination,
        bool scratchpadDestination) {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);

        constexpr std::uint32_t bitbltbuf = 0xB2000500U;
        constexpr std::uint32_t trxpos = 0xB2000510U;
        constexpr std::uint32_t trxreg = 0xB2000520U;
        constexpr std::uint32_t trxdir = 0xB2000530U;
        constexpr std::uint32_t hwreg = 0xB2000540U;
        constexpr std::uint32_t busdir = 0xB2001040U;
        constexpr std::uint32_t dmacCtrl = 0xB000E000U;
        constexpr std::uint32_t dmacStat = 0xB000E010U;
        constexpr std::uint32_t vif1Stat = 0xB0003C00U;
        constexpr std::uint32_t vif1Madr = 0xB0009010U;
        constexpr std::uint32_t vif1Qwc = 0xB0009020U;
        constexpr std::uint32_t vif1Chcr = 0xB0009000U;

        const std::uint64_t uploadConfig =
            (static_cast<std::uint64_t>(sourceBlock) << 32U) |
            (1ULL << 48U) |
            (static_cast<std::uint64_t>(psm) << 56U);
        check(bus.write64(bitbltbuf, uploadConfig).succeeded(),
              "16-bit D1 setup configures the GS destination surface");
        check(bus.write64(trxpos, 0U).succeeded(),
              "16-bit D1 setup selects the upload origin");
        check(bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded(),
              "16-bit D1 setup selects eight pixels");
        check(bus.write64(trxdir, 0U).succeeded(),
              "16-bit D1 setup opens host-to-local transfer");

        std::array<std::uint64_t, 2U> expected{};
        for (std::size_t word = 0U; word < expected.size(); ++word) {
            for (std::uint32_t lane = 0U; lane < 4U; ++lane) {
                expected[word] |=
                    static_cast<std::uint64_t>(pixels[word * 4U + lane]) <<
                    (lane * 16U);
            }
            check(bus.write64(hwreg, expected[word]).succeeded(),
                  "16-bit D1 setup uploads four pixels through HWREG");
        }

        const std::uint64_t readbackConfig =
            static_cast<std::uint64_t>(sourceBlock) |
            (1ULL << 16U) |
            (static_cast<std::uint64_t>(psm) << 24U);
        check(bus.write64(bitbltbuf, readbackConfig).succeeded(),
              "BITBLTBUF selects the 16-bit readback source");
        check(bus.write64(trxpos, 0U).succeeded(),
              "TRXPOS selects the 16-bit readback origin");
        check(bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded(),
              "TRXREG selects eight 16-bit pixels");
        check(bus.write64(busdir, 1U).succeeded(),
              "BUSDIR routes the 16-bit readback toward the EE");

        const std::uint32_t dmaDestination = scratchpadDestination
            ? 0x80000000U : destination;
        check(bus.write32(dmacCtrl, 1U).succeeded() &&
                  bus.write32(vif1Madr, dmaDestination).succeeded() &&
                  bus.write32(vif1Qwc, 1U).succeeded() &&
                  bus.write32(vif1Chcr, EeDmac::kChcrStartMask).succeeded(),
              "D1 starts a single-quadword transfer for the 16-bit source");
        check(bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
              "VIF1 FDR selects FIFO-to-memory mode");

        std::uint32_t chcr = 0U;
        check(bus.read32(vif1Chcr, chcr).succeeded() &&
                  (chcr & EeDmac::kChcrStartMask) != 0U,
              "D1 waits until the GS local-to-host stream is armed");
        check(bus.write64(trxdir, 1U).succeeded(),
              "TRXDIR starts and releases the 16-bit local-to-host stream");

        std::uint64_t actualLow = 0U;
        std::uint64_t actualHigh = 0U;
        bool dataMatches = false;
        if (scratchpadDestination) {
            dataMatches =
                memory.read64(EeMemory::kScratchpadBase, actualLow) &&
                memory.read64(EeMemory::kScratchpadBase + 8U, actualHigh);
        } else {
            const std::uint32_t destinationVirtual = 0x80000000U | destination;
            dataMatches = bus.read128(
                destinationVirtual, actualLow, actualHigh).succeeded();
        }
        check(dataMatches && actualLow == expected[0U] &&
                  actualHigh == expected[1U],
              "D1 preserves all eight 16-bit pixels and their order in EE memory");
        check(bus.read32(vif1Chcr, chcr).succeeded() &&
                  (chcr & EeDmac::kChcrStartMask) == 0U,
              "D1 clears STR after the 16-bit readback quadword");
        std::uint32_t stat = 0U;
        check(bus.read32(dmacStat, stat).succeeded() &&
                  (stat & (1U << 1U)) != 0U,
              "16-bit D1 completion raises the channel-1 interrupt flag");
        check(bus.readGsLocalToHostQword(actualLow, actualHigh) == false,
              "16-bit GS readback stream is exhausted after D1");
        check(bus.write32(vif1Stat, 0U).succeeded(),
              "16-bit D1 test clears VIF1 FDR");
        check(bus.write64(busdir, 0U).succeeded(),
              "16-bit D1 test restores BUSDIR");
    };

    runFormat(hardware_data::gs::kPsmct16, 0x240U, 0x5000U, false);
    runFormat(hardware_data::gs::kPsmct16s, 0x260U, 0U, true);
}


void testVif1D1ScratchpadDestinationWrapsAt16KiB() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x3A0U;
    constexpr std::uint32_t scratchpadDestination = 0x80003FF0U;
    constexpr std::array<std::uint32_t, 8U> pixels{{
        0x10293847U, 0x213A4958U, 0x324B5A69U, 0x435C6B7AU,
        0x546D7C8BU, 0x657E8D9CU, 0x768F9EADU, 0x8790AFBEU
    }};
    constexpr std::array<std::uint64_t, 4U> packed{{
        pixels[0U] | (static_cast<std::uint64_t>(pixels[1U]) << 32U),
        pixels[2U] | (static_cast<std::uint64_t>(pixels[3U]) << 32U),
        pixels[4U] | (static_cast<std::uint64_t>(pixels[5U]) << 32U),
        pixels[6U] | (static_cast<std::uint64_t>(pixels[7U]) << 32U)
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "scratchpad-wrap readback configures an eight-pixel PSMCT32 upload");
    bool uploaded = true;
    for (const std::uint64_t word : packed) {
        uploaded = bus.write64(hwreg, word).succeeded() && uploaded;
    }
    check(uploaded, "scratchpad-wrap readback seeds all eight GS pixels");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded(),
          "scratchpad-wrap readback selects the GS source and EE bus direction");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr, scratchpadDestination).succeeded() &&
              bus.write32(vif1Qwc, 2U).succeeded() &&
              bus.write32(vif1Chcr, EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "D1 starts a two-QW readback at the final scratchpad quadword");
    std::uint32_t chcr = 0U;
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) != 0U,
          "D1 waits for the GS local-to-host stream before writing scratchpad");
    check(bus.write64(trxdir, 1U).succeeded(),
          "GS releases the waiting D1 scratchpad transfer");

    std::uint64_t firstLow = 0U;
    std::uint64_t firstHigh = 0U;
    std::uint64_t wrappedLow = 0U;
    std::uint64_t wrappedHigh = 0U;
    const bool firstRead =
        memory.read64(EeMemory::kScratchpadBase + 0x3FF0U, firstLow) &&
        memory.read64(EeMemory::kScratchpadBase + 0x3FF8U, firstHigh);
    const bool wrappedRead =
        memory.read64(EeMemory::kScratchpadBase, wrappedLow) &&
        memory.read64(EeMemory::kScratchpadBase + 8U, wrappedHigh);
    check(firstRead && firstLow == packed[0U] && firstHigh == packed[1U],
          "first D1 quadword lands at scratchpad offset 0x3FF0");
    check(wrappedRead && wrappedLow == packed[2U] && wrappedHigh == packed[3U],
          "second D1 quadword wraps to scratchpad offset zero");
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) == 0U,
          "D1 completes after crossing the 16 KiB scratchpad boundary");
    std::uint32_t stat = 0U;
    check(bus.read32(vif1Stat, stat).succeeded() &&
              (stat & hardware_data::ee::kVif1StatusFields[12].mask) == 0U,
          "scratchpad-wrap transfer drains the VIF1 reverse FIFO");
    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "scratchpad-wrap test restores the VIF1 and GS transfer directions");
}

void testVif1D1RejectsOutOfRangeDestinationWithoutConsumingFifo() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x3C0U;
    constexpr std::array<std::uint32_t, 4U> pixels{{
        0xA1029384U, 0xB213A495U, 0xC324B5A6U, 0xD435C6B7U
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 4U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "invalid-destination test configures a four-pixel PSMCT32 upload");
    const std::uint64_t packedLow =
        pixels[0U] | (static_cast<std::uint64_t>(pixels[1U]) << 32U);
    const std::uint64_t packedHigh =
        pixels[2U] | (static_cast<std::uint64_t>(pixels[3U]) << 32U);
    check(bus.write64(hwreg, packedLow).succeeded() &&
              bus.write64(hwreg, packedHigh).succeeded(),
          "invalid-destination test seeds one GS readback quadword");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded(),
          "invalid-destination test selects local-to-host source direction");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr,
                          hardware_data::memory::kEeRamBytes).succeeded() &&
              bus.write32(vif1Qwc, 1U).succeeded() &&
              bus.write32(vif1Chcr, EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "D1 starts with a destination immediately beyond EE main RAM");
    std::uint32_t chcr = 0U;
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) != 0U,
          "D1 remains armed while the GS source transfer is not yet active");

    check(bus.write64(trxdir, 1U).succeeded(),
          "GS activates the readback and lets D1 validate its destination");
    std::uint32_t stat = 0U;
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) == 0U,
          "D1 stops when the main-RAM destination is out of range");
    check(bus.read32(dmacStat, stat).succeeded() &&
              (stat & hardware_data::ee::kDmacStatusFields[3].mask) != 0U,
          "invalid D1 destination raises the DMAC bus-error flag");
    check(bus.read32(vif1Stat, stat).succeeded() &&
              ((stat & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) == 1U,
          "invalid destination leaves the source quadword in the VIF1 FIFO");
    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "invalid-destination test resets the VIF1 and GS transfer directions");
}

void testVif1ReverseFifoCapsAt16AndRefillsDuringD1() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x320U;
    constexpr std::uint32_t destination = 0x7000U;
    constexpr std::uint32_t pixelCount = 68U; // 17 quadwords of PSMCT32.
    std::array<std::uint32_t, pixelCount> pixels{};
    std::array<std::uint64_t, 17U> expectedLow{};
    std::array<std::uint64_t, 17U> expectedHigh{};

    for (std::uint32_t i = 0U; i < pixelCount; ++i) {
        pixels[i] = 0x10203040U ^ (i * 0x0103070BU);
    }

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (2ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded(),
          "large VIF1 reverse transfer selects a two-page GS target");
    check(bus.write64(trxpos, 0U).succeeded(),
          "large VIF1 reverse transfer selects the origin");
    check(bus.write64(trxreg, pixelCount | (1ULL << 32U)).succeeded(),
          "large VIF1 reverse transfer selects 68 PSMCT32 pixels");
    check(bus.write64(trxdir, 0U).succeeded(),
          "large VIF1 reverse transfer opens host-to-local mode");

    bool uploaded = true;
    for (std::uint32_t i = 0U; i < pixelCount; i += 2U) {
        const std::uint64_t word =
            pixels[i] | (static_cast<std::uint64_t>(pixels[i + 1U]) << 32U);
        uploaded = bus.write64(hwreg, word).succeeded() && uploaded;
    }
    check(uploaded, "large VIF1 reverse transfer uploads all 68 pixels");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (2ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded(),
          "large VIF1 reverse transfer selects its source surface");
    check(bus.write64(trxpos, 0U).succeeded(),
          "large VIF1 reverse transfer resets its source origin");
    check(bus.write64(busdir, 1U).succeeded(),
          "large VIF1 reverse transfer routes data toward the EE");

    // Prepare the device-to-memory DMA while the global DMAC is disabled.
    check(bus.write32(vif1Madr, destination).succeeded() &&
              bus.write32(vif1Qwc, 17U).succeeded() &&
              bus.write32(vif1Chcr, EeDmac::kChcrStartMask).succeeded(),
          "D1 prepares a 17-QW transfer while DMAC is disabled");
    check(bus.write32(vif1Stat,
                      hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "VIF1 selects FIFO-to-memory direction");
    check(bus.write64(trxdir, 1U).succeeded(),
          "GS begins producing the 17-QW local-to-host stream");

    std::uint32_t stat = 0U;
    check(bus.read32(vif1Stat, stat).succeeded() &&
              ((stat & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) ==
                  hardware_data::ee::kVif1FifoQwordCapacity,
          "VIF1_STAT.FQC reports the 16-QW reverse FIFO capacity");

    check(bus.write32(dmacCtrl, 1U).succeeded(),
          "enabling DMAC drains the reverse FIFO and refills its last slot");
    std::uint32_t chcr = 0U;
    check(bus.read32(vif1Chcr, chcr).succeeded() &&
              (chcr & EeDmac::kChcrStartMask) == 0U,
          "D1 completes all 17 QWs after refilling the FIFO");
    check(bus.read32(vif1Stat, stat).succeeded() &&
              (stat & hardware_data::ee::kVif1StatusFields[12].mask) == 0U,
          "VIF1_STAT.FQC reaches zero after D1 drains all data");

    bool allQwordsMatch = true;
    for (std::uint32_t qword = 0U; qword < 17U; ++qword) {
        const std::uint32_t pixel = qword * 4U;
        expectedLow[qword] =
            pixels[pixel] |
            (static_cast<std::uint64_t>(pixels[pixel + 1U]) << 32U);
        expectedHigh[qword] =
            pixels[pixel + 2U] |
            (static_cast<std::uint64_t>(pixels[pixel + 3U]) << 32U);
        std::uint64_t actualLow = 0U;
        std::uint64_t actualHigh = 0U;
        allQwordsMatch =
            bus.read128(0x80000000U | (destination + qword * 16U),
                        actualLow, actualHigh).succeeded() &&
            actualLow == expectedLow[qword] &&
            actualHigh == expectedHigh[qword] &&
            allQwordsMatch;
    }
    check(allQwordsMatch,
          "all 17 quadwords preserve pixel order across FIFO refill");

    check(bus.read32(dmacStat, stat).succeeded() && (stat & (1U << 1U)) != 0U,
          "large reverse transfer raises the VIF1 channel completion flag");
    check(bus.write32(vif1Stat, 0U).succeeded(),
          "large reverse transfer clears VIF1 FDR");
    check(bus.write64(busdir, 0U).succeeded(),
          "large reverse transfer restores BUSDIR");
}

void testVif1D1ReadbacksAllIndexedFormats() {
    using namespace droidsx2::core::ps2;

    constexpr std::array<std::uint8_t, 16U> psmt8Indices{{
        0x03U, 0x16U, 0x29U, 0x3CU, 0x4FU, 0x52U, 0x65U, 0x78U,
        0x8BU, 0x9EU, 0xA1U, 0xB4U, 0xC7U, 0xDAU, 0xEDU, 0xF0U
    }};
    constexpr std::array<std::uint8_t, 32U> psmt4Indices{{
        0x01U, 0x03U, 0x05U, 0x07U, 0x09U, 0x0BU, 0x0DU, 0x0FU,
        0x0EU, 0x0CU, 0x0AU, 0x08U, 0x06U, 0x04U, 0x02U, 0x00U,
        0x0FU, 0x0DU, 0x0BU, 0x09U, 0x07U, 0x05U, 0x03U, 0x01U,
        0x00U, 0x02U, 0x04U, 0x06U, 0x08U, 0x0AU, 0x0CU, 0x0EU
    }};

    const auto runIndexedFormat = [](
        std::uint32_t psm,
        std::uint32_t sourceBlock,
        const std::uint8_t* indices,
        std::uint32_t pixelCount,
        std::uint32_t bitsPerPixel,
        std::uint32_t destination) {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);

        constexpr std::uint32_t bitbltbuf = 0xB2000500U;
        constexpr std::uint32_t trxpos = 0xB2000510U;
        constexpr std::uint32_t trxreg = 0xB2000520U;
        constexpr std::uint32_t trxdir = 0xB2000530U;
        constexpr std::uint32_t hwreg = 0xB2000540U;
        constexpr std::uint32_t busdir = 0xB2001040U;
        constexpr std::uint32_t dmacCtrl = 0xB000E000U;
        constexpr std::uint32_t dmacStat = 0xB000E010U;
        constexpr std::uint32_t vif1Stat = 0xB0003C00U;
        constexpr std::uint32_t vif1Madr = 0xB0009010U;
        constexpr std::uint32_t vif1Qwc = 0xB0009020U;
        constexpr std::uint32_t vif1Chcr = 0xB0009000U;

        const std::uint64_t uploadConfig =
            (static_cast<std::uint64_t>(sourceBlock) << 32U) |
            (2ULL << 48U) |
            (static_cast<std::uint64_t>(psm) << 56U);
        check(bus.write64(bitbltbuf, uploadConfig).succeeded(),
              "indexed D1 setup configures a two-unit GS destination buffer");
        check(bus.write64(trxpos, 0U).succeeded(),
              "indexed D1 setup selects the aligned destination origin");
        check(bus.write64(trxreg,
                          static_cast<std::uint64_t>(pixelCount) |
                          (1ULL << 32U)).succeeded(),
              "indexed D1 setup selects one complete readback quadword");
        check(bus.write64(trxdir, 0U).succeeded(),
              "indexed D1 setup opens host-to-local upload");

        const std::uint32_t pixelsPerWord = 64U / bitsPerPixel;
        const std::uint32_t uploadWordCount = pixelCount / pixelsPerWord;
        bool uploadSucceeded = true;
        for (std::uint32_t wordIndex = 0U;
             wordIndex < uploadWordCount; ++wordIndex) {
            std::uint64_t word = 0U;
            for (std::uint32_t lane = 0U; lane < pixelsPerWord; ++lane) {
                const std::uint32_t pixelIndex =
                    wordIndex * pixelsPerWord + lane;
                const std::uint32_t shift = lane * bitsPerPixel;
                const std::uint32_t mask = (1U << bitsPerPixel) - 1U;
                word |= static_cast<std::uint64_t>(indices[pixelIndex] & mask)
                        << shift;
            }
            uploadSucceeded =
                bus.write64(hwreg, word).succeeded() && uploadSucceeded;
        }
        check(uploadSucceeded,
              "indexed D1 setup uploads every packed index through HWREG");

        const std::uint64_t readbackConfig =
            static_cast<std::uint64_t>(sourceBlock) |
            (2ULL << 16U) |
            (static_cast<std::uint64_t>(psm) << 24U);
        check(bus.write64(bitbltbuf, readbackConfig).succeeded(),
              "BITBLTBUF selects the indexed local-to-host source");
        check(bus.write64(trxpos, 0U).succeeded(),
              "TRXPOS selects the indexed source origin");
        check(bus.write64(busdir, 1U).succeeded(),
              "BUSDIR routes indexed GS data toward the EE");

        check(bus.write32(vif1Madr, destination).succeeded() &&
                  bus.write32(vif1Qwc, 1U).succeeded() &&
                  bus.write32(vif1Chcr, EeDmac::kChcrStartMask).succeeded(),
              "D1 starts a one-QW indexed readback before the GS is armed");
        check(bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
              "VIF1 FDR selects FIFO-to-memory mode for indexed data");
        check(bus.write64(trxdir, 1U).succeeded(),
              "TRXDIR=1 opens the indexed local-to-host stream");

        std::uint32_t stat = 0U;
        check(bus.read32(vif1Stat, stat).succeeded() &&
                  (stat & hardware_data::ee::kVif1StatusFields[11].mask) != 0U &&
                  ((stat & hardware_data::ee::kVif1StatusFields[12].mask) >>
                   hardware_data::ee::kVif1StatusFields[12].shift) == 1U,
              "VIF1_STAT reports FDR and one indexed QW available in FQC");

        // The device-to-RAM channel remains stalled while DMAC is disabled.
        std::uint32_t chcr = 0U;
        check(bus.read32(vif1Chcr, chcr).succeeded() &&
                  (chcr & EeDmac::kChcrStartMask) != 0U,
              "indexed D1 waits while the global DMA enable is clear");
        check(bus.write32(dmacCtrl, 1U).succeeded(),
              "enabling the DMAC resumes the indexed readback");

        std::uint64_t actualLow = 0U;
        std::uint64_t actualHigh = 0U;
        const std::uint32_t destinationVirtual = 0x80000000U | destination;
        check(bus.read128(destinationVirtual, actualLow, actualHigh).succeeded(),
              "indexed D1 destination quadword can be read from EE RAM");

        std::array<std::uint64_t, 2U> expected{};
        for (std::uint32_t pixel = 0U; pixel < pixelCount; ++pixel) {
            const std::uint32_t bitOffset = pixel * bitsPerPixel;
            const std::uint64_t mask = (1ULL << bitsPerPixel) - 1ULL;
            expected[bitOffset / 64U] |=
                (static_cast<std::uint64_t>(indices[pixel]) & mask) <<
                (bitOffset % 64U);
        }
        check(actualLow == expected[0U] && actualHigh == expected[1U],
              "indexed D1 preserves the exact byte/nibble order in EE RAM");
        check(bus.read32(vif1Chcr, chcr).succeeded() &&
                  (chcr & EeDmac::kChcrStartMask) == 0U,
              "indexed D1 clears STR after the readback quadword");
        check(bus.read32(dmacStat, stat).succeeded() &&
                  (stat & (1U << 1U)) != 0U,
              "indexed D1 completion raises the channel-1 interrupt");
        check(bus.readGsLocalToHostQword(actualLow, actualHigh) == false,
              "indexed GS readback stream is exhausted after one QW");
        check(bus.write32(vif1Stat, 0U).succeeded(),
              "indexed D1 test clears FDR");
        check(bus.write64(busdir, 0U).succeeded(),
              "indexed D1 test restores BUSDIR");
    };

    runIndexedFormat(
        hardware_data::gs::kPsmt8, 0x280U, psmt8Indices.data(),
        static_cast<std::uint32_t>(psmt8Indices.size()), 8U, 0x6000U);
    runIndexedFormat(
        hardware_data::gs::kPsmt4, 0x2A0U, psmt4Indices.data(),
        static_cast<std::uint32_t>(psmt4Indices.size()), 4U, 0x6020U);
    runIndexedFormat(
        hardware_data::gs::kPsmt8h, 0x2C0U, psmt8Indices.data(),
        static_cast<std::uint32_t>(psmt8Indices.size()), 8U, 0x6040U);
    runIndexedFormat(
        hardware_data::gs::kPsmt4hl, 0x2E0U, psmt4Indices.data(),
        static_cast<std::uint32_t>(psmt4Indices.size()), 4U, 0x6060U);
    runIndexedFormat(
        hardware_data::gs::kPsmt4hh, 0x300U, psmt4Indices.data(),
        static_cast<std::uint32_t>(psmt4Indices.size()), 4U, 0x6080U);
}


void testVif1D1DestinationChainConsumesPeripheralTags() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Tadr = 0xB0009030U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x440U;
    constexpr std::uint32_t destinationCnt = 0x5000U;
    constexpr std::uint32_t destinationCnts = 0x6000U;
    constexpr std::uint32_t destinationEnd = 0x7000U;

    std::array<std::uint32_t, 24U> streamPixels{};
    const auto makeTag = [](std::uint32_t qwc, std::uint32_t id,
                            std::uint32_t destination) noexcept {
        return static_cast<std::uint64_t>(qwc) |
            (static_cast<std::uint64_t>(id) << 28U) |
            (static_cast<std::uint64_t>(destination) << 32U);
    };
    const auto setQword = [&streamPixels](
        std::size_t index, std::uint64_t low, std::uint64_t high) {
        const std::size_t pixel = index * 4U;
        streamPixels[pixel] = static_cast<std::uint32_t>(low);
        streamPixels[pixel + 1U] = static_cast<std::uint32_t>(low >> 32U);
        streamPixels[pixel + 2U] = static_cast<std::uint32_t>(high);
        streamPixels[pixel + 3U] = static_cast<std::uint32_t>(high >> 32U);
    };

    constexpr std::uint64_t payloadCntLow = 0x1122334455667788ULL;
    constexpr std::uint64_t payloadCntHigh = 0x99AABBCCDDEEFF00ULL;
    constexpr std::uint64_t payloadCntsLow = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t payloadCntsHigh = 0xFEDCBA9876543210ULL;
    constexpr std::uint64_t payloadEndLow = 0x0F1E2D3C4B5A6978ULL;
    constexpr std::uint64_t payloadEndHigh = 0x8796A5B4C3D2E1F0ULL;

    setQword(0U, makeTag(1U, 0U, destinationCnt), 0xDEADBEEFCAFEBABEULL);
    setQword(1U, payloadCntLow, payloadCntHigh);
    setQword(2U, makeTag(1U, 1U, destinationCnts), 0x1020304050607080ULL);
    setQword(3U, payloadCntsLow, payloadCntsHigh);
    setQword(4U, makeTag(1U, 7U, destinationEnd), 0x8877665544332211ULL);
    setQword(5U, payloadEndLow, payloadEndHigh);

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 24U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "D1 destination-chain setup selects a 24-pixel PSMCT32 GS surface");

    bool uploaded = true;
    for (std::size_t pixel = 0U; pixel < streamPixels.size(); pixel += 2U) {
        const std::uint64_t word =
            streamPixels[pixel] |
            (static_cast<std::uint64_t>(streamPixels[pixel + 1U]) << 32U);
        uploaded = bus.write64(hwreg, word).succeeded() && uploaded;
    }
    check(uploaded,
          "GS local memory receives three peripheral tags and three payload QWs");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded(),
          "D1 destination-chain readback selects the GS source and reverse direction");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr, 0x1000U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Tadr, 0x8000U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "D1 starts destination-chain mode with peripheral-supplied tags");
    check(bus.write64(trxdir, 1U).succeeded(),
          "GS begins the tag-and-payload stream for destination-chain D1");

    std::uint64_t actualLow = 0U;
    std::uint64_t actualHigh = 0U;
    const bool cntMatches =
        bus.read128(0x80000000U | destinationCnt, actualLow, actualHigh).succeeded() &&
        actualLow == payloadCntLow && actualHigh == payloadCntHigh;
    check(cntMatches, "CNT directs its payload QW to the DMAtag.ADDR destination");
    const bool cntsMatches =
        bus.read128(0x80000000U | destinationCnts, actualLow, actualHigh).succeeded() &&
        actualLow == payloadCntsLow && actualHigh == payloadCntsHigh;
    check(cntsMatches, "CNTS directs its payload QW to its peripheral tag destination");
    const bool endMatches =
        bus.read128(0x80000000U | destinationEnd, actualLow, actualHigh).succeeded() &&
        actualLow == payloadEndLow && actualHigh == payloadEndHigh;
    check(endMatches, "END transfers its payload and terminates the destination chain");

    std::uint32_t value = 0U;
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "D1 clears STR after the END-tag payload");
    check(bus.read32(vif1Qwc, value).succeeded() && value == 0U,
          "D1 QWC reaches zero after the final destination-chain payload");
    check(bus.read32(vif1Madr, value).succeeded() &&
              value == destinationEnd + 16U,
          "D1 MADR follows the final peripheral destination");
    check(bus.read32(vif1Tadr, value).succeeded() && value == 0x8000U,
          "destination-chain mode leaves TADR untouched");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & (1U << hardware_data::ee::kEeDmaChannels[1].number)) != 0U &&
              (value & hardware_data::ee::kDmacStatusFields[3].mask) == 0U,
          "successful destination chain raises D1 completion without BEIS");
    check(bus.read32(vif1Stat, value).succeeded() &&
              (value & hardware_data::ee::kVif1StatusFields[12].mask) == 0U,
          "destination-chain D1 drains its peripheral tag and payload stream");

    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "destination-chain test restores the VIF1 and GS transfer directions");
}

void testVif1D1DestinationChainRejectsSourceChainTagIds() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x460U;
    constexpr std::uint32_t destination = 0x8000U;
    constexpr std::uint32_t unsupportedSourceTagId = 2U;
    constexpr std::uint64_t unsupportedTag =
        1ULL | (static_cast<std::uint64_t>(unsupportedSourceTagId) << 28U) |
        (static_cast<std::uint64_t>(destination) << 32U);
    constexpr std::uint64_t payloadLow = 0x123456789ABCDEF0ULL;
    constexpr std::uint64_t payloadHigh = 0x0FEDCBA987654321ULL;

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "unsupported-tag test configures two QWs in GS local memory");
    check(bus.write64(hwreg, unsupportedTag).succeeded() &&
              bus.write64(hwreg, 0xCAFEBABEDEADBEEFULL).succeeded() &&
              bus.write64(hwreg, payloadLow).succeeded() &&
              bus.write64(hwreg, payloadHigh).succeeded(),
          "unsupported-tag test uploads a source-chain tag followed by payload");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded(),
          "unsupported-tag test selects local-to-host source data");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "D1 begins destination-chain mode with an unsupported NEXT descriptor");
    check(bus.write64(trxdir, 1U).succeeded(),
          "GS releases the unsupported destination-chain descriptor");

    std::uint32_t value = 0U;
    std::uint64_t actualLow = 0U;
    std::uint64_t actualHigh = 0U;
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "D1 stops rather than interpreting NEXT as a destination-chain tag");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & hardware_data::ee::kDmacStatusFields[3].mask) != 0U,
          "unsupported destination-chain ID raises BEIS");
    check(bus.read32(vif1Stat, value).succeeded() &&
              ((value & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) == 1U,
          "rejecting a source-chain ID preserves the following payload QW");
    check(bus.read128(0x80000000U | destination, actualLow, actualHigh).succeeded() &&
              actualLow == 0U && actualHigh == 0U,
          "unsupported descriptor does not write its payload to EE memory");

    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "unsupported-tag test restores the VIF1 and GS transfer directions");
}


void testVif1D1DestinationChainTieIrqStopsAfterPayload() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x480U;
    constexpr std::uint32_t destination = 0x9000U;
    constexpr std::uint64_t firstTag =
        1ULL | (1ULL << 31U) |
        (static_cast<std::uint64_t>(destination) << 32U);
    constexpr std::uint64_t endTag =
        1ULL | (7ULL << 28U) |
        (static_cast<std::uint64_t>(destination + 0x100U) << 32U);
    constexpr std::uint64_t firstPayloadLow = 0x1122334455667788ULL;
    constexpr std::uint64_t firstPayloadHigh = 0x99AABBCCDDEEFF00ULL;
    constexpr std::uint64_t secondPayloadLow = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t secondPayloadHigh = 0xFEDCBA9876543210ULL;
    constexpr std::array<std::uint64_t, 8U> stream{{
        firstTag, 0U,
        firstPayloadLow, firstPayloadHigh,
        endTag, 0U,
        secondPayloadLow, secondPayloadHigh
    }};
    constexpr std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 16U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "TIE/IRQ test allocates four PSMCT32 readback QWs");

    bool uploaded = true;
    for (const std::uint64_t half : stream) {
        uploaded = bus.write64(hwreg, half).succeeded() && uploaded;
    }
    check(uploaded,
          "TIE/IRQ test uploads the four tag-and-payload QWs in low/high order");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded(),
          "TIE/IRQ test selects the GS readback source");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr, 0x1000U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          hardware_data::ee::kDmaChcrFields[4].mask |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "D1 starts destination-chain mode with TIE enabled");
    check(bus.write64(trxdir, 1U).succeeded(),
          "GS releases the TIE/IRQ descriptor and payload stream");

    std::uint64_t actualLow = 0U;
    std::uint64_t actualHigh = 0U;
    check(bus.read128(0x80000000U | destination, actualLow, actualHigh).succeeded() &&
              actualLow == firstPayloadLow && actualHigh == firstPayloadHigh,
          "D1 writes the tagged payload before honoring TIE/IRQ");
    check(bus.read128(0x80000000U | (destination + 0x100U),
                      actualLow, actualHigh).succeeded() &&
              actualLow == 0U && actualHigh == 0U,
          "D1 does not process the following END payload after TIE/IRQ");
    std::uint32_t value = 0U;
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "TIE plus tag IRQ ends D1 after the current QWC");
    check(bus.read32(vif1Stat, value).succeeded() &&
              ((value & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) == 2U,
          "TIE/IRQ leaves the following tag and payload QWs in the VIF1 FIFO");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & (1U << hardware_data::ee::kEeDmaChannels[1].number)) != 0U,
          "TIE/IRQ latches the VIF1 DMA completion flag");

    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "TIE/IRQ test restores the VIF1 and GS transfer directions");
}


void testVif1D1DestinationChainIgnoresTagIrqWhenTieDisabled() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x4A0U;
    constexpr std::uint32_t destination = 0xA000U;
    constexpr std::uint64_t firstTag =
        1ULL | (1ULL << 31U) |
        (static_cast<std::uint64_t>(destination) << 32U);
    constexpr std::uint64_t endTag =
        1ULL | (7ULL << 28U) |
        (static_cast<std::uint64_t>(destination + 0x100U) << 32U);
    constexpr std::uint64_t firstPayloadLow = 0x1122334455667788ULL;
    constexpr std::uint64_t firstPayloadHigh = 0x99AABBCCDDEEFF00ULL;
    constexpr std::uint64_t secondPayloadLow = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t secondPayloadHigh = 0xFEDCBA9876543210ULL;
    constexpr std::array<std::uint64_t, 8U> stream{{
        firstTag, 0U,
        firstPayloadLow, firstPayloadHigh,
        endTag, 0U,
        secondPayloadLow, secondPayloadHigh
    }};
    constexpr std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 16U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "IRQ-without-TIE test allocates four PSMCT32 readback QWs");

    bool uploaded = true;
    for (const std::uint64_t half : stream) {
        uploaded = bus.write64(hwreg, half).succeeded() && uploaded;
    }
    check(uploaded,
          "IRQ-without-TIE test uploads the four tag-and-payload QWs in low/high order");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded(),
          "IRQ-without-TIE test selects the GS readback source");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr, 0x1000U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "D1 starts destination-chain mode with TIE disabled");
    check(bus.write64(trxdir, 1U).succeeded(),
          "GS releases the IRQ without TIE descriptor and payload stream");

    std::uint64_t actualLow = 0U;
    std::uint64_t actualHigh = 0U;
    check(bus.read128(0x80000000U | destination, actualLow, actualHigh).succeeded() &&
              actualLow == firstPayloadLow && actualHigh == firstPayloadHigh,
          "D1 writes the first tagged payload while TIE is disabled");
    check(bus.read128(0x80000000U | (destination + 0x100U),
                      actualLow, actualHigh).succeeded() &&
              actualLow == secondPayloadLow && actualHigh == secondPayloadHigh,
          "IRQ without TIE allows the following END payload to be transferred");
    std::uint32_t value = 0U;
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "D1 ends only after the later END tag when TIE is disabled");
    check(bus.read32(vif1Madr, value).succeeded() &&
              value == destination + 0x110U,
          "D1 MADR advances through the second tag payload before END completion");
    check(bus.read32(vif1Qwc, value).succeeded() && value == 0U,
          "D1 QWC reaches zero only after the END-tag payload");
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrTagInterruptMask) == 0U,
          "the regression keeps CHCR.TIE disabled for both tags");
    check(bus.read32(vif1Stat, value).succeeded() &&
              ((value & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) == 0U,
          "IRQ without TIE allows the chain to drain both tags and payloads");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & (1U << hardware_data::ee::kEeDmaChannels[1].number)) != 0U,
          "IRQ without TIE latches the VIF1 DMA completion flag");

    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "IRQ-without-TIE test restores the VIF1 and GS transfer directions");
}


void testVif1D1DestinationChainTransfersInitialQwcBeforeFirstTag() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Tadr = 0xB0009030U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x4A0U;
    constexpr std::uint32_t initialDestination = 0x3000U;
    constexpr std::uint32_t cntDestination = 0x4000U;
    constexpr std::uint32_t endDestination = 0x5000U;

    constexpr std::uint64_t initialLow = 0x1111222233334444ULL;
    constexpr std::uint64_t initialHigh = 0xAAAABBBBCCCCDDDDULL;
    constexpr std::uint64_t cntLow = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t cntHigh = 0xFEDCBA9876543210ULL;
    constexpr std::uint64_t endLow = 0x1020304050607080ULL;
    constexpr std::uint64_t endHigh = 0x8877665544332211ULL;

    const auto makeTag = [](std::uint32_t qwc, std::uint32_t id,
                            std::uint32_t destination) noexcept {
        return static_cast<std::uint64_t>(qwc) |
            (static_cast<std::uint64_t>(id) << 28U) |
            (static_cast<std::uint64_t>(destination) << 32U);
    };
    const std::array<std::uint64_t, 10U> stream{{
        initialLow, initialHigh,
        makeTag(1U, 0U, cntDestination), 0U,
        cntLow, cntHigh,
        makeTag(1U, 7U, endDestination), 0U,
        endLow, endHigh
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 20U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "initial-QWC chain test configures five PSMCT32 QWs");
    bool uploaded = true;
    for (const std::uint64_t half : stream) {
        uploaded = bus.write64(hwreg, half).succeeded() && uploaded;
    }
    check(uploaded,
          "initial-QWC chain test uploads initial data, two tags and two payloads");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded(),
          "initial-QWC chain test selects local-to-host GS data");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr, initialDestination).succeeded() &&
              bus.write32(vif1Qwc, 1U).succeeded() &&
              bus.write32(vif1Tadr, 0x8000U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded(),
          "D1 starts destination-chain mode with one initial MADR/QWC block");
    check(bus.write64(trxdir, 1U).succeeded(),
          "GS begins the initial block followed by the peripheral tag stream");

    std::uint64_t low = 0U;
    std::uint64_t high = 0U;
    const auto matches = [&memory](std::uint32_t address,
                                   std::uint64_t expectedLow,
                                   std::uint64_t expectedHigh) {
        std::uint64_t actualLow = 0U;
        std::uint64_t actualHigh = 0U;
        return memory.read64(address, actualLow) &&
            memory.read64(address + 8U, actualHigh) &&
            actualLow == expectedLow && actualHigh == expectedHigh;
    };
    check(matches(initialDestination, initialLow, initialHigh),
          "D1 transfers the programmed initial QWC before reading any tag");
    check(matches(cntDestination, cntLow, cntHigh),
          "D1 reads CNT only after the initial QWC block completes");
    check(matches(endDestination, endLow, endHigh),
          "D1 transfers the END payload after the initial QWC block");
    std::uint32_t value = 0U;
    check(bus.read32(vif1Madr, value).succeeded() &&
              value == endDestination + 16U,
          "D1 MADR reflects the END payload destination");
    check(bus.read32(vif1Qwc, value).succeeded() && value == 0U,
          "D1 QWC reaches zero after the final END payload");
    check(bus.read32(vif1Tadr, value).succeeded() && value == 0x8000U,
          "destination-chain processing does not fetch descriptors through TADR");
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "D1 completes after the END payload");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & (1U << hardware_data::ee::kEeDmaChannels[1].number)) != 0U &&
              (value & hardware_data::ee::kDmacStatusFields[3].mask) == 0U,
          "initial-QWC destination chain completes without BEIS");
    check(bus.read32(vif1Stat, value).succeeded() &&
              (value & hardware_data::ee::kVif1StatusFields[12].mask) == 0U,
          "initial-QWC destination chain drains all tag and payload QWs");

    (void)low;
    (void)high;
    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "initial-QWC chain test restores VIF1 and GS directions");
}

void testVif1D1DestinationChainRejectsInvalidDestinationWithoutConsumingPayload() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x4C0U;
    constexpr std::uint32_t invalidDestination =
        static_cast<std::uint32_t>(hardware_data::memory::kEeRamBytes);
    constexpr std::uint64_t tag =
        1ULL | (7ULL << 28U) |
        (static_cast<std::uint64_t>(invalidDestination) << 32U);
    constexpr std::uint64_t payloadLow = 0x123456789ABCDEF0ULL;
    constexpr std::uint64_t payloadHigh = 0x0FEDCBA987654321ULL;
    const std::array<std::uint64_t, 4U> stream{{tag, 0U, payloadLow, payloadHigh}};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "invalid-destination chain configures one tag and one payload QW");
    bool uploaded = true;
    for (const std::uint64_t half : stream) {
        uploaded = bus.write64(hwreg, half).succeeded() && uploaded;
    }
    check(uploaded,
          "invalid-destination chain uploads a descriptor and its payload");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded() &&
              bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded() &&
              bus.write64(trxdir, 1U).succeeded(),
          "D1 processes an END tag with a misaligned main-RAM destination");

    std::uint32_t value = 0U;
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "invalid chain destination stops D1");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & hardware_data::ee::kDmacStatusFields[3].mask) != 0U,
          "invalid chain destination raises BEIS");
    check(bus.read32(vif1Stat, value).succeeded() &&
              ((value & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) == 1U,
          "invalid chain destination preserves the payload in the VIF1 FIFO");
    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "invalid-destination chain test restores VIF1 and GS directions");
}

void testVif1D1DestinationChainRejectsMisalignedDestinationWithoutConsumingPayload() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x4C0U;
    constexpr std::uint32_t misalignedDestination = 0x1008U;
    constexpr std::uint64_t tag =
        1ULL | (7ULL << 28U) |
        (static_cast<std::uint64_t>(misalignedDestination) << 32U);
    constexpr std::uint64_t payloadLow = 0x123456789ABCDEF0ULL;
    constexpr std::uint64_t payloadHigh = 0x0FEDCBA987654321ULL;
    const std::array<std::uint64_t, 4U> stream{{tag, 0U, payloadLow, payloadHigh}};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 8U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "misaligned-destination chain configures one tag and one payload QW");
    bool uploaded = true;
    for (const std::uint64_t half : stream) {
        uploaded = bus.write64(hwreg, half).succeeded() && uploaded;
    }
    check(uploaded,
          "misaligned-destination chain uploads a descriptor and its payload");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded() &&
              bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded() &&
              bus.write64(trxdir, 1U).succeeded(),
          "D1 processes an END tag with an invalid main-RAM destination");

    std::uint32_t value = 0U;
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "misaligned chain destination stops D1");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & hardware_data::ee::kDmacStatusFields[3].mask) != 0U,
          "misaligned chain destination raises BEIS");
    check(bus.read32(vif1Stat, value).succeeded() &&
              ((value & hardware_data::ee::kVif1StatusFields[12].mask) >>
               hardware_data::ee::kVif1StatusFields[12].shift) == 1U,
          "misaligned chain destination preserves the payload in the VIF1 FIFO");
    check(bus.read32(vif1Madr, value).succeeded() &&
              value == misalignedDestination,
          "misaligned chain destination remains visible in MADR after BEIS");
    check(bus.read32(vif1Qwc, value).succeeded() && value == 1U,
          "misaligned chain destination preserves the pending QWC");
    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "misaligned-destination chain test restores VIF1 and GS directions");
}

void testVif1D1DestinationChainWrapsScratchpad() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x4E0U;
    constexpr std::uint32_t scratchpadDestination = 0x80003FF0U;
    constexpr std::uint64_t tag =
        2ULL | (7ULL << 28U) |
        (static_cast<std::uint64_t>(scratchpadDestination) << 32U);
    constexpr std::uint64_t firstLow = 0x1122334455667788ULL;
    constexpr std::uint64_t firstHigh = 0x99AABBCCDDEEFF00ULL;
    constexpr std::uint64_t secondLow = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t secondHigh = 0xFEDCBA9876543210ULL;
    const std::array<std::uint64_t, 6U> stream{{
        tag, 0U, firstLow, firstHigh, secondLow, secondHigh
    }};

    const std::uint64_t uploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, uploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 12U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "scratchpad-chain test configures three PSMCT32 QWs");
    bool uploaded = true;
    for (const std::uint64_t half : stream) {
        uploaded = bus.write64(hwreg, half).succeeded() && uploaded;
    }
    check(uploaded,
          "scratchpad-chain test uploads its END tag and two payload QWs");

    const std::uint64_t readbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, readbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded() &&
              bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded() &&
              bus.write64(trxdir, 1U).succeeded(),
          "D1 runs an END tag directed to the final scratchpad QW");

    std::uint64_t firstActualLow = 0U;
    std::uint64_t firstActualHigh = 0U;
    std::uint64_t wrappedActualLow = 0U;
    std::uint64_t wrappedActualHigh = 0U;
    const bool firstRead =
        memory.read64(EeMemory::kScratchpadBase + 0x3FF0U, firstActualLow) &&
        memory.read64(EeMemory::kScratchpadBase + 0x3FF8U, firstActualHigh);
    const bool wrappedRead =
        memory.read64(EeMemory::kScratchpadBase, wrappedActualLow) &&
        memory.read64(EeMemory::kScratchpadBase + 8U, wrappedActualHigh);
    check(firstRead && firstActualLow == firstLow && firstActualHigh == firstHigh,
          "first destination-chain payload lands at scratchpad offset 0x3FF0");
    check(wrappedRead && wrappedActualLow == secondLow &&
              wrappedActualHigh == secondHigh,
          "second destination-chain payload wraps to scratchpad offset zero");

    std::uint32_t value = 0U;
    check(bus.read32(vif1Madr, value).succeeded() &&
              value == 0x80000010U,
          "D1 MADR wraps in scratchpad after the two-QW destination block");
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "scratchpad destination-chain completes after END");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & hardware_data::ee::kDmacStatusFields[3].mask) == 0U,
          "scratchpad destination-chain completes without BEIS");
    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "scratchpad-chain test restores VIF1 and GS directions");
}


void testVif1D1DestinationChainStallsAndResumesAfterSourceUnderrun() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t bitbltbuf = 0xB2000500U;
    constexpr std::uint32_t trxpos = 0xB2000510U;
    constexpr std::uint32_t trxreg = 0xB2000520U;
    constexpr std::uint32_t trxdir = 0xB2000530U;
    constexpr std::uint32_t hwreg = 0xB2000540U;
    constexpr std::uint32_t busdir = 0xB2001040U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t vif1Stat = 0xB0003C00U;
    constexpr std::uint32_t vif1Madr = 0xB0009010U;
    constexpr std::uint32_t vif1Qwc = 0xB0009020U;
    constexpr std::uint32_t vif1Chcr = 0xB0009000U;
    constexpr std::uint32_t sourceBlock = 0x520U;
    constexpr std::uint32_t resumeSourceBlock = 0x540U;
    constexpr std::uint32_t destination = 0x10000U;
    constexpr std::uint32_t payloadQwordsInitiallyAvailable = 17U;
    constexpr std::uint32_t totalPayloadQwords = 18U;
    constexpr std::uint64_t finalPayloadLow = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t finalPayloadHigh = 0xFEDCBA9876543210ULL;

    const auto makeTag = [](std::uint32_t qwc, std::uint32_t id,
                            std::uint32_t target) noexcept {
        return static_cast<std::uint64_t>(qwc) |
            (static_cast<std::uint64_t>(id) << 28U) |
            (static_cast<std::uint64_t>(target) << 32U);
    };
    const std::uint64_t tag = makeTag(totalPayloadQwords, 7U, destination);
    std::array<std::uint64_t, 2U * (payloadQwordsInitiallyAvailable + 1U)> firstSource{};
    firstSource[0U] = tag;
    firstSource[1U] = 0U;

    std::array<std::uint64_t, totalPayloadQwords> expectedLow{};
    std::array<std::uint64_t, totalPayloadQwords> expectedHigh{};
    for (std::uint32_t i = 0U; i < payloadQwordsInitiallyAvailable; ++i) {
        expectedLow[i] = 0x1020304050607080ULL ^
            (static_cast<std::uint64_t>(i) * 0x0101010101010101ULL);
        expectedHigh[i] = 0x8877665544332211ULL ^
            (static_cast<std::uint64_t>(i) * 0x0011223344556677ULL);
        firstSource[2U + i * 2U] = expectedLow[i];
        firstSource[3U + i * 2U] = expectedHigh[i];
    }
    expectedLow[totalPayloadQwords - 1U] = finalPayloadLow;
    expectedHigh[totalPayloadQwords - 1U] = finalPayloadHigh;

    const std::uint64_t firstUploadConfig =
        (static_cast<std::uint64_t>(sourceBlock) << 32U) |
        (2ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(bitbltbuf, firstUploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg,
                          (payloadQwordsInitiallyAvailable + 1U) * 4U |
                          (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded(),
          "destination-chain underrun test configures one tag and 17 payload QWs");
    bool firstUploadOk = true;
    for (const std::uint64_t half : firstSource) {
        firstUploadOk = bus.write64(hwreg, half).succeeded() && firstUploadOk;
    }
    check(firstUploadOk,
          "destination-chain underrun test uploads its descriptor and first 17 QWs");

    const std::uint64_t firstReadbackConfig =
        static_cast<std::uint64_t>(sourceBlock) |
        (2ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, firstReadbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded() &&
              bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(vif1Madr, 0x2000U).succeeded() &&
              bus.write32(vif1Qwc, 0U).succeeded() &&
              bus.write32(vif1Chcr,
                          (1U << hardware_data::ee::kDmaChcrFields[1].shift) |
                          EeDmac::kChcrStartMask).succeeded() &&
              bus.write32(vif1Stat,
                          hardware_data::ee::kVif1StatusFields[11].mask).succeeded() &&
              bus.write64(trxdir, 1U).succeeded(),
          "D1 consumes the first part of a destination-chain block");

    std::uint32_t value = 0U;
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) != 0U,
          "D1 remains active when the peripheral source runs out before QWC");
    check(bus.read32(vif1Qwc, value).succeeded() &&
              value == totalPayloadQwords - payloadQwordsInitiallyAvailable,
          "D1 preserves the one remaining QW count during source underrun");
    check(bus.read32(vif1Madr, value).succeeded() &&
              value == destination + payloadQwordsInitiallyAvailable * 16U,
          "D1 MADR stops exactly after the last available payload QW");
    check(bus.read32(vif1Stat, value).succeeded() &&
              (value & hardware_data::ee::kVif1StatusFields[12].mask) == 0U,
          "D1 waits with an empty VIF1 reverse FIFO rather than raising BEIS");

    bool firstPayloadsMatch = true;
    for (std::uint32_t i = 0U; i < payloadQwordsInitiallyAvailable; ++i) {
        std::uint64_t actualLow = 0U;
        std::uint64_t actualHigh = 0U;
        const std::uint32_t address = destination + i * 16U;
        firstPayloadsMatch = memory.read64(address, actualLow) &&
            memory.read64(address + 8U, actualHigh) &&
            actualLow == expectedLow[i] && actualHigh == expectedHigh[i] &&
            firstPayloadsMatch;
    }
    check(firstPayloadsMatch,
          "all payload QWs available before the underrun reach their destinations");

    // Refill a separate GS surface while D1 remains armed. This resumes the
    // stalled peripheral stream without rewriting CHCR, MADR or QWC.
    const std::uint64_t resumeUploadConfig =
        (static_cast<std::uint64_t>(resumeSourceBlock) << 32U) |
        (1ULL << 48U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 56U);
    check(bus.write64(busdir, 0U).succeeded() &&
              bus.write64(bitbltbuf, resumeUploadConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(trxreg, 4U | (1ULL << 32U)).succeeded() &&
              bus.write64(trxdir, 0U).succeeded() &&
              bus.write64(hwreg, finalPayloadLow).succeeded() &&
              bus.write64(hwreg, finalPayloadHigh).succeeded(),
          "a second GS surface receives the final QW needed to resume D1");

    const std::uint64_t resumeReadbackConfig =
        static_cast<std::uint64_t>(resumeSourceBlock) |
        (1ULL << 16U) |
        (static_cast<std::uint64_t>(hardware_data::gs::kPsmct32) << 24U);
    check(bus.write64(bitbltbuf, resumeReadbackConfig).succeeded() &&
              bus.write64(trxpos, 0U).succeeded() &&
              bus.write64(busdir, 1U).succeeded() &&
              bus.write64(trxdir, 1U).succeeded(),
          "the resumed GS source releases one more QW to the waiting D1 channel");

    std::uint64_t finalActualLow = 0U;
    std::uint64_t finalActualHigh = 0U;
    const bool finalMatches =
        memory.read64(destination + (totalPayloadQwords - 1U) * 16U,
                      finalActualLow) &&
        memory.read64(destination + (totalPayloadQwords - 1U) * 16U + 8U,
                      finalActualHigh) &&
        finalActualLow == finalPayloadLow &&
        finalActualHigh == finalPayloadHigh;
    check(finalMatches,
          "the final QW is delivered at the preserved MADR after the stall");

    check(bus.read32(vif1Qwc, value).succeeded() && value == 0U,
          "resumed destination-chain QWC reaches zero");
    check(bus.read32(vif1Madr, value).succeeded() &&
              value == destination + totalPayloadQwords * 16U,
          "resumed destination-chain MADR advances after the final QW");
    check(bus.read32(vif1Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "D1 completes the END tag after the stalled payload resumes");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & (1U << hardware_data::ee::kEeDmaChannels[1].number)) != 0U &&
              (value & hardware_data::ee::kDmacStatusFields[3].mask) == 0U,
          "source-underrun recovery completes D1 without BEIS");
    check(bus.write32(vif1Stat, 0U).succeeded() &&
              bus.write64(busdir, 0U).succeeded(),
          "source-underrun test restores VIF1 and GS directions");
}

void testGifDmaChannel2NormalTransfer() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00002000U;
    constexpr std::uint64_t gifTag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);
    constexpr std::uint64_t gsPayload = 0x1122334455667788ULL;
    check(memory.write64(source, gifTag) &&
              memory.write64(source + 8U, 0xEU) &&
              memory.write64(source + 16U, gsPayload) &&
              memory.write64(source + 24U, 0x60U),
          "seed EE RAM with a two-QW GIF A+D packet");

    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t dmacEnableWrite = 0xB000F590U;
    constexpr std::uint32_t gifChcr = 0xB000A000U;
    constexpr std::uint32_t gifMadr = 0xB000A010U;
    constexpr std::uint32_t gifQwc = 0xB000A020U;

    check(bus.write32(dmacCtrl, 1U).succeeded(),
          "enable the EE DMAC");
    check(bus.write32(dmacEnableWrite, 1U << 16U).succeeded(),
          "temporarily disable the DMAC master gate");
    check(bus.write32(gifMadr, source).succeeded() &&
              bus.write32(gifQwc, 2U).succeeded(),
          "program GIF DMA source and QWC");
    check(bus.write32(gifChcr, (1U << 0U) | (1U << 8U)).succeeded(),
          "start channel 2 in normal EE-to-GIF mode");

    std::uint32_t value = 0U;
    check(bus.read32(gifChcr, value).succeeded() && (value & (1U << 8U)) != 0U,
          "GIF DMA remains pending while the global master gate is disabled");
    check(bus.dmacUnit().gifMadr() == source &&
              bus.dmacUnit().gifQwc() == 2U,
          "a gated GIF transfer does not consume source QWs");

    check(bus.write32(dmacEnableWrite, 0U).succeeded(),
          "re-enable the DMAC master gate and resume pending transfers");
    check(!bus.dmacUnit().gifTransferActive() &&
              bus.dmacUnit().gifMadr() == source + 32U &&
              bus.dmacUnit().gifQwc() == 0U,
          "normal GIF DMA advances MADR and drains QWC to zero");
    check(bus.read32(gifChcr, value).succeeded() && (value & (1U << 8U)) == 0U,
          "normal GIF DMA clears CHCR.STR on completion");
    check(bus.gifUnit().adWriteCount() == 1U &&
              bus.gifUnit().lastAdRegister() == 0x60U &&
              bus.gifUnit().lastAdValue() == gsPayload,
          "DMA Path 3 feeds the GIF A+D packet into the existing GS callback");
    check(bus.read32(dmacStat, value).succeeded() && (value & (1U << 2U)) != 0U,
          "GIF DMA completion latches channel 2 in DMAC_STAT");

    check(bus.write32(dmacStat, 1U << 2U).succeeded() &&
              bus.read32(dmacStat, value).succeeded() && (value & (1U << 2U)) == 0U,
          "DMAC_STAT clears the channel completion flag with write-one-to-clear");
}

void testGifDmaRegListDispatchesGsRegisters() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00003000U;
    constexpr std::uint64_t regListTag =
        1ULL | (1ULL << 15U) | (1ULL << 58U) | (2ULL << 60U);
    constexpr std::uint64_t firstRegisterValue = 0x0123456789ABCDEFULL;
    constexpr std::uint64_t secondRegisterValue = 0xFEDCBA9876543210ULL;

    check(memory.write64(source, regListTag) &&
              memory.write64(source + 8U, 0x76U) &&
              memory.write64(source + 16U, firstRegisterValue) &&
              memory.write64(source + 24U, secondRegisterValue),
          "seed a Path-3 REGLIST packet with TEX0_1 and TEX0_2 descriptors");

    check(bus.write32(0xB000E000U, 1U).succeeded() &&
              bus.write32(0xB000A010U, source).succeeded() &&
              bus.write32(0xB000A020U, 2U).succeeded() &&
              bus.write32(0xB000A000U, 0x101U).succeeded(),
          "start normal GIF DMA carrying a two-register REGLIST packet");

    std::uint64_t firstRead = 0U;
    std::uint64_t firstHigh = 0U;
    std::uint64_t secondRead = 0U;
    std::uint64_t secondHigh = 0U;
    check(bus.read128(0xB2000060U, firstRead, firstHigh).succeeded() &&
              bus.read128(0xB2000070U, secondRead, secondHigh).succeeded() &&
              firstRead == firstRegisterValue &&
              secondRead == secondRegisterValue,
          "REGLIST descriptor TEX0_1/TEX0_2 update their separate 16-byte GS register slots");
    check(!bus.dmacUnit().gifTransferActive() &&
              bus.dmacUnit().gifQwc() == 0U &&
              bus.gifUnit().adWriteCount() == 0U,
          "Path-3 REGLIST DMA completes without being miscounted as PACKED A+D");
}

void testGifDmaPhysicalAddressAliasMask() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t physicalSource = 0x00002000U;
    constexpr std::uint32_t dmaAddressAlias = 0x20002000U;
    constexpr std::uint64_t gifTag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);
    constexpr std::uint64_t payload = 0x76543210FEDCBA98ULL;
    writeDmaTestQword(
        memory, physicalSource, gifTag, 0xEU,
        "seed an A+D GIFtag at the normalized EE RAM address");
    writeDmaTestQword(
        memory, physicalSource + 16U, payload, 0x60U,
        "seed the payload at the normalized EE RAM address");

    check(bus.write32(0xB000E000U, 1U).succeeded() &&
              bus.write32(0xB000A010U, dmaAddressAlias).succeeded() &&
              bus.write32(0xB000A020U, 2U).succeeded() &&
              bus.write32(0xB000A000U, 0x101U).succeeded(),
          "start normal GIF DMA through a high-bit physical address alias");

    check(!bus.dmacUnit().gifTransferActive() &&
              bus.dmacUnit().gifMadr() == dmaAddressAlias + 32U &&
              bus.dmacUnit().gifQwc() == 0U,
          "EE DMA applies the physical bus mask before reading RAM");
    check(bus.gifUnit().adWriteCount() == 1U &&
              bus.gifUnit().lastAdRegister() == 0x60U &&
              bus.gifUnit().lastAdValue() == payload,
          "aliased DMA address delivers the same GIF packet as its physical address");
    std::uint32_t status = 0U;
    check(bus.read32(0xB000E010U, status).succeeded() &&
              (status & EeDmac::kBusErrorInterruptMask) == 0U,
          "a valid normalized DMA alias does not raise a bus error");
}

void testGifDmaInvalidSourceRaisesBusError() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    check(bus.write32(0xB000E000U, 1U).succeeded(),
          "enable DMAC before testing an invalid source address");
    check(bus.write32(0xB000A010U, 0x03000000U).succeeded() &&
              bus.write32(0xB000A020U, 1U).succeeded() &&
              bus.write32(0xB000A000U, 0x101U).succeeded(),
          "start a GIF DMA from outside the mapped EE RAM");
    std::uint32_t value = 0U;
    check(bus.read32(0xB000E010U, value).succeeded() &&
              (value & EeDmac::kBusErrorInterruptMask) != 0U,
          "invalid physical DMA source latches DMAC bus-error status");
    check(bus.read32(0xB000A000U, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "invalid source aborts GIF DMA and clears CHCR.STR");
}

void testGifDmaPathArbitrationAndFifoBackpressure() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00004000U;
    constexpr std::uint64_t path3Tag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);
    constexpr std::uint64_t gsPayload = 0xAABBCCDDEEFF0011ULL;
    check(memory.write64(source, path3Tag) &&
              memory.write64(source + 8U, 0xEU) &&
              memory.write64(source + 16U, gsPayload) &&
              memory.write64(source + 24U, 0x60U),
          "seed Path-3 source QWs while Path 2 owns the GIF");

    constexpr std::uint32_t gifFifo = 0xB0006000U;
    constexpr std::uint32_t gifControl = 0xB0003000U;
    constexpr std::uint32_t gifChcr = 0xB000A000U;
    constexpr std::uint32_t gifMadr = 0xB000A010U;
    constexpr std::uint32_t gifQwc = 0xB000A020U;
    constexpr std::uint32_t dmacCtrl = 0xB000E000U;

    const std::uint64_t path2Tag = 1ULL | (1ULL << 60U);
    check(bus.write128(gifFifo, path2Tag, 0xEU).succeeded() &&
              bus.gifUnit().path2Active(),
          "Path 2 takes ownership with a non-EOP GIFtag");
    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(gifMadr, source).succeeded() &&
              bus.write32(gifQwc, 2U).succeeded() &&
              bus.write32(gifChcr, 0x101U).succeeded(),
          "start Path-3 DMA while Path 2 is active");
    check(bus.dmacUnit().gifTransferActive() &&
              bus.dmacUnit().gifMadr() == source &&
              bus.dmacUnit().gifQwc() == 2U,
          "Path-3 DMA waits without consuming a QW while Path 2 owns the GIF");

    check(bus.write128(gifFifo, 0x123456789ABCDEF0ULL, 0U).succeeded(),
          "Path 2 finishes the payload of its first tag");
    check(bus.write128(gifFifo, 1ULL << 15U | 1ULL << 60U, 0U).succeeded(),
          "Path 2 EOP releases GIF ownership");
    check(!bus.dmacUnit().gifTransferActive() &&
              bus.dmacUnit().gifMadr() == source + 32U &&
              bus.gifUnit().lastAdRegister() == 0x60U &&
              bus.gifUnit().lastAdValue() == gsPayload,
          "pending Path-3 DMA resumes after Path-2 EOP and completes");

    // Pause the GIF to fill its shared 16-QW FIFO and force DMA backpressure.
    constexpr std::uint32_t backpressureSource = 0x00005000U;
    for (std::uint32_t qword = 0U; qword < 18U; ++qword) {
        const std::uint64_t low = qword == 17U
            ? ((1ULL << 15U) | (1ULL << 60U))
            : 0U;
        check(memory.write64(backpressureSource + qword * 16U, low) &&
                  memory.write64(backpressureSource + qword * 16U + 8U, 0U),
              "seed an 18-QW DMA test block with an EOP tag at its end");
    }
    check(bus.write32(gifControl, 1U << 3U).succeeded(),
          "pause GIF consumption before testing Path-3 FIFO pressure");
    check(bus.write32(gifMadr, backpressureSource).succeeded() &&
              bus.write32(gifQwc, 18U).succeeded() &&
              bus.write32(gifChcr, 0x101U).succeeded(),
          "start an 18-QW GIF DMA into the paused FIFO");
    check(bus.gifUnit().fifoQwordCount() == GifUnit::kFifoCapacityQwords &&
              bus.dmacUnit().gifTransferActive() &&
              bus.dmacUnit().gifQwc() == 2U,
          "DMA stops at the 16-QW FIFO capacity without losing source progress");
    check(bus.write32(gifControl, 0U).succeeded(),
          "unpause GIF and drain queued Path-3 data");
    check(!bus.dmacUnit().gifTransferActive() &&
              bus.dmacUnit().gifQwc() == 0U &&
              bus.dmacUnit().gifMadr() == backpressureSource + 18U * 16U &&
              bus.gifUnit().fifoQwordCount() == 0U,
          "GIF FIFO drain resumes and completes the remaining two DMA QWs");
}


void writeDmaTestQword(
    droidsx2::core::ps2::EeMemory& memory,
    std::uint32_t address,
    std::uint64_t low,
    std::uint64_t high,
    const char* description) {
    check(memory.write64(address, low) &&
              memory.write64(address + 8U, high),
          description);
}

void writeDmaTestTag(
    droidsx2::core::ps2::EeMemory& memory,
    std::uint32_t address,
    std::uint16_t qwc,
    std::uint8_t id,
    std::uint32_t dataAddress,
    bool irq = false) {
    const std::uint32_t header =
        static_cast<std::uint32_t>(qwc) |
        (static_cast<std::uint32_t>(id) << 28U) |
        (irq ? 0x80000000U : 0U);
    const std::uint64_t low =
        static_cast<std::uint64_t>(dataAddress) << 32U | header;
    writeDmaTestQword(
        memory, address, low, 0U, "write a DMA chain tag into EE RAM");
}

void writeGifTestPacket(
    droidsx2::core::ps2::EeMemory& memory,
    std::uint32_t address,
    std::uint64_t payload,
    const char* description) {
    constexpr std::uint64_t gifTag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);
    writeDmaTestQword(memory, address, gifTag, 0xEU,
                      "seed a Path-3 EOP A+D GIFtag");
    writeDmaTestQword(memory, address + 16U, payload, 0x60U, description);
}

void configureGsHostToLocalTransfer(
    droidsx2::core::ps2::EeMemoryBus& bus,
    std::uint32_t basePointer,
    std::uint32_t bufferWidthPages,
    std::uint32_t destinationX,
    std::uint32_t destinationY,
    std::uint32_t width,
    std::uint32_t height,
    std::uint32_t pixelStorageMode = 0U) {
    const std::uint64_t bitbltbuf =
        (static_cast<std::uint64_t>(basePointer & 0x3FFFU) << 32U) |
        (static_cast<std::uint64_t>(bufferWidthPages & 0x3FU) << 48U) |
        (static_cast<std::uint64_t>(pixelStorageMode & 0x3FU) << 56U);
    const std::uint64_t trxpos =
        (static_cast<std::uint64_t>(destinationX & 0x7FFU) << 32U) |
        (static_cast<std::uint64_t>(destinationY & 0x7FFU) << 48U);
    const std::uint64_t trxreg =
        static_cast<std::uint64_t>(width & 0x0FFFU) |
        (static_cast<std::uint64_t>(height & 0x0FFFU) << 32U);

    check(bus.write64(0xB2000500U, bitbltbuf).succeeded(),
          "configure GS BITBLTBUF destination for host-to-local transfer");
    check(bus.write64(0xB2000510U, trxpos).succeeded(),
          "configure GS TRXPOS destination coordinates");
    check(bus.write64(0xB2000520U, trxreg).succeeded(),
          "configure GS TRXREG transfer dimensions");
    check(bus.write64(0xB2000530U, 0U).succeeded(),
          "start GS host-to-local transfer with TRXDIR");
}

void testGifImageUploadPath2Psmct32PageWrap() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    // The 4x2 rectangle crosses the 64x32 page edge and the 4 MiB
    // local-memory boundary. DBW=2 defines the horizontal page pitch.
    configureGsHostToLocalTransfer(bus, 0x3FFFU, 2U, 62U, 31U, 4U, 2U);

    constexpr std::uint64_t imageTag =
        2ULL | (1ULL << 15U) | (2ULL << 58U);
    constexpr std::uint64_t firstLow = 0x2222222211111111ULL;
    constexpr std::uint64_t firstHigh = 0x4444444433333333ULL;
    constexpr std::uint64_t secondLow = 0x6666666655555555ULL;
    constexpr std::uint64_t secondHigh = 0x8888888877777777ULL;

    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "Path-2 accepts an IMAGE tag for an eight-pixel PSMCT32 upload");
    check(bus.write128(0xB0006000U, firstLow, firstHigh).succeeded() &&
              bus.write128(0xB0006000U, secondLow, secondHigh).succeeded(),
          "Path-2 forwards two complete image payload QWs to the GS");

    const std::uint32_t expected[8] = {
        0x11111111U, 0x22222222U, 0x33333333U, 0x44444444U,
        0x55555555U, 0x66666666U, 0x77777777U, 0x88888888U
    };
    for (std::uint32_t row = 0U; row < 2U; ++row) {
        for (std::uint32_t column = 0U; column < 4U; ++column) {
            std::uint32_t actual = 0U;
            check(bus.readGsLocalMemoryPsmct32(
                      0x3FFFU, 2U, 62U + column, 31U + row, actual) &&
                      actual == expected[row * 4U + column],
                  "PSMCT32 image upload preserves pixel order across page and VRAM wrap");
        }
    }
    check(bus.gsImageTransferPixelsRemaining() == 0U &&
              bus.gifUnit().path2Format() == GifUnit::Path2Format::Idle,
          "IMAGE completes eight transfer pixels and consumes padded payload words");
}

void testGifImageUploadPath3DmaPsmct32() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    configureGsHostToLocalTransfer(bus, 11U, 1U, 5U, 7U, 2U, 2U);

    constexpr std::uint32_t source = 0x00012000U;
    constexpr std::uint64_t imageTag =
        1ULL | (1ULL << 15U) | (2ULL << 58U);
    constexpr std::uint64_t payloadLow = 0x2222222211111111ULL;
    constexpr std::uint64_t payloadHigh = 0x4444444433333333ULL;
    writeDmaTestQword(
        memory, source, imageTag, 0U, "seed a Path-3 IMAGE tag");
    writeDmaTestQword(
        memory, source + 16U, payloadLow, payloadHigh,
        "seed the Path-3 IMAGE payload qword");

    check(bus.write32(0xB000E000U, 1U).succeeded() &&
              bus.write32(0xB000A010U, source).succeeded() &&
              bus.write32(0xB000A020U, 2U).succeeded() &&
              bus.write32(0xB000A000U, 0x101U).succeeded(),
          "start normal channel-2 DMA for a Path-3 IMAGE packet");

    const std::uint32_t expected[4] = {
        0x11111111U, 0x22222222U, 0x33333333U, 0x44444444U
    };
    for (std::uint32_t row = 0U; row < 2U; ++row) {
        for (std::uint32_t column = 0U; column < 2U; ++column) {
            std::uint32_t actual = 0U;
            check(bus.readGsLocalMemoryPsmct32(
                      11U, 1U, 5U + column, 7U + row, actual) &&
                      actual == expected[row * 2U + column],
                  "DMAC Path-3 IMAGE data reaches the corresponding GS local-memory pixels");
        }
    }
    check(!bus.dmacUnit().gifTransferActive() &&
              bus.gsImageTransferPixelsRemaining() == 0U,
          "Path-3 DMA and the four-pixel GS transfer both complete");
}

void testGifImageUploadPath2Psmct16PageAndVramWrap() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    // PSMCT16 uses 64x64 pages. This 4x3 region crosses both page axes
    // and wraps page addresses at the 4 MiB VRAM boundary.
    configureGsHostToLocalTransfer(
        bus, 0x3FFFU, 2U, 63U, 63U, 4U, 3U,
        hardware_data::gs::kPsmct16);

    constexpr std::uint64_t imageTag =
        2ULL | (1ULL << 15U) | (2ULL << 58U);
    constexpr std::uint64_t firstPayloadLow =
        0x1104ULL << 48U | 0x1103ULL << 32U |
        0x1102ULL << 16U | 0x1101ULL;
    constexpr std::uint64_t firstPayloadHigh =
        0x1108ULL << 48U | 0x1107ULL << 32U |
        0x1106ULL << 16U | 0x1105ULL;
    constexpr std::uint64_t secondPayloadLow = 0x110CULL << 48U |
        0x110BULL << 32U | 0x110AULL << 16U | 0x1109ULL;
    constexpr std::uint64_t secondPayloadHigh = 0xEEEEEEEEEEEEEEEEULL;

    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "Path-2 accepts a two-QW IMAGE tag for twelve PSMCT16 pixels");
    check(bus.write128(
              0xB0006000U, firstPayloadLow, firstPayloadHigh).succeeded() &&
              bus.write128(
                  0xB0006000U, secondPayloadLow, secondPayloadHigh).succeeded(),
          "Path-2 carries the PSMCT16 pixel stream continuously across GIF QWs");

    const std::uint16_t expected[12] = {
        0x1101U, 0x1102U, 0x1103U, 0x1104U,
        0x1105U, 0x1106U, 0x1107U, 0x1108U,
        0x1109U, 0x110AU, 0x110BU, 0x110CU
    };
    for (std::uint32_t row = 0U; row < 3U; ++row) {
        for (std::uint32_t column = 0U; column < 4U; ++column) {
            std::uint16_t actual = 0U;
            check(bus.readGsLocalMemoryPsmct16(
                      0x3FFFU, 2U, 63U + column, 63U + row, actual) &&
                      actual == expected[row * 4U + column],
                  "PSMCT16 upload preserves halfword order across page and VRAM wrap");
        }
    }
    check(bus.gsImageTransferPixelsRemaining() == 0U &&
              bus.gifUnit().path2Format() == GifUnit::Path2Format::Idle,
          "twelve-pixel PSMCT16 transfer completes and ignores trailing QW padding");
}

void testGifImageUploadPath2Psmct24ContinuousBitstream() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    configureGsHostToLocalTransfer(bus, 0x3FFFU, 2U, 63U, 31U, 2U, 1U);
    constexpr std::uint64_t seedTag =
        1ULL | (1ULL << 15U) | (2ULL << 58U);
    check(bus.write128(0xB0006000U, seedTag, 0U).succeeded() &&
              bus.write128(0xB0006000U, 0xAA123456U, 0U).succeeded(),
          "seed the PSMCT24 target with a nonzero upper byte");

    // Twenty-four RGB24 pixels occupy 72 bytes and span five 128-bit GIF QWs.
    configureGsHostToLocalTransfer(
        bus, 0x3FFFU, 2U, 63U, 31U, 8U, 3U,
        hardware_data::gs::kPsmct24);
    constexpr std::uint64_t imageTag =
        5ULL | (1ULL << 15U) | (2ULL << 58U);
    std::uint32_t expected[24]{};
    std::uint8_t packed[80]{};
    for (std::uint32_t index = 0U; index < 24U; ++index) {
        expected[index] = 0x030201U + index * 0x030303U;
        packed[index * 3U] = static_cast<std::uint8_t>(expected[index]);
        packed[index * 3U + 1U] =
            static_cast<std::uint8_t>(expected[index] >> 8U);
        packed[index * 3U + 2U] =
            static_cast<std::uint8_t>(expected[index] >> 16U);
    }
    for (std::uint32_t index = 72U; index < 80U; ++index) {
        packed[index] = 0xEEU;
    }
    const auto makeQword = [&packed](std::uint32_t byteOffset,
                                     std::uint64_t& low,
                                     std::uint64_t& high) {
        low = 0U;
        high = 0U;
        for (std::uint32_t index = 0U; index < 8U; ++index) {
            low |= static_cast<std::uint64_t>(packed[byteOffset + index]) <<
                   (index * 8U);
            high |= static_cast<std::uint64_t>(packed[byteOffset + 8U + index]) <<
                    (index * 8U);
        }
    };
    std::uint64_t qwordLow[5]{};
    std::uint64_t qwordHigh[5]{};
    for (std::uint32_t qword = 0U; qword < 5U; ++qword) {
        makeQword(qword * 16U, qwordLow[qword], qwordHigh[qword]);
    }

    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "Path-2 accepts a five-QW PSMCT24 IMAGE tag");
    bool payloadAccepted = true;
    for (std::uint32_t qword = 0U; qword < 5U; ++qword) {
        payloadAccepted = bus.write128(
            0xB0006000U, qwordLow[qword], qwordHigh[qword]).succeeded() &&
            payloadAccepted;
    }
    check(payloadAccepted,
          "PSMCT24 payload keeps its partial pixel aligned across all GIF QWs");

    for (std::uint32_t row = 0U; row < 3U; ++row) {
        for (std::uint32_t column = 0U; column < 8U; ++column) {
            std::uint32_t pixel = 0U;
            check(bus.readGsLocalMemoryPsmct24(
                      0x3FFFU, 2U, 63U + column, 31U + row, pixel) &&
                      pixel == expected[row * 8U + column],
                  "PSMCT24 upload reconstructs packed RGB bytes in pixel order");
        }
    }

    std::uint32_t preserved = 0U;
    check(bus.readGsLocalMemoryPsmct32(
              0x3FFFU, 2U, 63U, 31U, preserved) &&
              preserved == 0xAA030201U,
          "PSMCT24 writes RGB24 and preserves the destination's upper byte");
    check(bus.gsImageTransferPixelsRemaining() == 0U &&
              bus.gifUnit().path2Format() == GifUnit::Path2Format::Idle,
          "PSMCT24 completes twenty-four pixels and ignores trailing GIF padding bytes");
}

void testGifImageUploadPath2Psmt8PageAndVramWrap() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    // PSMT8 DBW counts 64-pixel units, so DBW=4 yields two 128-pixel pages
    // per row. This rectangle crosses both page axes and wraps 4 MiB of VRAM.
    configureGsHostToLocalTransfer(
        bus, 0x3FFFU, 4U, 126U, 63U, 8U, 4U,
        hardware_data::gs::kPsmt8);

    constexpr std::uint64_t imageTag =
        2ULL | (1ULL << 15U) | (2ULL << 58U);
    std::uint8_t expected[32]{};
    std::uint64_t payloadLow[2]{};
    std::uint64_t payloadHigh[2]{};
    for (std::uint32_t index = 0U; index < 32U; ++index) {
        expected[index] = static_cast<std::uint8_t>(0x40U + index);
        const std::uint32_t qword = index / 16U;
        const std::uint32_t byteInQword = index % 16U;
        if (byteInQword < 8U) {
            payloadLow[qword] |=
                static_cast<std::uint64_t>(expected[index]) <<
                (byteInQword * 8U);
        } else {
            payloadHigh[qword] |=
                static_cast<std::uint64_t>(expected[index]) <<
                ((byteInQword - 8U) * 8U);
        }
    }

    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "Path-2 accepts a two-QW PSMT8 IMAGE tag");
    check(bus.write128(
              0xB0006000U, payloadLow[0], payloadHigh[0]).succeeded() &&
              bus.write128(
                  0xB0006000U, payloadLow[1], payloadHigh[1]).succeeded(),
          "Path-2 unpacks sixteen 8-bit texture indices from each GIF QW");

    for (std::uint32_t row = 0U; row < 4U; ++row) {
        for (std::uint32_t column = 0U; column < 8U; ++column) {
            std::uint8_t actual = 0U;
            check(bus.readGsLocalMemoryPsmt8(
                      0x3FFFU, 4U, 126U + column, 63U + row, actual) &&
                      actual == expected[row * 8U + column],
                  "PSMT8 upload preserves index order across pages and VRAM wrap");
        }
    }
    check(bus.gsImageTransferPixelsRemaining() == 0U &&
              bus.gifUnit().path2Format() == GifUnit::Path2Format::Idle,
          "PSMT8 transfer completes all thirty-two indices");
}

void testGifImageUploadPath2Psmt4PageAndVramWrap() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    // PSMT4 DBW is in 64-pixel units. DBW=4 gives two 128-pixel pages
    // per row. This rectangle crosses both page axes and wraps 4 MiB of VRAM.
    configureGsHostToLocalTransfer(
        bus, 0x3FFFU, 4U, 124U, 126U, 8U, 4U,
        hardware_data::gs::kPsmt4);

    constexpr std::uint64_t imageTag =
        1ULL | (1ULL << 15U) | (2ULL << 58U);
    std::uint8_t expected[32]{};
    std::uint64_t payloadLow = 0U;
    std::uint64_t payloadHigh = 0U;
    for (std::uint32_t index = 0U; index < 32U; ++index) {
        expected[index] = static_cast<std::uint8_t>(
            (index * 7U + (index / 8U) * 3U + 1U) & 0x0FU);
        const std::uint32_t byteIndex = index / 2U;
        const std::uint32_t shift = (index & 1U) * 4U;
        const std::uint8_t packed = static_cast<std::uint8_t>(
            expected[index] << shift);
        if (byteIndex < 8U) {
            payloadLow |= static_cast<std::uint64_t>(packed) <<
                          (byteIndex * 8U);
        } else {
            payloadHigh |= static_cast<std::uint64_t>(packed) <<
                           ((byteIndex - 8U) * 8U);
        }
    }

    check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
          "Path-2 accepts a one-QW PSMT4 IMAGE tag for thirty-two pixels");
    check(bus.write128(
              0xB0006000U, payloadLow, payloadHigh).succeeded(),
          "Path-2 unpacks thirty-two 4-bit indices from one GIF QW");

    for (std::uint32_t row = 0U; row < 4U; ++row) {
        for (std::uint32_t column = 0U; column < 8U; ++column) {
            std::uint8_t actual = 0U;
            check(bus.readGsLocalMemoryPsmt4(
                      0x3FFFU, 4U, 124U + column, 126U + row, actual) &&
                      actual == expected[row * 8U + column],
                  "PSMT4 upload preserves nibble order across page and VRAM wrap");
        }
    }
    check(bus.gsImageTransferPixelsRemaining() == 0U &&
              bus.gifUnit().path2Format() == GifUnit::Path2Format::Idle,
          "PSMT4 transfer completes all thirty-two 4-bit indices");
}

void testPsmt4RejectsInvalidTransferAlignment() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint64_t imageTag =
        1ULL | (1ULL << 15U) | (2ULL << 58U);

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        configureGsHostToLocalTransfer(
            bus, 4U, 4U, 2U, 0U, 8U, 1U, hardware_data::gs::kPsmt4);
        check(bus.write128(0xB0006000U, imageTag, 0U).succeeded() &&
                  bus.write128(0xB0006000U, 0x1111111111111111ULL,
                               0x2222222222222222ULL).succeeded(),
              "GIF consumes a PSMT4 payload with unaligned destination X");
        std::uint8_t index = 0xFFU;
        check(bus.readGsLocalMemoryPsmt4(4U, 4U, 2U, 0U, index) &&
                  index == 0U && bus.gsImageTransferPixelsRemaining() == 0U,
              "PSMT4 destination X not divisible by four does not start an upload");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        configureGsHostToLocalTransfer(
            bus, 4U, 4U, 4U, 0U, 7U, 1U, hardware_data::gs::kPsmt4);
        check(bus.write128(0xB0006000U, imageTag, 0U).succeeded() &&
                  bus.write128(0xB0006000U, 0x3333333333333333ULL,
                               0x4444444444444444ULL).succeeded(),
              "GIF consumes a PSMT4 payload with invalid transfer width");
        check(bus.gsImageTransferPixelsRemaining() == 0U,
              "PSMT4 width not divisible by eight is rejected");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        configureGsHostToLocalTransfer(
            bus, 4U, 3U, 4U, 0U, 8U, 1U, hardware_data::gs::kPsmt4);
        check(bus.write128(0xB0006000U, imageTag, 0U).succeeded() &&
                  bus.write128(0xB0006000U, 0x5555555555555555ULL,
                               0x6666666666666666ULL).succeeded(),
              "GIF consumes a PSMT4 payload with odd DBW");
        check(bus.gsImageTransferPixelsRemaining() == 0U,
              "odd PSMT4 DBW is rejected before a transfer starts");
    }
}

void testPsmt4SwizzleRoundTripsOneCompleteBlock() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory localMemory;
    std::uint8_t expected[16][32]{};

    // Exercise the complete 32x16 block repeatedly with independent nibble
    // patterns. This catches aliasing as well as read/write asymmetry.
    for (std::uint32_t pass = 0U; pass < 16U; ++pass) {
        std::uint32_t randomState = 0x9E3779B9U + pass * 0x1021U;
        for (std::uint32_t y = 0U; y < 16U; ++y) {
            for (std::uint32_t x = 0U; x < 32U; ++x) {
                randomState = randomState * 1664525U + 1013904223U;
                expected[y][x] = static_cast<std::uint8_t>(
                    (randomState >> 28U) & 0x0FU);
                check(localMemory.writePsmt4Pixel(
                          0U, 2U, x, y, expected[y][x]),
                      "PSMT4 writes all 512 indices in a complete block");
            }
        }

        for (std::uint32_t y = 0U; y < 16U; ++y) {
            for (std::uint32_t x = 0U; x < 32U; ++x) {
                std::uint8_t actual = 0U;
                check(localMemory.readPsmt4Pixel(
                          0U, 2U, x, y, actual) &&
                          actual == expected[y][x],
                      "PSMT4 swizzle round-trips every index in a complete block");
            }
        }
    }
}

void testPsmt4NibbleWritesPreserveAdjacentLane() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory localMemory;
    // These coordinates map to nibble offsets 0 and 1 in the same byte.
    check(localMemory.writePsmt4Pixel(0U, 2U, 0U, 0U, 0x0AU) &&
              localMemory.writePsmt4Pixel(0U, 2U, 4U, 2U, 0x05U),
          "PSMT4 writes both nibble lanes without rejecting valid coordinates");

    std::uint32_t word = 0U;
    check(localMemory.readPsmct32Pixel(0U, 1U, 0U, 0U, word) &&
              word == 0x0000005AU,
          "PSMT4 nibble writes preserve the neighboring lane in shared GS VRAM");
}

void testPsmt8RejectsInvalidTransferAlignment() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint64_t imageTag =
        1ULL | (1ULL << 15U) | (2ULL << 58U);

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        configureGsHostToLocalTransfer(
            bus, 4U, 4U, 3U, 0U, 8U, 1U, hardware_data::gs::kPsmt8);
        check(bus.write128(0xB0006000U, imageTag, 0U).succeeded(),
              "GIF can consume a PSMT8 tag with unaligned destination geometry");
        check(bus.write128(0xB0006000U, 0x1111111111111111ULL,
                           0x2222222222222222ULL).succeeded(),
              "GIF consumes the invalid PSMT8 payload without crashing");
        std::uint8_t index = 0xFFU;
        check(bus.readGsLocalMemoryPsmt8(4U, 4U, 3U, 0U, index) && index == 0U &&
                  bus.gsImageTransferPixelsRemaining() == 0U,
              "odd PSMT8 destination X does not start a local-memory upload");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        configureGsHostToLocalTransfer(
            bus, 4U, 4U, 2U, 0U, 7U, 1U, hardware_data::gs::kPsmt8);
        check(bus.write128(0xB0006000U, imageTag, 0U).succeeded() &&
                  bus.write128(0xB0006000U, 0x3333333333333333ULL,
                               0x4444444444444444ULL).succeeded(),
              "GIF consumes a PSMT8 payload with invalid transfer width");
        check(bus.gsImageTransferPixelsRemaining() == 0U,
              "PSMT8 width not divisible by eight is rejected");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        configureGsHostToLocalTransfer(
            bus, 4U, 3U, 2U, 0U, 8U, 1U, hardware_data::gs::kPsmt8);
        check(bus.write128(0xB0006000U, imageTag, 0U).succeeded() &&
                  bus.write128(0xB0006000U, 0x5555555555555555ULL,
                               0x6666666666666666ULL).succeeded(),
              "GIF consumes a PSMT8 payload with odd DBW");
        check(bus.gsImageTransferPixelsRemaining() == 0U,
              "odd PSMT8 DBW is rejected before a transfer starts");
    }
}

void testPsmt8SwizzleRoundTripsOneCompleteBlock() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory localMemory;

    for (std::uint32_t y = 0U; y < 16U; ++y) {
        for (std::uint32_t x = 0U; x < 16U; ++x) {
            const auto value = static_cast<std::uint8_t>(y * 16U + x);
            check(localMemory.writePsmt8Pixel(0U, 2U, x, y, value),
                  "PSMT8 writes every coordinate in a complete 16x16 block");
        }
    }

    for (std::uint32_t y = 0U; y < 16U; ++y) {
        for (std::uint32_t x = 0U; x < 16U; ++x) {
            std::uint8_t actual = 0U;
            const auto expected = static_cast<std::uint8_t>(y * 16U + x);
            check(localMemory.readPsmt8Pixel(0U, 2U, x, y, actual) &&
                      actual == expected,
                  "PSMT8 swizzle has unique, stable storage for all 256 indices in a block");
        }
    }
}

void testPsmt8ByteLanesAliasGsWordStorage() {
    using namespace droidsx2::core::ps2;
    GsLocalMemory localMemory;
    check(localMemory.writePsmt8Pixel(0U, 2U, 0U, 0U, 0x11U) &&
              localMemory.writePsmt8Pixel(0U, 2U, 1U, 0U, 0x22U) &&
              localMemory.writePsmt8Pixel(0U, 2U, 0U, 1U, 0x33U) &&
              localMemory.writePsmt8Pixel(0U, 2U, 2U, 0U, 0x44U),
          "PSMT8 writes individual byte lanes inside GS local-memory words");

    std::uint32_t word = 0U;
    check(localMemory.readPsmct32Pixel(0U, 1U, 0U, 0U, word) &&
              word == 0x00000011U,
          "PSMT8 coordinate (0,0) aliases the first byte of CT32 word zero");
    check(localMemory.readPsmct32Pixel(0U, 1U, 1U, 0U, word) &&
              word == 0x00000022U,
          "PSMT8 coordinate (1,0) aliases the first byte of CT32 word one");
    check(localMemory.readPsmct32Pixel(0U, 1U, 0U, 1U, word) &&
              word == 0x00000033U,
          "PSMT8 coordinate (0,1) aliases the first byte of CT32 word two");
    check(localMemory.readPsmct32Pixel(0U, 1U, 2U, 0U, word) &&
              word == 0x00000044U,
          "PSMT8 coordinate (2,0) aliases the first byte of CT32 word four");
}

void testGifDmaChainScratchpadSourceWrap() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t tagAddress = 0x00010000U;
    constexpr std::uint32_t scratchpadSource = 0x80003FF0U;
    constexpr std::uint64_t gifTag =
        1ULL | (1ULL << 15U) | (1ULL << 60U);
    constexpr std::uint64_t gsPayload = 0xC0DEC0DE11223344ULL;

    writeDmaTestTag(
        memory, tagAddress, 2U, 0U, scratchpadSource);
    check(memory.write64(EeMemory::kScratchpadBase + 0x3FF0U, gifTag) &&
              memory.write64(EeMemory::kScratchpadBase + 0x3FF8U, 0xEU) &&
              memory.write64(EeMemory::kScratchpadBase, gsPayload) &&
              memory.write64(EeMemory::kScratchpadBase + 8U, 0x60U),
          "seed a two-QW GIF packet across the scratchpad wrap boundary");

    check(bus.write32(0xB000E000U, 1U).succeeded() &&
              bus.write32(0xB000A030U, tagAddress).succeeded() &&
              bus.write32(0xB000A000U, 0x105U).succeeded(),
          "start a GIF REFE chain whose data source is the SPR scratchpad");

    std::uint32_t value = 0U;
    check(!bus.dmacUnit().gifTransferActive(),
          "scratchpad-backed REFE packet completes without a bus error");
    check(bus.gifUnit().adWriteCount() == 1U &&
              bus.gifUnit().lastAdRegister() == 0x60U &&
              bus.gifUnit().lastAdValue() == gsPayload,
          "scratchpad wrap feeds the next source QW into GIF Path 3");
    check(bus.dmacUnit().gifMadr() == 0x80000010U &&
              bus.dmacUnit().gifQwc() == 0U,
          "SPR MADR wraps at 16 KiB while preserving the SPR address flag");
    check(bus.read32(0xB000A000U, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "scratchpad-backed chain clears CHCR.STR at REFE completion");
}

void testGifDmaChainTagsCallReturnAndRefsStall() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    // CNT -> NEXT -> REF -> CALL -> RET -> REFS -> END.
    writeDmaTestTag(memory, 0x00008000U, 2U, 1U, 0U);
    writeGifTestPacket(memory, 0x00008010U, 0x1111111111111111ULL,
                       "seed inline CNT packet");
    writeDmaTestTag(memory, 0x00008030U, 2U, 2U, 0x00009000U);
    writeGifTestPacket(memory, 0x00008040U, 0x2222222222222222ULL,
                       "seed inline NEXT packet");
    writeDmaTestTag(memory, 0x00009000U, 2U, 3U, 0x0000A000U);
    writeDmaTestTag(memory, 0x00009010U, 2U, 5U, 0x0000B000U);
    writeGifTestPacket(memory, 0x00009020U, 0x3333333333333333ULL,
                       "seed inline CALL packet");
    writeDmaTestTag(memory, 0x0000B000U, 2U, 6U, 0U);
    writeGifTestPacket(memory, 0x0000B010U, 0x4444444444444444ULL,
                       "seed inline RET packet");
    writeDmaTestTag(memory, 0x00009040U, 2U, 4U, 0x0000C000U);
    writeGifTestPacket(memory, 0x0000A000U, 0x5555555555555555ULL,
                       "seed external REF packet");
    writeGifTestPacket(memory, 0x0000C000U, 0x6666666666666666ULL,
                       "seed external REFS packet");
    writeDmaTestTag(memory, 0x00009050U, 2U, 7U, 0U);
    writeGifTestPacket(memory, 0x00009060U, 0x7777777777777777ULL,
                       "seed inline END packet");

    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStadr = 0xB000E060U;
    constexpr std::uint32_t gifChcr = 0xB000A000U;
    constexpr std::uint32_t gifTadr = 0xB000A030U;
    constexpr std::uint32_t gifAsr0 = 0xB000A040U;
    constexpr std::uint32_t gifAsr1 = 0xB000A050U;

    check(bus.write32(dmacCtrl, 0x81U).succeeded(),
          "enable DMAC and select GIF as the stall-control destination");
    check(bus.write32(dmacStadr, 0x0000C010U).succeeded(),
          "set STADR below the end of the REFS packet");
    check(bus.write32(gifTadr, 0x00008000U).succeeded(),
          "initialize the GIF chain tag address");
    check(bus.write32(gifChcr, 0x105U).succeeded(),
          "start channel 2 in chained EE-to-GIF mode");

    std::uint32_t value = 0U;
    check(bus.read32(gifTadr, value).succeeded() && value == 0x00009040U,
          "CNT, NEXT, REF, CALL and RET update TADR before the REFS stall");
    check(bus.dmacUnit().gifTransferActive() &&
              bus.gifUnit().adWriteCount() == 5U,
          "REFS stalls the chain without dropping the five preceding GIF packets");
    check(bus.read32(gifChcr, value).succeeded() &&
              ((value >> 4U) & 0x3U) == 0U,
          "RET restores the call stack pointer after returning to the caller");
    check(bus.read32(gifAsr0, value).succeeded() && value == 0U &&
              bus.read32(gifAsr1, value).succeeded() && value == 0U,
          "CALL/RET leave both address-stack registers empty");

    check(bus.write32(dmacStadr, 0x0000C020U).succeeded(),
          "advance STADR to release the REFS packet");
    check(!bus.dmacUnit().gifTransferActive() &&
              bus.gifUnit().adWriteCount() == 7U,
          "REFS resumes and END terminates the completed GIF chain");
    check(bus.read32(gifTadr, value).succeeded() && value == 0x00009050U,
          "END retains its tag address in TADR after completion");
    check(bus.read32(gifChcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "completed chained GIF DMA clears CHCR.STR");
    check(bus.read32(0xB000E010U, value).succeeded() &&
              (value & EeDmac::kGifChannelInterruptMask) != 0U,
          "completed chain latches the GIF channel completion flag");
}

void testGifDmaNestedCallReturnStack() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t rootCallTag = 0x00010000U;
    constexpr std::uint32_t rootReturnTag = 0x00010030U;
    constexpr std::uint32_t nestedCallTag = 0x00020000U;
    constexpr std::uint32_t nestedReturnTag = 0x00020030U;
    constexpr std::uint32_t deepestReturnTag = 0x00030000U;

    // CALL -> CALL -> RET -> RET -> END exercises ASR0 and ASR1.
    writeDmaTestTag(memory, rootCallTag, 2U, 5U, nestedCallTag);
    writeGifTestPacket(memory, rootCallTag + 16U, 0x1111111111111111ULL,
                       "seed the outer CALL inline packet");

    writeDmaTestTag(memory, nestedCallTag, 2U, 5U, deepestReturnTag);
    writeGifTestPacket(memory, nestedCallTag + 16U, 0x2222222222222222ULL,
                       "seed the nested CALL inline packet");

    writeDmaTestTag(memory, deepestReturnTag, 2U, 6U, 0U);
    writeGifTestPacket(memory, deepestReturnTag + 16U, 0x3333333333333333ULL,
                       "seed the innermost RET inline packet");

    writeDmaTestTag(memory, nestedReturnTag, 2U, 6U, 0U);
    writeGifTestPacket(memory, nestedReturnTag + 16U, 0x4444444444444444ULL,
                       "seed the outer RET inline packet");

    writeDmaTestTag(memory, rootReturnTag, 2U, 7U, 0U);
    writeGifTestPacket(memory, rootReturnTag + 16U, 0x5555555555555555ULL,
                       "seed the final END inline packet");

    constexpr std::uint32_t dmacCtrl = 0xB000E000U;
    constexpr std::uint32_t dmacStat = 0xB000E010U;
    constexpr std::uint32_t gifChcr = 0xB000A000U;
    constexpr std::uint32_t gifTadr = 0xB000A030U;
    constexpr std::uint32_t gifAsr0 = 0xB000A040U;
    constexpr std::uint32_t gifAsr1 = 0xB000A050U;

    check(bus.write32(dmacCtrl, 1U).succeeded() &&
              bus.write32(gifTadr, rootCallTag).succeeded() &&
              bus.write32(gifChcr, 0x105U).succeeded(),
          "start a two-level GIF DMA CALL/RET chain");

    check(!bus.dmacUnit().gifTransferActive() &&
              bus.gifUnit().adWriteCount() == 5U &&
              bus.gifUnit().lastAdRegister() == 0x60U &&
              bus.gifUnit().lastAdValue() == 0x5555555555555555ULL,
          "nested CALL/RET returns through both frames and reaches END");

    std::uint32_t value = 0U;
    check(bus.read32(gifTadr, value).succeeded() && value == rootReturnTag,
          "nested returns restore TADR to the outer caller's END tag");
    check(bus.read32(gifAsr0, value).succeeded() && value == 0U &&
              bus.read32(gifAsr1, value).succeeded() && value == 0U,
          "nested CALL/RET empties ASR0 and ASR1 after both returns");
    check(bus.read32(gifChcr, value).succeeded() &&
              (value & 0x30U) == 0U &&
              (value & EeDmac::kChcrStartMask) == 0U,
          "nested CALL/RET restores ASP to zero and clears CHCR.STR");
    check(bus.read32(dmacStat, value).succeeded() &&
              (value & EeDmac::kGifChannelInterruptMask) != 0U &&
              (value & EeDmac::kBusErrorInterruptMask) == 0U,
          "nested GIF chain completes without a bus error and latches CIS");
}

void testGifDmaChainRefeAndTagInterrupt() {
    using namespace droidsx2::core::ps2;
    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        writeDmaTestTag(memory, 0x0000D000U, 2U, 0U, 0x0000E000U);
        writeGifTestPacket(memory, 0x0000E000U, 0xABCDEF0011223344ULL,
                           "seed external REFE packet");
        check(bus.write32(0xB000E000U, 1U).succeeded() &&
                  bus.write32(0xB000A030U, 0x0000D000U).succeeded() &&
                  bus.write32(0xB000A000U, 0x105U).succeeded(),
              "start a standalone REFE chain");
        std::uint32_t value = 0U;
        check(!bus.dmacUnit().gifTransferActive() &&
                  bus.read32(0xB000A010U, value).succeeded() &&
                  value == 0x0000E020U,
              "REFE transfers from ADDR and terminates the chain");
        check(bus.read32(0xB000A030U, value).succeeded() &&
                  value == 0x0000D010U,
              "REFE advances TADR past its tag before completion");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        writeDmaTestTag(memory, 0x0000F000U, 2U, 1U, 0U, true);
        writeGifTestPacket(memory, 0x0000F010U, 0x1234567890ABCDEFULL,
                           "seed a packet with an IRQ-marked CNT tag");
        writeDmaTestTag(memory, 0x0000F030U, 2U, 0U, 0x03000000U);
        check(bus.write32(0xB000E000U, 1U).succeeded() &&
                  bus.write32(0xB000A030U, 0x0000F000U).succeeded() &&
                  bus.write32(0xB000A000U, 0x185U).succeeded(),
              "start a TIE-enabled chain containing an IRQ-marked CNT tag");
        std::uint32_t value = 0U;
        check(!bus.dmacUnit().gifTransferActive() &&
                  bus.read32(0xB000A030U, value).succeeded() &&
                  value == 0x0000F030U,
              "TIE plus tag IRQ stops the chain before reading the following tag");
        check(bus.read32(0xB000A000U, value).succeeded() &&
                  (value & EeDmac::kChcrStartMask) == 0U,
              "tag interrupt completion clears CHCR.STR");
        check(bus.gifUnit().adWriteCount() == 1U &&
                  bus.gifUnit().lastAdValue() == 0x1234567890ABCDEFULL,
              "the IRQ-marked tag payload reaches Path 3 exactly once");
    }
}




void testSif0CntsUpdatesStadrOnlyWhenSif0StallControlIsSelected() {
    using namespace droidsx2::core::ps2;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::uint32_t destination = 0x00026000U;
    constexpr std::uint32_t qwc = 3U;
    const std::array<std::uint32_t, 4U> cntsTag{
        qwc | (1U << 28U), destination, 0U, 0U
    };

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        check(bus.iopBus().sif().pushSif0FromIop(
                  cntsTag.data(), cntsTag.size()) == cntsTag.size(),
              "seed SIF0 CNTS destination tag");
        check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
                  bus.write32(dmacBase | EeDmac::kSif0Qwc, 0U).succeeded() &&
                  bus.write32(dmacBase | EeDmac::kSif0Chcr,
                              EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
              "start SIF0 CNTS without selecting SIF0 stall control");
        std::uint32_t stadr = 0xFFFFFFFFU;
        check(bus.read32(dmacBase | EeDmac::kStallAddress, stadr).succeeded() &&
                  stadr == 0U,
              "CNTS leaves STADR unchanged when D_CTRL.STS is not SIF0");
        check(bus.dmacUnit().sif0TransferActive() &&
                  bus.iopBus().sif().sif0WordsAvailable() == 0U,
              "CNTS descriptor is consumed and the destination waits for payload");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        check(bus.iopBus().sif().pushSif0FromIop(
                  cntsTag.data(), cntsTag.size()) == cntsTag.size(),
              "seed SIF0 CNTS tag with stall control selected");
        check(bus.write32(dmacBase | EeDmac::kControl,
                          1U | (1U << 4U)).succeeded() &&
                  bus.write32(dmacBase | EeDmac::kSif0Qwc, 0U).succeeded() &&
                  bus.write32(dmacBase | EeDmac::kSif0Chcr,
                              EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
              "start SIF0 CNTS with D_CTRL.STS selecting SIF0");
        std::uint32_t stadr = 0U;
        check(bus.read32(dmacBase | EeDmac::kStallAddress, stadr).succeeded() &&
                  stadr == destination + qwc * 16U,
              "CNTS advances STADR to the end of the SIF0 destination window");
        check(bus.dmacUnit().sif0TransferActive() &&
                  bus.iopBus().sif().sif0WordsAvailable() == 0U,
              "SIF0 CNTS keeps the receiver active while payload is unavailable");
    }
}

void testSif0DmaDestinationChainConsumesEndTagAndWritesPayload() {
    using namespace droidsx2::core::ps2;
    EeMemory memory; EeCop0 cop0; cop0.reset(); EeMemoryBus bus(memory,cop0);
    constexpr std::uint32_t dst=0x0001A000U;
    const std::array<std::uint32_t,12U> packet{
        2U|(7U<<28U),dst,0x13572468U,0x24681357U,
        0x11223344U,0x55667788U,0x99AABBCCU,0xDDEEFF00U,
        0x01234567U,0x89ABCDEFU,0xFEDCBA98U,0x76543210U};
    check(bus.iopBus().sif().pushSif0FromIop(packet.data(),packet.size())==packet.size(),
          "IOP queues END descriptor and two SIF0 payload QWs");
    constexpr std::uint32_t kKseg1=0xA0000000U;
    check(bus.write32(kKseg1|EeDmac::kControl,1U).succeeded()&&
          bus.write32(kKseg1|EeDmac::kSif0Qwc,0U).succeeded()&&
          bus.write32(kKseg1|EeDmac::kSif0Chcr,EeDmac::kChcrStartMask|(1U<<2U)).succeeded(),
          "start D5 destination chain with no initial payload");
    check(!bus.dmacUnit().sif0TransferActive()&&
          bus.dmacUnit().sif0Madr()==dst+32U&&bus.dmacUnit().sif0Qwc()==0U&&
          bus.iopBus().sif().sif0WordsAvailable()==0U,
          "D5 reads END tag, transfers two QWs and completes");
    std::uint64_t low=0U,high=0U;
    check(memory.read64(dst,low)&&memory.read64(dst+8U,high)&&
          low==0x5566778811223344ULL&&high==0xDDEEFF0099AABBCCULL,
          "D5 writes first chain QW in order");
    check(memory.read64(dst+16U,low)&&memory.read64(dst+24U,high)&&
          low==0x89ABCDEF01234567ULL&&high==0x76543210FEDCBA98ULL,
          "D5 writes second chain QW in order");
}
void testSif0DmaDestinationChainStallsAndResumesAfterFifoUnderflow() {
    using namespace droidsx2::core::ps2;
    EeMemory memory; EeCop0 cop0; cop0.reset(); EeMemoryBus bus(memory,cop0);
    constexpr std::uint32_t dst=0x0001C000U;
    const std::array<std::uint32_t,8U> first{
        2U|(7U<<28U),dst,0U,0U,0x11112222U,0x33334444U,0x55556666U,0x77778888U};
    check(bus.iopBus().sif().pushSif0FromIop(first.data(),first.size())==first.size(),
          "IOP queues SIF0 END tag and first payload QW");
    constexpr std::uint32_t kKseg1=0xA0000000U;
    check(bus.write32(kKseg1|EeDmac::kControl,1U).succeeded()&&
          bus.write32(kKseg1|EeDmac::kSif0Chcr,EeDmac::kChcrStartMask|(1U<<2U)).succeeded(),
          "start destination-chain transfer");
    check(bus.dmacUnit().sif0TransferActive()&&bus.dmacUnit().sif0Madr()==dst+16U&&
          bus.dmacUnit().sif0Qwc()==1U,"D5 stalls with one QW remaining");
    const std::array<std::uint32_t,4U> rest{
        0xAAAABBBBU,0xCCCCDDDDU,0xEEEEFFFFU,0x12345678U};
    check(bus.iopBus().sif().pushSif0FromIop(rest.data(),rest.size())==rest.size(),
          "IOP supplies final SIF0 QW");
    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif0TransferActive()&&bus.dmacUnit().sif0Madr()==dst+32U,
          "D5 resumes and completes after FIFO refill");
    std::uint64_t low=0U,high=0U;
    check(memory.read64(dst+16U,low)&&memory.read64(dst+24U,high)&&
          low==0xCCCCDDDDAAAABBBBU&&high==0x12345678EEEEFFFFULL,
          "D5 writes resumed QW exactly once");
}

void testIopDma9Sif0EeD5EndToEndUnderflowResume() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    enableIopSifCompletionInterrupt(
        bus.iopBus(), false, "enable IOP DMA9 completion IRQ for backpressure test");

    constexpr std::uint32_t descriptor = 0x00004000U;
    constexpr std::uint32_t iopPayload = 0x00008000U;
    constexpr std::uint32_t eeDestination = 0x00020000U;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::size_t payloadWords = 132U;
    constexpr std::uint32_t payloadQwords =
        static_cast<std::uint32_t>(payloadWords / 4U);
    constexpr std::uint32_t endHeader = payloadQwords | (7U << 28U);

    const std::array<std::uint32_t, 6U> descriptorWords{
        0xC0000000U | iopPayload, static_cast<std::uint32_t>(payloadWords),
        endHeader, eeDestination, 0U, 0U
    };
    for (std::size_t i = 0U; i < descriptorWords.size(); ++i) {
        check(bus.iopBus().memory().write32(
                  descriptor + static_cast<std::uint32_t>(i * 4U),
                  descriptorWords[i]),
              "seed DMA9 descriptor for SIF0 end-to-end backpressure");
    }

    std::array<std::uint32_t, payloadWords> expected{};
    for (std::size_t i = 0U; i < expected.size(); ++i) {
        expected[i] = 0xA5000000U + static_cast<std::uint32_t>(i);
        check(bus.iopBus().memory().write32(
                  iopPayload + static_cast<std::uint32_t>(i * 4U),
                  expected[i]),
              "seed DMA9 payload for SIF0 end-to-end backpressure");
    }

    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif0Qwc, 0U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif0Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start EE D5 destination-chain before the IOP producer");

    check(bus.iopBus().write32(IopSifDma::kDma9Tadr, descriptor) &&
              bus.iopBus().write32(IopSifDma::kDma9Chcr,
                                   IopSifDma::kStartMask),
          "start IOP DMA9 with a payload larger than the SIF0 FIFO");
    bus.iopBus().advanceIopCycles(32U);
    check(bus.iopBus().sifDmaUnit().channel9Active() &&
              bus.iopBus().sif().sif0WordsAvailable() ==
                  IopSif::kFifoWordCapacity,
          "DMA9 fills SIF0 and remains active under FIFO backpressure");

    bus.advanceCycles(1U);
    check(bus.dmacUnit().sif0TransferActive() &&
              bus.dmacUnit().sif0Qwc() == 2U &&
              bus.dmacUnit().sif0Madr() ==
                  eeDestination + 31U * 16U &&
              bus.iopBus().sif().sif0WordsAvailable() == 0U,
          "D5 consumes the available 31 payload QWs and stalls on underflow");
    check(bus.iopBus().sifDmaUnit().channel9Active(),
          "DMA9 remains pending while D5 drains the first FIFO window");

    bus.iopBus().advanceIopCycles(2U);
    check(!bus.iopBus().sifDmaUnit().channel9Active() &&
              !bus.iopBus().sifDmaUnit().channel9BusError() &&
              bus.iopBus().sif().sif0WordsAvailable() == 8U,
          "DMA9 resumes and publishes the final two payload QWs");

    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif0TransferActive() &&
              bus.dmacUnit().sif0Madr() ==
                  eeDestination + static_cast<std::uint32_t>(payloadWords * 4U) &&
              bus.dmacUnit().sif0Qwc() == 0U &&
              bus.iopBus().sif().sif0WordsAvailable() == 0U,
          "D5 resumes after refill and completes the END tag payload");

    bool allWordsMatch = true;
    for (std::size_t i = 0U; i < expected.size(); ++i) {
        std::uint32_t actual = 0U;
        allWordsMatch = memory.read32(
            eeDestination + static_cast<std::uint32_t>(i * 4U), actual) &&
            actual == expected[i] && allWordsMatch;
    }
    check(allWordsMatch,
          "end-to-end SIF0 backpressure preserves all 132 payload words in order");
    check((bus.iopBus().interruptController().status() & (1U << 3U)) != 0U,
          "resumed DMA9 completion raises its DMA interrupt source");
}

void testIopDma9Sif0EeD5EndToEndTransfer() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    enableIopSifCompletionInterrupt(
        bus.iopBus(), false, "enable IOP DMA9 completion IRQ for end-to-end test");

    constexpr std::uint32_t descriptor = 0x00002000U;
    constexpr std::uint32_t iopPayload = 0x00003000U;
    constexpr std::uint32_t eeDestination = 0x0001E000U;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::uint32_t endHeader = 2U | (7U << 28U);

    const std::array<std::uint32_t, 6U> descriptorWords{
        0xC0000000U | iopPayload, 8U,
        endHeader, eeDestination, 0x13572468U, 0x24681357U
    };
    for (std::size_t i = 0U; i < descriptorWords.size(); ++i) {
        check(bus.iopBus().memory().write32(
                  descriptor + static_cast<std::uint32_t>(i * 4U),
                  descriptorWords[i]),
              "seed IOP DMA9 descriptor and SIF0 destination tag");
    }

    const std::array<std::uint32_t, 8U> payload{
        0x11223344U, 0x55667788U, 0x99AABBCCU, 0xDDEEFF00U,
        0x01234567U, 0x89ABCDEFU, 0xFEDCBA98U, 0x76543210U
    };
    for (std::size_t i = 0U; i < payload.size(); ++i) {
        check(bus.iopBus().memory().write32(
                  iopPayload + static_cast<std::uint32_t>(i * 4U),
                  payload[i]),
              "seed IOP DMA9 source payload");
    }

    check(bus.iopBus().write32(IopSifDma::kDma9Tadr, descriptor) &&
              bus.iopBus().write32(IopSifDma::kDma9Chcr,
                                   IopSifDma::kStartMask),
          "start IOP DMA9 to send the SIF0 tag and payload");
    bus.iopBus().advanceIopCycles(3U);
    check(!bus.iopBus().sifDmaUnit().channel9Active() &&
              !bus.iopBus().sifDmaUnit().channel9BusError() &&
              bus.iopBus().sifDmaUnit().channel9Madr() == iopPayload + 32U &&
              bus.iopBus().sif().sif0WordsAvailable() == 12U,
          "IOP DMA9 completes and queues one tag QW plus two payload QWs");

    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif0Qwc, 0U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif0Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start EE D5 in destination-chain mode to receive SIF0");

    check(!bus.dmacUnit().sif0TransferActive() &&
              bus.dmacUnit().sif0Madr() == eeDestination + 32U &&
              bus.dmacUnit().sif0Qwc() == 0U &&
              bus.iopBus().sif().sif0WordsAvailable() == 0U,
          "EE D5 consumes the descriptor and both payload QWs");

    std::uint64_t low = 0U;
    std::uint64_t high = 0U;
    check(memory.read64(eeDestination, low) &&
              memory.read64(eeDestination + 8U, high) &&
              low == 0x5566778811223344ULL &&
              high == 0xDDEEFF0099AABBCCULL,
          "end-to-end SIF0 writes the first payload QW to EE RAM");
    check(memory.read64(eeDestination + 16U, low) &&
              memory.read64(eeDestination + 24U, high) &&
              low == 0x89ABCDEF01234567ULL &&
              high == 0x76543210FEDCBA98ULL,
          "end-to-end SIF0 writes the second payload QW to EE RAM");

    check((bus.iopBus().interruptController().status() & (1U << 3U)) != 0U,
          "IOP DMA9 completion raises its DMA interrupt source");
}
void testSif0EeDmaNormalTransferConsumesIopFifo() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    constexpr std::uint32_t destination = 0x00016000U;
    const std::array<std::uint32_t, 8U> payload{
        0x55667788U, 0x11223344U, 0xDDEEFF00U, 0x99AABBCCU,
        0x89ABCDEFU, 0x01234567U, 0x76543210U, 0xFEDCBA98U
    };
    check(bus.iopBus().sif().pushSif0FromIop(payload.data(), payload.size()) ==
              payload.size(), "IOP producer places two quadwords into SIF0 FIFO");
    constexpr std::uint32_t kKseg1 = 0xA0000000U;
    check(bus.write32(kKseg1 | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Madr, destination).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Qwc, 2U).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Chcr,
                          EeDmac::kChcrStartMask).succeeded(),
          "start EE channel D5 in normal SIF0 mode");
    check(!bus.dmacUnit().sif0TransferActive() &&
              bus.dmacUnit().sif0Madr() == destination + 32U &&
              bus.dmacUnit().sif0Qwc() == 0U &&
              bus.iopBus().sif().sif0WordsAvailable() == 0U,
          "SIF0 consumes two FIFO quadwords and advances MADR/QWC");
    std::uint64_t low = 0U, high = 0U;
    check(memory.read64(destination, low) &&
              memory.read64(destination + 8U, high) &&
              low == 0x1122334455667788ULL &&
              high == 0x99AABBCCDDEEFF00ULL,
          "SIF0 writes the first quadword to EE RAM in little-endian order");
    check(memory.read64(destination + 16U, low) &&
              memory.read64(destination + 24U, high) &&
              low == 0x0123456789ABCDEFULL &&
              high == 0xFEDCBA9876543210ULL,
          "SIF0 writes the second quadword to the following EE RAM address");
    std::uint32_t value = 0U;
    check(bus.read32(kKseg1 | EeDmac::kSif0Chcr, value).succeeded() &&
              (value & EeDmac::kChcrStartMask) == 0U &&
              bus.read32(kKseg1 | EeDmac::kStatus, value).succeeded() &&
              (value & (1U << 5U)) != 0U &&
              (value & EeDmac::kBusErrorInterruptMask) == 0U,
          "SIF0 completion clears STR and latches channel 5 CIS");
}

void testSif0DmaStallsOnShortFifoAndResumesWithoutLosingData() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    constexpr std::uint32_t destination = 0x00018000U;
    const std::array<std::uint32_t, 4U> first{
        0x11111111U, 0x22222222U, 0x33333333U, 0x44444444U};
    const std::array<std::uint32_t, 4U> second{
        0xAAAAAAAAU, 0xBBBBBBBBU, 0xCCCCCCCCU, 0xDDDDDDDDU};
    check(bus.iopBus().sif().pushSif0FromIop(first.data(), first.size()) ==
              first.size(), "IOP supplies the first SIF0 quadword");
    constexpr std::uint32_t kKseg1 = 0xA0000000U;
    check(bus.write32(kKseg1 | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Madr, destination).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Qwc, 2U).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Chcr,
                          EeDmac::kChcrStartMask).succeeded(),
          "start two-quadword SIF0 transfer with one QW available");
    check(bus.dmacUnit().sif0TransferActive() &&
              bus.dmacUnit().sif0Madr() == destination + 16U &&
              bus.dmacUnit().sif0Qwc() == 1U &&
              bus.iopBus().sif().sif0WordsAvailable() == 0U,
          "SIF0 transfers available data then stalls at the FIFO boundary");
    std::uint64_t low = 0U, high = 0U;
    check(memory.read64(destination, low) &&
              memory.read64(destination + 8U, high) &&
              low == 0x2222222211111111ULL &&
              high == 0x4444444433333333ULL,
          "SIF0 preserves the first completed quadword before stalling");
    check(bus.iopBus().sif().pushSif0FromIop(second.data(), second.size()) ==
              second.size(), "IOP supplies the second SIF0 quadword after stall");
    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif0TransferActive() &&
              bus.dmacUnit().sif0Madr() == destination + 32U &&
              bus.dmacUnit().sif0Qwc() == 0U &&
              bus.iopBus().sif().sif0WordsAvailable() == 0U,
          "SIF0 resumes at next service boundary and completes remaining QWC");
    check(memory.read64(destination + 16U, low) &&
              memory.read64(destination + 24U, high) &&
              low == 0xBBBBBBBBAAAAAAAAULL &&
              high == 0xDDDDDDDDCCCCCCCCULL,
          "SIF0 writes resumed payload exactly once and in order");
}

void testSif0DmaInvalidDestinationPreservesIopFifo() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    const std::array<std::uint32_t, 4U> payload{1U, 2U, 3U, 4U};
    check(bus.iopBus().sif().pushSif0FromIop(payload.data(), payload.size()) ==
              payload.size(), "IOP queues a SIF0 quadword before invalid-destination test");
    constexpr std::uint32_t kKseg1 = 0xA0000000U;
    const std::uint32_t invalidDestination =
        static_cast<std::uint32_t>(EeMemory::kMainRamSize);
    check(bus.write32(kKseg1 | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Madr,
                          invalidDestination).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Qwc, 1U).succeeded() &&
              bus.write32(kKseg1 | EeDmac::kSif0Chcr,
                          EeDmac::kChcrStartMask).succeeded(),
          "start SIF0 toward an out-of-range EE destination");
    std::uint32_t value = 0U;
    check(!bus.dmacUnit().sif0TransferActive() &&
              bus.read32(kKseg1 | EeDmac::kStatus, value).succeeded() &&
              (value & EeDmac::kBusErrorInterruptMask) != 0U &&
              bus.iopBus().sif().sif0WordsAvailable() == 4U,
          "invalid SIF0 destination raises BEIS without consuming source FIFO");
}

void verifySif1SourceTag(
    std::uint32_t tagAddress,
    std::uint32_t tagId,
    std::uint32_t dataAddress,
    bool inlinePayload,
    std::uint32_t nextTagAddress,
    std::uint64_t payloadLow,
    std::uint64_t payloadHigh,
    const std::array<std::uint32_t, 4U>& expected,
    const char* description) {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    constexpr std::uint32_t dmacBase = 0xA0000000U;

    const std::uint32_t header = 1U | (tagId << 28U);
    const std::uint64_t tagLow =
        static_cast<std::uint64_t>(header) |
        (static_cast<std::uint64_t>(dataAddress) << 32U);
    writeDmaTestQword(memory, tagAddress, tagLow, 0U,
                      "seed SIF1 source-chain descriptor");
    const std::uint32_t payloadAddress =
        inlinePayload ? tagAddress + 16U : dataAddress;
    writeDmaTestQword(memory, payloadAddress, payloadLow, payloadHigh,
                      "seed SIF1 source-chain payload");
    if (nextTagAddress != 0U) {
        writeDmaTestQword(memory, nextTagAddress, 7U << 28U, 0U,
                          "seed SIF1 END continuation descriptor");
    }

    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Tadr, tagAddress).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start D6 source-chain tag scenario");

    std::array<std::uint32_t, 4U> received{};
    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.iopBus().sif().popSif1ForIop(
                  received.data(), received.size()) == received.size() &&
              received == expected,
          description);
    check(bus.iopBus().sif().sif1WordsAvailable() == 0U,
          "SIF1 tag scenario consumes exactly one payload QW");
}

void testSif2D7InvalidDestinationPreservesFifoAndRaisesBusError() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::uint32_t invalidDestination =
        static_cast<std::uint32_t>(hardware_data::memory::kEeRamBytes);
    const std::array<std::uint32_t, 4U> payload{
        0x12345678U, 0x23456789U, 0x3456789AU, 0x456789ABU
    };
    check(bus.iopBus().sif().pushSif2FromIop(
              payload.data(), payload.size()) == payload.size(),
          "seed SIF2 FIFO before invalid EE destination test");
    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Madr,
                          invalidDestination).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Qwc, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Chcr,
                          EeDmac::kChcrStartMask).succeeded(),
          "start D7 with an out-of-range EE destination");
    bus.advanceIopCycles(1U);

    std::uint32_t dStat = 0U;
    check(!bus.dmacUnit().sif2TransferActive() &&
              bus.read32(dmacBase | EeDmac::kStatus, dStat).succeeded() &&
              (dStat & EeDmac::kBusErrorInterruptMask) != 0U &&
              bus.iopBus().sif().sif2WordsAvailable() == payload.size() &&
              (bus.iopBus().sif().controlState() &
               IopSif::kControlSif2EeBusyMask) == 0U,
          "D7 raises BEIS and preserves the complete FIFO QW on invalid destination");
    std::array<std::uint32_t, 4U> received{};
    check(bus.iopBus().sif().popSif2ForEe(
              received.data(), received.size()) == received.size() &&
              received == payload,
          "D7 destination error does not discard source FIFO data");
}

void testSif2D7WaitsForGlobalDmacAndMasterEnable() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::uint32_t destination = 0x00014000U;
    constexpr std::uint32_t masterDisable = 1U << 16U;
    const std::array<std::uint32_t, 4U> payload{
        0x13572468U, 0x24681357U, 0x89ABCDEFU, 0x10293847U
    };
    check(bus.iopBus().sif().pushSif2FromIop(
              payload.data(), payload.size()) == payload.size(),
          "seed SIF2 FIFO before testing D7 global enable gates");

    check(bus.write32(dmacBase | EeDmac::kControl, 0U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kEnableWrite,
                          masterDisable).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Madr,
                          destination).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Qwc, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Chcr,
                          EeDmac::kChcrStartMask).succeeded(),
          "arm D7 while both global DMAC gates are closed");

    bus.advanceIopCycles(2U);
    std::uint32_t value = 0U;
    check(bus.dmacUnit().sif2TransferActive() &&
              bus.read32(dmacBase | EeDmac::kSif2Qwc, value).succeeded() &&
              value == 1U &&
              bus.iopBus().sif().sif2WordsAvailable() == 4U,
          "D7 retains STR/QWC and FIFO data while DMAE is disabled");

    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded(),
          "enable DMAE while the master disable gate remains set");
    bus.advanceIopCycles(1U);
    check(bus.dmacUnit().sif2TransferActive() &&
              bus.read32(dmacBase | EeDmac::kSif2Qwc, value).succeeded() &&
              value == 1U &&
              bus.iopBus().sif().sif2WordsAvailable() == 4U,
          "D7 remains queued while the master DMA disable bit is set");

    check(bus.write32(dmacBase | EeDmac::kEnableWrite, 0U).succeeded(),
          "release the DMAC master disable gate");
    bus.advanceIopCycles(1U);
    check(!bus.dmacUnit().sif2TransferActive() &&
              bus.iopBus().sif().sif2WordsAvailable() == 0U &&
              (bus.iopBus().sif().controlState() &
               IopSif::kControlSif2EeBusyMask) == 0U,
          "D7 resumes and clears the SIF2 busy indication after both gates open");

    for (std::size_t i = 0U; i < payload.size(); ++i) {
        std::uint32_t actual = 0U;
        check(memory.read32(
                  destination + static_cast<std::uint32_t>(i * 4U),
                  actual) && actual == payload[i],
              "D7 transfers queued words after global enable is restored");
    }
}

void testSif2D7CompletionRaisesMaskedEeDmacInterrupt() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    constexpr std::uint32_t destination = 0x00012000U;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    const std::array<std::uint32_t, 4U> payload{
        0x12345678U, 0x23456789U, 0x3456789AU, 0x456789ABU
    };

    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kStatus, 1U << 23U).succeeded() &&
              bus.iopBus().sif().pushSif2FromIop(
                  payload.data(), payload.size()) == payload.size() &&
              bus.write32(dmacBase | EeDmac::kSif2Madr,
                          destination).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Qwc, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif2Chcr,
                          EeDmac::kChcrStartMask).succeeded(),
          "configure D7 and enable its D_STAT interrupt mask");
    bus.advanceIopCycles(1U);

    std::uint32_t dStat = 0U;
    check(bus.read32(dmacBase | EeDmac::kStatus, dStat).succeeded() &&
              (dStat & (1U << 7U)) != 0U &&
              (bus.pendingCpuInterruptMask() & (1U << 11U)) != 0U,
          "D7 completion asserts the EE DMAC interrupt when channel 7 is unmasked");
    check((bus.iopBus().sif().controlState() &
           IopSif::kControlSif2EeBusyMask) == 0U,
          "D7 completion clears the EE-side SIF2 busy bit");

    check(bus.write32(dmacBase | EeDmac::kStatus, 1U << 7U).succeeded() &&
              (bus.pendingCpuInterruptMask() & (1U << 11U)) == 0U,
          "D_STAT W1C clears the D7 completion interrupt source");
    for (std::size_t i = 0U; i < payload.size(); ++i) {
        std::uint32_t actual = 0U;
        check(memory.read32(
                  destination + static_cast<std::uint32_t>(i * 4U),
                  actual) && actual == payload[i],
              "D7 completion interrupt does not alter transferred data");
    }
}

void testSif2D7StallsOnEmptyAndFullFifo() {
    using namespace droidsx2::core::ps2;

    // D7 is the consumer here. Starting it against an empty FIFO must leave
    // MADR/QWC untouched until IOP DMA2 begins producing words.
    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        constexpr std::uint32_t eeDestination = 0x00070000U;
        constexpr std::uint32_t iopSource = 0x0000A000U;
        const std::array<std::uint32_t, 8U> payload{
            0x10101010U, 0x20202020U, 0x30303030U, 0x40404040U,
            0x50505050U, 0x60606060U, 0x70707070U, 0x80808080U
        };
        for (std::size_t i = 0U; i < payload.size(); ++i) {
            check(bus.iopBus().memory().write32(
                      iopSource + static_cast<std::uint32_t>(i * 4U),
                      payload[i]),
                  "seed D2 source for D7 empty-FIFO stall");
        }
        check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Madr,
                              eeDestination).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Qwc, 2U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Chcr,
                              EeDmac::kChcrStartMask).succeeded(),
              "start D7 receiver while SIF2 FIFO is empty");
        bus.advanceIopCycles(3U);
        check(bus.dmacUnit().sif2TransferActive() &&
                  bus.dmacUnit().sif2Madr() == eeDestination &&
                  bus.dmacUnit().sif2Qwc() == 2U &&
                  bus.iopBus().sif().sif2WordsAvailable() == 0U,
              "D7 stalls on empty FIFO without advancing MADR/QWC");

        check(bus.iopBus().write32(IopSifDma::kDmaPriorityControl,
                                   IopSifDma::kDma2PriorityEnableMask) &&
                  bus.iopBus().write32(IopSifDma::kDma2Madr, iopSource) &&
                  bus.iopBus().write32(IopSifDma::kDma2Bcr,
                                       (2U << 16U) | 4U) &&
                  bus.iopBus().write32(
                      IopSifDma::kDma2Chcr,
                      IopSifDma::kStartMask |
                      IopSifDma::kDma2FromMemoryMask),
              "start D2 producer to resume stalled D7");
        for (std::uint32_t tick = 0U; tick < 3U; ++tick) {
            bus.advanceIopCycles(1U);
        }
        check(!bus.dmacUnit().sif2TransferActive() &&
                  !bus.iopBus().sifDmaUnit().channel2Active() &&
                  bus.iopBus().sif().sif2WordsAvailable() == 0U,
              "D7 resumes and completes after D2 fills the FIFO");
        for (std::size_t i = 0U; i < payload.size(); ++i) {
            std::uint32_t actual = 0U;
            check(memory.read32(
                      eeDestination + static_cast<std::uint32_t>(i * 4U),
                      actual) && actual == payload[i],
                  "D7 empty-FIFO resume preserves word order");
        }
    }

    // D7 is the producer here. It must stop at 128 queued words when D2 is
    // absent, then continue as D2 drains the FIFO into IOP RAM.
    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        constexpr std::uint32_t eeSource = 0x00080000U;
        constexpr std::uint32_t iopDestination = 0x0000C000U;
        constexpr std::size_t wordCount = 160U;
        for (std::size_t qword = 0U; qword < wordCount / 4U; ++qword) {
            const std::uint32_t w0 = 0xD0000000U + static_cast<std::uint32_t>(qword * 4U);
            const std::uint32_t w1 = w0 + 1U;
            const std::uint32_t w2 = w0 + 2U;
            const std::uint32_t w3 = w0 + 3U;
            const std::uint64_t low = static_cast<std::uint64_t>(w0) |
                                      (static_cast<std::uint64_t>(w1) << 32U);
            const std::uint64_t high = static_cast<std::uint64_t>(w2) |
                                       (static_cast<std::uint64_t>(w3) << 32U);
            writeDmaTestQword(
                memory, eeSource + static_cast<std::uint32_t>(qword * 16U),
                low, high, "seed D7 producer backpressure source QW");
        }

        check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Madr,
                              eeSource).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Qwc, 40U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Chcr,
                              EeDmac::kChcrStartMask |
                              EeDmac::kChcrDirectionMask).succeeded(),
              "start D7 producer without an IOP D2 consumer");
        bus.advanceIopCycles(33U);
        check(bus.iopBus().sif().sif2WordsAvailable() ==
                  IopSif::kFifoWordCapacity &&
                  bus.dmacUnit().sif2TransferActive() &&
                  bus.dmacUnit().sif2Madr() == eeSource + 128U * 4U &&
                  bus.dmacUnit().sif2Qwc() == 8U,
              "D7 stalls at full 128-word FIFO with its next QW pending");

        check(bus.iopBus().write32(IopSifDma::kDmaPriorityControl,
                                   IopSifDma::kDma2PriorityEnableMask) &&
                  bus.iopBus().write32(IopSifDma::kDma2Madr,
                                       iopDestination) &&
                  bus.iopBus().write32(IopSifDma::kDma2Bcr,
                                       (5U << 16U) | 32U) &&
                  bus.iopBus().write32(
                      IopSifDma::kDma2Chcr,
                      IopSifDma::kStartMask |
                      IopSifDma::kDma2ToMemoryMask),
              "start D2 consumer to release the full FIFO");
        for (std::uint32_t tick = 0U; tick < 40U; ++tick) {
            bus.advanceIopCycles(1U);
        }
        check(!bus.dmacUnit().sif2TransferActive() &&
                  !bus.iopBus().sifDmaUnit().channel2Active() &&
                  bus.iopBus().sif().sif2WordsAvailable() == 0U,
              "D7 resumes after D2 frees space and both engines complete");
        for (std::size_t i = 0U; i < wordCount; ++i) {
            std::uint32_t actual = 0U;
            check(bus.iopBus().memory().read32(
                      iopDestination + static_cast<std::uint32_t>(i * 4U),
                      actual) &&
                  actual == 0xD0000000U + static_cast<std::uint32_t>(i),
                  "D7 full-FIFO resume preserves all words in order");
        }
    }
}

void testSif2NormalDmaBothDirectionsAndFifoBackpressure() {
    using namespace droidsx2::core::ps2;

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        constexpr std::uint32_t iopSource = 0x00008000U;
        constexpr std::uint32_t eeDestination = 0x00040000U;
        const std::array<std::uint32_t, 8U> payload{
            0x11112222U, 0x33334444U, 0x55556666U, 0x77778888U,
            0x9999AAAAU, 0xBBBBCCCCU, 0xDDDDEEEEU, 0xFFFF0000U
        };
        for (std::size_t i = 0U; i < payload.size(); ++i) {
            check(bus.iopBus().memory().write32(
                      iopSource + static_cast<std::uint32_t>(i * 4U),
                      payload[i]),
                  "seed IOP RAM for SIF2 IOP-to-EE transfer");
        }
        check(bus.iopBus().write32(IopSifDma::kDmaPriorityControl,
                                   IopSifDma::kDma2PriorityEnableMask) &&
                  bus.iopBus().write32(
                      IopSifDma::kDmaInterruptControlGlobal,
                      IopSifDma::kDmaGlobalInterruptEnableMask) &&
                  bus.iopBus().write32(
                      IopSifDma::kDmaInterruptControl,
                      IopSifDma::kDmaMasterEnableMask |
                      IopSifDma::kDma2ChannelInterruptMask),
              "enable D2, DPCR, DICR channel and global IRQ");
        check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Madr,
                              eeDestination).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Qwc, 2U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Chcr,
                              EeDmac::kChcrStartMask).succeeded(),
              "start D7 receiving two SIF2 quadwords");
        check(bus.iopBus().write32(IopSifDma::kDma2Madr, iopSource) &&
                  bus.iopBus().write32(IopSifDma::kDma2Bcr,
                                       (2U << 16U) | 4U) &&
                  bus.iopBus().write32(
                      IopSifDma::kDma2Chcr,
                      IopSifDma::kStartMask |
                      IopSifDma::kDma2FromMemoryMask),
              "start D2 sending two four-word blocks");
        for (std::uint32_t tick = 0U; tick < 3U; ++tick) {
            bus.advanceIopCycles(1U);
        }
        for (std::size_t i = 0U; i < payload.size(); ++i) {
            std::uint32_t actual = 0U;
            check(memory.read32(
                      eeDestination + static_cast<std::uint32_t>(i * 4U),
                      actual) && actual == payload[i],
                  "SIF2 IOP-to-EE transfer preserves word order");
        }
        std::uint32_t dicr = 0U;
        std::uint32_t dStat = 0U;
        check(!bus.dmacUnit().sif2TransferActive() &&
                  !bus.iopBus().sifDmaUnit().channel2Active() &&
                  bus.iopBus().read32(IopSifDma::kDmaInterruptControl, dicr) &&
                  (dicr & IopSifDma::kDma2ChannelFlagMask) != 0U &&
                  (dicr & IopSifDma::kDmaMasterFlagMask) != 0U &&
                  (bus.iopBus().interruptController().status() & (1U << 3U)) != 0U,
              "D2 completion raises DICR channel/master flags and IOP IRQ3");
        check(bus.read32(0xA0000000U | EeDmac::kStatus, dStat).succeeded() &&
                  (dStat & (1U << 7U)) != 0U,
              "D7 completion latches channel-7 CIS");
        check((bus.iopBus().sif().controlState() &
               (IopSif::kControlSif2IopBusyMask |
                IopSif::kControlSif2EeBusyMask)) == 0U &&
                  bus.iopBus().sif().sif2WordsAvailable() == 0U,
              "SIF2 busy bits and FIFO return to idle");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        constexpr std::uint32_t eeSource = 0x00050000U;
        constexpr std::uint32_t iopDestination = 0x00009000U;
        const std::array<std::uint32_t, 8U> payload{
            0x01020304U, 0x11121314U, 0x21222324U, 0x31323334U,
            0x41424344U, 0x51525354U, 0x61626364U, 0x71727374U
        };
        writeDmaTestQword(memory, eeSource, 0x1112131401020304ULL,
                          0x3132333421222324ULL, "seed SIF2 EE source QW 0");
        writeDmaTestQword(memory, eeSource + 16U, 0x5152535441424344ULL,
                          0x7172737461626364ULL, "seed SIF2 EE source QW 1");
        check(bus.iopBus().write32(IopSifDma::kDmaPriorityControl,
                                   IopSifDma::kDma2PriorityEnableMask),
              "enable D2 for EE-to-IOP transfer");
        check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Madr,
                              eeSource).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Qwc, 2U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Chcr,
                              EeDmac::kChcrStartMask |
                              EeDmac::kChcrDirectionMask).succeeded(),
              "start D7 sending EE RAM to SIF2");
        check(bus.iopBus().write32(IopSifDma::kDma2Madr, iopDestination) &&
                  bus.iopBus().write32(IopSifDma::kDma2Bcr,
                                       (2U << 16U) | 4U) &&
                  bus.iopBus().write32(
                      IopSifDma::kDma2Chcr,
                      IopSifDma::kStartMask |
                      IopSifDma::kDma2ToMemoryMask),
              "start D2 receiving SIF2 data into IOP RAM");
        for (std::uint32_t tick = 0U; tick < 2U; ++tick) {
            bus.advanceIopCycles(1U);
        }
        check(!bus.dmacUnit().sif2TransferActive() &&
                  !bus.iopBus().sifDmaUnit().channel2Active(),
              "EE-to-IOP SIF2 transfer completes on both endpoints");
        for (std::size_t i = 0U; i < payload.size(); ++i) {
            std::uint32_t actual = 0U;
            check(bus.iopBus().memory().read32(
                      iopDestination + static_cast<std::uint32_t>(i * 4U),
                      actual) && actual == payload[i],
                  "SIF2 EE-to-IOP transfer preserves word order");
        }
        check(bus.iopBus().sif().sif2WordsAvailable() == 0U,
              "EE-to-IOP transfer drains the shared FIFO");
    }

    {
        EeMemory memory;
        EeCop0 cop0;
        cop0.reset();
        EeMemoryBus bus(memory, cop0);
        constexpr std::uint32_t iopSource = 0x00010000U;
        constexpr std::uint32_t eeDestination = 0x00060000U;
        constexpr std::size_t wordCount = 160U;
        for (std::size_t i = 0U; i < wordCount; ++i) {
            check(bus.iopBus().memory().write32(
                      iopSource + static_cast<std::uint32_t>(i * 4U),
                      0xC0000000U + static_cast<std::uint32_t>(i)),
                  "seed SIF2 backpressure payload");
        }
        check(bus.iopBus().write32(IopSifDma::kDmaPriorityControl,
                                   IopSifDma::kDma2PriorityEnableMask) &&
                  bus.iopBus().write32(IopSifDma::kDma2Madr, iopSource) &&
                  bus.iopBus().write32(IopSifDma::kDma2Bcr,
                                       (5U << 16U) | 32U) &&
                  bus.iopBus().write32(
                      IopSifDma::kDma2Chcr,
                      IopSifDma::kStartMask |
                      IopSifDma::kDma2FromMemoryMask),
              "start 160-word D2 transfer without a D7 receiver");
        bus.iopBus().advanceIopCycles(33U);
        check(bus.iopBus().sif().sif2WordsAvailable() ==
                  IopSif::kFifoWordCapacity &&
                  bus.iopBus().sifDmaUnit().channel2Active() &&
                  bus.iopBus().sifDmaUnit().channel2WordsRemaining() == 32U,
              "D2 stalls at full FIFO with its final block still pending");

        check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Madr,
                              eeDestination).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Qwc, 40U).succeeded() &&
                  bus.write32(0xA0000000U | EeDmac::kSif2Chcr,
                              EeDmac::kChcrStartMask).succeeded(),
              "start D7 to release FIFO backpressure");
        for (std::uint32_t tick = 0U; tick < 40U; ++tick) {
            bus.advanceIopCycles(1U);
        }
        check(!bus.iopBus().sifDmaUnit().channel2Active() &&
                  !bus.dmacUnit().sif2TransferActive() &&
                  bus.iopBus().sif().sif2WordsAvailable() == 0U,
              "D2 resumes after space returns and both channels finish");
        for (std::size_t i = 0U; i < wordCount; ++i) {
            std::uint32_t actual = 0U;
            check(memory.read32(
                      eeDestination + static_cast<std::uint32_t>(i * 4U),
                      actual) &&
                  actual == 0xC0000000U + static_cast<std::uint32_t>(i),
                  "SIF2 backpressure recovery loses or reorders no words");
        }
    }
}

void testSif1SourceTagVariantsAndUnsupportedCallRetFallback() {
    verifySif1SourceTag(
        0x00026000U, 0U, 0x00027000U, false, 0U,
        0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL,
        {0x89ABCDEFU, 0x01234567U, 0x76543210U, 0xFEDCBA98U},
        "REFE transfers its external QW and ends the chain");
    verifySif1SourceTag(
        0x00028000U, 2U, 0x00029000U, true, 0x00029000U,
        0xA1A2A3A4B1B2B3B4ULL, 0xC1C2C3C4D1D2D3D4ULL,
        {0xB1B2B3B4U, 0xA1A2A3A4U, 0xD1D2D3D4U, 0xC1C2C3C4U},
        "NEXT transfers inline data then branches to ADDR");
    verifySif1SourceTag(
        0x0002A000U, 3U, 0x0002B000U, false, 0x0002A010U,
        0x1020304050607080ULL, 0x90A0B0C0D0E0F000ULL,
        {0x50607080U, 0x10203040U, 0xD0E0F000U, 0x90A0B0C0U},
        "REF transfers external data then follows the sequential tag");
    verifySif1SourceTag(
        0x0002C000U, 5U, 0x0002D000U, false, 0U,
        0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL,
        {0x55667788U, 0x11223344U, 0xDDEEFF00U, 0x99AABBCCU},
        "CALL follows the PCSX2 SIF1 unsupported-ID termination path");
    verifySif1SourceTag(
        0x0002E000U, 6U, 0x0002F000U, false, 0U,
        0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL,
        {0x89ABCDEFU, 0x01234567U, 0x76543210U, 0xFEDCBA98U},
        "RET follows the PCSX2 SIF1 unsupported-ID termination path");
}

void testSif1EeDmaSourceChainStreamsCntThenEndPayload() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00016000U;
    constexpr std::uint32_t cntHeader = 1U | (1U << 28U);
    constexpr std::uint32_t endHeader = 1U | (7U << 28U);
    writeDmaTestQword(memory, source, cntHeader, 0U,
                      "seed D6 CNT source-chain tag");
    writeDmaTestQword(memory, source + 16U,
                      0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL,
                      "seed D6 CNT inline payload");
    writeDmaTestQword(memory, source + 32U, endHeader, 0U,
                      "seed D6 END source-chain tag");
    writeDmaTestQword(memory, source + 48U,
                      0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL,
                      "seed D6 END inline payload");

    check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Tadr, source).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start D6 source-chain mode from TADR");

    std::uint32_t tagAddress = 0U;
    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source + 64U &&
              bus.dmacUnit().sif1Qwc() == 0U &&
              bus.read32(0xA0000000U | EeDmac::kSif1Tadr, tagAddress).succeeded() &&
              tagAddress == source + 32U,
          "D6 follows CNT to the next tag and stops after END payload");

    std::array<std::uint32_t, 8U> received{};
    check(bus.iopBus().sif().popSif1ForIop(received.data(), received.size()) ==
              received.size(),
          "D6 source-chain forwards both payload quadwords to SIF1");
    const std::array<std::uint32_t, 8U> expected{
        0x55667788U, 0x11223344U, 0xDDEEFF00U, 0x99AABBCCU,
        0x89ABCDEFU, 0x01234567U, 0x76543210U, 0xFEDCBA98U
    };
    check(received == expected,
          "D6 source-chain preserves little-endian payload word order");
}

void testSif1EeDmaSourceChainStallsAndResumesOnFifoBackpressure() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00018000U;
    constexpr std::uint32_t endHeader = 1U | (7U << 28U);
    writeDmaTestQword(memory, source, endHeader, 0U,
                      "seed D6 END tag for FIFO backpressure");
    writeDmaTestQword(memory, source + 16U,
                      0xCAFEBABE01234567ULL, 0x89ABCDEF76543210ULL,
                      "seed D6 source-chain payload");

    std::array<std::uint32_t, IopSif::kFifoWordCapacity> filler{};
    for (std::size_t i = 0U; i < filler.size(); ++i) {
        filler[i] = 0xB0000000U + static_cast<std::uint32_t>(i);
    }
    constexpr std::size_t kFillerWords = IopSif::kFifoWordCapacity - 3U;
    check(bus.iopBus().sif().pushSif1FromEe(filler.data(), kFillerWords) ==
              kFillerWords,
          "leave only three free words in SIF1 before source-chain transfer");

    check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Tadr, source).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start D6 source-chain while the SIF1 FIFO has insufficient space");

    check(bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source + 16U &&
              bus.dmacUnit().sif1Qwc() == 1U &&
              bus.iopBus().sif().sif1WordsAvailable() == kFillerWords,
          "D6 retains the current source QW without a partial FIFO write");

    std::uint32_t drained = 0U;
    check(bus.iopBus().sif().popSif1ForIop(&drained, 1U) == 1U,
          "IOP frees a fourth FIFO slot for the pending source QW");
    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source + 32U &&
              bus.iopBus().sif().sif1WordsAvailable() ==
                  IopSif::kFifoWordCapacity,
          "D6 resumes and atomically commits the pending quadword");
}

void testSif1EeDmaSourceChainTteForwardsTagBeforePayload() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x0001A000U;
    constexpr std::uint32_t endHeader = 1U | (7U << 28U);
    constexpr std::uint64_t tagLow =
        static_cast<std::uint64_t>(endHeader) |
        (static_cast<std::uint64_t>(0x0001B000U) << 32U);
    constexpr std::uint64_t tagHigh = 0xAABBCCDD11223344ULL;
    writeDmaTestQword(memory, source, tagLow, tagHigh,
                      "seed D6 tag contents for TTE forwarding");
    writeDmaTestQword(memory, source + 16U,
                      0x1020304050607080ULL, 0x90A0B0C0D0E0F000ULL,
                      "seed D6 TTE payload");

    check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Tadr, source).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U) | (1U << 6U)).succeeded(),
          "start D6 source-chain with CHCR.TTE enabled");

    std::array<std::uint32_t, 8U> received{};
    check(bus.iopBus().sif().popSif1ForIop(received.data(), received.size()) ==
              received.size(),
          "SIF1 receives the forwarded DMA tag and its payload");
    const std::array<std::uint32_t, 8U> expected{
        endHeader, 0x0001B000U, 0x11223344U, 0xAABBCCDDU,
        0x50607080U, 0x10203040U, 0xD0E0F000U, 0x90A0B0C0U
    };
    check(received == expected,
          "CHCR.TTE emits the original tag quadword before the payload");
}

void testSif1RefsStallsAtStadrAndResumes() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t tagAddress = 0x0001D000U;
    constexpr std::uint32_t payloadAddress = 0x0001E000U;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::uint32_t refsTag = 2U | (4U << 28U);
    constexpr std::uint64_t refsTagLow =
        static_cast<std::uint64_t>(refsTag) |
        (static_cast<std::uint64_t>(payloadAddress) << 32U);
    writeDmaTestQword(memory, tagAddress, refsTagLow, 0U,
                      "seed D6 REFS tag with external payload address");
    writeDmaTestQword(memory, tagAddress + 16U, 7U << 28U, 0U,
                      "seed D6 END tag after REFS payload");
    writeDmaTestQword(memory, payloadAddress,
                      0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL,
                      "seed first D6 REFS payload QW");
    writeDmaTestQword(memory, payloadAddress + 16U,
                      0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL,
                      "seed second D6 REFS payload QW");

    check(bus.write32(dmacBase | EeDmac::kControl, 1U | (3U << 6U)).succeeded() &&
              bus.write32(dmacBase | EeDmac::kStatus, 1U << 29U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kStallAddress,
                          payloadAddress + 16U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Tadr, tagAddress).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start D6 with REFS stall control selected for SIF1");

    check(bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == payloadAddress &&
              bus.dmacUnit().sif1Qwc() == 2U &&
              bus.iopBus().sif().sif1WordsAvailable() == 0U,
          "REFS stalls the entire two-QW batch before crossing STADR");
    check((bus.dmacUnit().status() &
              hardware_data::ee::kDmacStatusFields[1].mask) != 0U,
          "REFS crossing STADR latches the DMAC SIS stall flag");
    check(bus.dmacUnit().interruptPending(),
          "SIM enables the pending SIF1 DMA stall interrupt");

    check(bus.write32(dmacBase | EeDmac::kStallAddress,
                      payloadAddress + 32U).succeeded(),
          "advance D_STADR to release the SIF1 REFS stall");
    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == tagAddress + 32U &&
              bus.dmacUnit().sif1Qwc() == 0U &&
              bus.iopBus().sif().sif1WordsAvailable() == 8U,
          "D6 resumes the REFS batch and completes the zero-QWC END tag");

    std::array<std::uint32_t, 8U> received{};
    check(bus.iopBus().sif().popSif1ForIop(received.data(), received.size()) ==
              received.size(),
          "IOP receives both REFS payload QWs after the stall");
    const std::array<std::uint32_t, 8U> expected{
        0x55667788U, 0x11223344U, 0xDDEEFF00U, 0x99AABBCCU,
        0x89ABCDEFU, 0x01234567U, 0x76543210U, 0xFEDCBA98U
    };
    check(received == expected,
          "REFS batch resumes without losing, reordering or duplicating data");

    check(bus.dmacUnit().interruptPending(),
          "SIS remains latched after DMA completion until software acknowledges it");
    check(bus.write32(dmacBase | EeDmac::kStatus,
                      hardware_data::ee::kDmacStatusFields[1].mask).succeeded() &&
              (bus.dmacUnit().status() &
               hardware_data::ee::kDmacStatusFields[1].mask) == 0U &&
              !bus.dmacUnit().interruptPending(),
          "W1C of SIS deasserts the masked stall interrupt");
}

void testSif1RefsIgnoresStadrWithoutSif1StallSelection() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t tagAddress = 0x0001F000U;
    constexpr std::uint32_t payloadAddress = 0x00021000U;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::uint32_t refsTag = 1U | (4U << 28U);
    constexpr std::uint64_t refsTagLow =
        static_cast<std::uint64_t>(refsTag) |
        (static_cast<std::uint64_t>(payloadAddress) << 32U);
    writeDmaTestQword(
        memory, tagAddress, refsTagLow, 0U,
        "seed REFS tag without SIF1 stall selection");
    writeDmaTestQword(memory, tagAddress + 16U, 7U << 28U, 0U,
                      "seed END tag following REFS when stall control is off");
    writeDmaTestQword(memory, payloadAddress,
                      0xAABBCCDDEEFF0011ULL, 0x2233445566778899ULL,
                      "seed REFS payload without STADR gate");

    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kStallAddress,
                          payloadAddress).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Tadr, tagAddress).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start REFS when D_CTRL.STD does not select SIF1");

    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Qwc() == 0U &&
              bus.iopBus().sif().sif1WordsAvailable() == 4U,
          "REFS acts as REF when SIF1 stall control is not selected");
}

void testSif1EeDmaSourceChainFeedsIopDma10AcrossFifoBackpressure() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    enableIopSifCompletionInterrupt(
        bus.iopBus(), true, "enable IOP DMA10 completion IRQ for backpressure test");

    constexpr std::uint32_t source = 0x00024000U;
    constexpr std::uint32_t destination = 0x00008000U;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    constexpr std::size_t payloadWordCount = 132U;
    constexpr std::uint32_t payloadQwordCount =
        static_cast<std::uint32_t>(payloadWordCount / 4U);
    constexpr std::uint32_t transferQwordCount = payloadQwordCount + 1U;
    constexpr std::uint32_t endHeader =
        transferQwordCount | (7U << 28U);

    writeDmaTestQword(memory, source, endHeader, 0U,
                      "seed D6 END tag for SIF1 FIFO backpressure integration");

    const std::uint64_t iopPacketHeader =
        static_cast<std::uint64_t>(0xC0000000U | destination) |
        (static_cast<std::uint64_t>(payloadWordCount) << 32U);
    writeDmaTestQword(memory, source + 16U, iopPacketHeader, 0U,
                      "seed DMA10 packet header before SIF1 payload");

    std::array<std::uint32_t, payloadWordCount> expected{};
    for (std::size_t i = 0U; i < expected.size(); ++i) {
        expected[i] = 0x5A000000U + static_cast<std::uint32_t>(i * 17U);
    }
    for (std::size_t qword = 0U; qword < payloadQwordCount; ++qword) {
        const std::size_t word = qword * 4U;
        const std::uint64_t low =
            static_cast<std::uint64_t>(expected[word]) |
            (static_cast<std::uint64_t>(expected[word + 1U]) << 32U);
        const std::uint64_t high =
            static_cast<std::uint64_t>(expected[word + 2U]) |
            (static_cast<std::uint64_t>(expected[word + 3U]) << 32U);
        writeDmaTestQword(
            memory,
            source + 32U + static_cast<std::uint32_t>(qword * 16U),
            low, high, "seed a unique SIF1 integration payload quadword");
    }

    check(bus.iopBus().write32(IopSifDma::kDma10Chcr,
                               IopSifDma::kStartMask),
          "start IOP DMA10 before the EE D6 producer");
    check(bus.iopBus().sifDmaUnit().channel10Active(),
          "IOP DMA10 waits for the incoming SIF1 packet");

    check(bus.write32(dmacBase | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Tadr, source).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "start D6 source-chain with 34 QWs for the DMA10 packet");

    check(bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Qwc() == 2U &&
              bus.iopBus().sif().sif1WordsAvailable() ==
                  IopSif::kFifoWordCapacity,
          "D6 fills the 128-word SIF1 FIFO and stalls with two QWs pending");

    bus.iopBus().advanceIopCycles(32U);
    check(bus.iopBus().sifDmaUnit().channel10Active() &&
              !bus.iopBus().sifDmaUnit().channel10BusError() &&
              bus.iopBus().sifDmaUnit().channel10Madr() ==
                  destination + 124U * sizeof(std::uint32_t) &&
              bus.iopBus().sif().sif1WordsAvailable() == 0U,
          "DMA10 consumes its header and 124 payload words, then waits for refill");

    check(bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Qwc() == 2U,
          "D6 remains pending until the EE-side DMA service advances");
    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Qwc() == 0U &&
              bus.iopBus().sif().sif1WordsAvailable() == 8U,
          "D6 resumes and publishes the final two payload QWs");

    bus.iopBus().advanceIopCycles(2U);
    check(!bus.iopBus().sifDmaUnit().channel10Active() &&
              !bus.iopBus().sifDmaUnit().channel10BusError() &&
              bus.iopBus().sif().sif1WordsAvailable() == 0U,
          "DMA10 resumes after refill and completes without a bus error");

    bool allWordsMatch = true;
    for (std::size_t i = 0U; i < expected.size(); ++i) {
        std::uint32_t actual = 0U;
        allWordsMatch = bus.iopBus().read32(
            destination + static_cast<std::uint32_t>(
                i * sizeof(std::uint32_t)),
            actual) && actual == expected[i] && allWordsMatch;
    }
    check(allWordsMatch,
          "SIF1 backpressure integration preserves all 132 words in IOP RAM order");
    check((bus.iopBus().interruptController().status() & (1U << 3U)) != 0U,
          "resumed IOP DMA10 completion raises its DMA interrupt source");
}

void testSif1EeDmaSourceChainFeedsIopDma10() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x0001C000U;
    constexpr std::uint32_t destination = 0x00005000U;
    constexpr std::uint32_t dma10Chcr = hardware_data::iop::kIopDmaChannels[10].chcr;
    constexpr std::uint32_t endHeader = 2U | (7U << 28U);
    writeDmaTestQword(memory, source, endHeader, 0U,
                      "seed D6 END tag for IOP DMA10 integration");
    writeDmaTestQword(
        memory, source + 16U,
        static_cast<std::uint64_t>(0xC0000000U | destination) |
            (static_cast<std::uint64_t>(4U) << 32U),
        0U, "seed IOP DMA10 SIF1 packet header in EE RAM");
    writeDmaTestQword(memory, source + 32U,
                      0xCAFEBABEDEADBEEFULL, 0xA0B0C0D001020304ULL,
                      "seed IOP DMA10 payload in EE RAM");

    check(bus.iopBus().write32(dma10Chcr, IopSifDma::kStartMask),
          "start IOP DMA10 before EE D6 fills the SIF1 FIFO");
    check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Tadr, source).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Qwc, 0U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask | (1U << 2U)).succeeded(),
          "send the SIF1 packet through D6 source-chain mode");
    const std::size_t queuedWords =
        bus.iopBus().sif().sif1WordsAvailable();
    check(queuedWords == 8U,
          "D6 source-chain emits one IOP DMA header QW and one payload QW");
    // EeMemoryBus advances EE-side DMA only; the IOP DMA10 consumer is
    // clocked independently by the IOP domain, so tick it explicitly here.
    bus.iopBus().advanceIopCycles(8U);

    std::array<std::uint32_t, 4U> received{};
    bool allWordsMatch = true;
    constexpr std::array<std::uint32_t, 4U> expected{
        0xDEADBEEFU, 0xCAFEBABEU, 0x01020304U, 0xA0B0C0D0U
    };
    for (std::size_t i = 0U; i < received.size(); ++i) {
        allWordsMatch = bus.iopBus().read32(
            destination + static_cast<std::uint32_t>(i * sizeof(std::uint32_t)),
            received[i]) && allWordsMatch;
    }
    check(!bus.iopBus().sifDmaUnit().channel10Active(),
          "IOP DMA10 terminates after receiving the SIF1 payload");
    check(!bus.iopBus().sifDmaUnit().channel10BusError(),
          "IOP DMA10 completes without a bus error");
    check(bus.iopBus().sif().sif1WordsAvailable() == 0U,
          "IOP DMA10 drains the SIF1 FIFO");
    check(allWordsMatch,
          "IOP DMA10 destination addresses are readable after completion");
    check(received == expected,
          "IOP DMA10 writes the D6 payload words to IOP RAM in order");
}

void testSif1NormalModeStallsBeforeCrossingStadr() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00022000U;
    constexpr std::uint32_t dmacBase = 0xA0000000U;
    writeDmaTestQword(memory, source,
                      0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL,
                      "seed first normal SIF1 QW for STADR gate");
    writeDmaTestQword(memory, source + 16U,
                      0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL,
                      "seed second normal SIF1 QW for STADR gate");

    check(bus.write32(dmacBase | EeDmac::kControl,
                      1U | (3U << 6U)).succeeded() &&
              bus.write32(dmacBase | EeDmac::kStatus, 1U << 29U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kStallAddress,
                          source + 16U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Madr, source).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Qwc, 2U).succeeded() &&
              bus.write32(dmacBase | EeDmac::kSif1Chcr,
                          EeDmac::kChcrStartMask).succeeded(),
          "start normal D6 while D_CTRL.STD selects SIF1");

    check(bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source &&
              bus.dmacUnit().sif1Qwc() == 2U &&
              bus.iopBus().sif().sif1WordsAvailable() == 0U,
          "normal SIF1 stalls the whole FIFO window before crossing STADR");
    check((bus.dmacUnit().status() &
              hardware_data::ee::kDmacStatusFields[1].mask) != 0U &&
              bus.dmacUnit().interruptPending(),
          "normal SIF1 stall raises masked SIS");

    check(bus.write32(dmacBase | EeDmac::kStallAddress,
                      source + 32U).succeeded(),
          "extend D_STADR to cover both normal-mode QWs");
    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source + 32U &&
              bus.dmacUnit().sif1Qwc() == 0U &&
              bus.iopBus().sif().sif1WordsAvailable() == 8U,
          "normal SIF1 resumes after D_STADR advances");

    std::array<std::uint32_t, 8U> received{};
    check(bus.iopBus().sif().popSif1ForIop(received.data(), received.size()) ==
              received.size(),
          "IOP receives the full normal-mode transfer after resume");
    const std::array<std::uint32_t, 8U> expected{
        0x55667788U, 0x11223344U, 0xDDEEFF00U, 0x99AABBCCU,
        0x89ABCDEFU, 0x01234567U, 0x76543210U, 0xFEDCBA98U
    };
    check(received == expected,
          "normal SIF1 preserves both quadwords across STADR stall/resume");
}

void testSif1EeDmaNormalTransferFeedsIopFifo() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00012000U;
    constexpr std::uint32_t chcr = 0xA0000000U | EeDmac::kSif1Chcr;
    constexpr std::uint32_t madr = 0xA0000000U | EeDmac::kSif1Madr;
    constexpr std::uint32_t qwc = 0xA0000000U | EeDmac::kSif1Qwc;
    constexpr std::uint32_t dmacStatus = 0xA0000000U | EeDmac::kStatus;

    const std::array<std::array<std::uint64_t, 2U>, 2U> payload{{
        {{0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL}},
        {{0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL}}
    }};
    for (std::size_t i = 0U; i < payload.size(); ++i) {
        writeDmaTestQword(memory, source + static_cast<std::uint32_t>(i * 16U),
                          payload[i][0], payload[i][1],
                          "seed SIF1 source quadword in EE RAM");
    }

    check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded(),
          "enable the EE DMAC before starting SIF1");
    check(bus.write32(madr, source).succeeded() &&
              bus.write32(qwc, 2U).succeeded(),
          "program SIF1 MADR and a two-quadword QWC");
    check(bus.write32(chcr, EeDmac::kChcrStartMask).succeeded(),
          "start the fixed-direction EE-to-IOP SIF1 normal transfer");

    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source + 32U &&
              bus.dmacUnit().sif1Qwc() == 0U,
          "SIF1 advances MADR by 16 bytes per accepted quadword and reaches QWC zero");

    std::uint32_t registerValue = 0U;
    check(bus.read32(chcr, registerValue).succeeded() &&
              (registerValue & EeDmac::kChcrStartMask) == 0U,
          "SIF1 completion clears CHCR.STR");
    check(bus.read32(dmacStatus, registerValue).succeeded() &&
              (registerValue & (1U << 6U)) != 0U &&
              (registerValue & EeDmac::kBusErrorInterruptMask) == 0U,
          "SIF1 completion latches channel 6 status without a bus error");

    check(bus.iopBus().sif().sif1WordsAvailable() == 8U,
          "two SIF1 quadwords become eight readable IOP FIFO words");
    std::array<std::uint32_t, 8U> received{};
    check(bus.iopBus().sif().popSif1ForIop(received.data(), received.size()) ==
              received.size(),
          "IOP consumes all words transferred by SIF1");
    const std::array<std::uint32_t, 8U> expected{
        0x55667788U, 0x11223344U, 0xDDEEFF00U, 0x99AABBCCU,
        0x89ABCDEFU, 0x01234567U, 0x76543210U, 0xFEDCBA98U
    };
    check(received == expected,
          "SIF1 serializes each EE quadword to the IOP FIFO in little-endian word order");
}

void testSif1DmaStallsAndResumesWhenIopFifoFreesSpace() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t source = 0x00014000U;
    writeDmaTestQword(memory, source, 0xCAFEBABE01234567ULL,
                      0x89ABCDEF76543210ULL,
                      "seed SIF1 QW before testing FIFO backpressure");
    std::array<std::uint32_t, IopSif::kFifoWordCapacity> filler{};
    for (std::size_t i = 0U; i < filler.size(); ++i) {
        filler[i] = 0xA0000000U + static_cast<std::uint32_t>(i);
    }
    constexpr std::size_t kFillerWords =
        IopSif::kFifoWordCapacity - 3U;
    check(bus.iopBus().sif().pushSif1FromEe(filler.data(), kFillerWords) ==
              kFillerWords,
          "leave exactly three free words in the SIF1 FIFO");

    check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Madr, source).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Qwc, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start SIF1 while the IOP input FIFO is full");
    check(bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source &&
              bus.dmacUnit().sif1Qwc() == 1U &&
              bus.iopBus().sif().sif1WordsAvailable() == kFillerWords,
          "three free words are insufficient, so SIF1 stalls without a partial QW");

    std::uint32_t drained = 0U;
    check(bus.iopBus().sif().popSif1ForIop(&drained, 1U) == 1U,
          "IOP frees one more word so a complete SIF1 quadword can fit");
    bus.advanceCycles(1U);
    check(!bus.dmacUnit().sif1TransferActive() &&
              bus.dmacUnit().sif1Madr() == source + 16U &&
              bus.dmacUnit().sif1Qwc() == 0U &&
              bus.iopBus().sif().sif1WordsAvailable() ==
                  IopSif::kFifoWordCapacity,
          "SIF1 resumes on the next service boundary and atomically fills all four released slots");
}

void testSif1DmaInvalidSourceRaisesBusError() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t invalidSource =
        static_cast<std::uint32_t>(EeMemory::kMainRamSize);
    check(bus.write32(0xA0000000U | EeDmac::kControl, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Madr, invalidSource).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Qwc, 1U).succeeded() &&
              bus.write32(0xA0000000U | EeDmac::kSif1Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start SIF1 with an out-of-range EE source address");
    std::uint32_t status = 0U;
    check(bus.read32(0xA0000000U | EeDmac::kSif1Chcr, status).succeeded() &&
              (status & EeDmac::kChcrStartMask) == 0U &&
              bus.read32(0xA0000000U | EeDmac::kStatus, status).succeeded() &&
              (status & EeDmac::kBusErrorInterruptMask) != 0U &&
              bus.iopBus().sif().sif1WordsAvailable() == 0U,
          "invalid SIF1 source terminates with BEIS without writing the IOP FIFO");
}

void testScratchpadDmaNormalTransfersBothDirectionsAndWrap() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t kUncached = 0xA0000000U;
    constexpr std::uint32_t kDmacControl = kUncached | EeDmac::kControl;
    constexpr std::uint32_t kDmacStatus = kUncached | EeDmac::kStatus;
    constexpr std::uint32_t kD8Chcr = kUncached | EeDmac::kSprFromChcr;
    constexpr std::uint32_t kD8Madr = kUncached | EeDmac::kSprFromMadr;
    constexpr std::uint32_t kD8Qwc = kUncached | EeDmac::kSprFromQwc;
    constexpr std::uint32_t kD8Sadr = kUncached | EeDmac::kSprFromSadr;
    constexpr std::uint32_t kD9Chcr = kUncached | EeDmac::kSprToChcr;
    constexpr std::uint32_t kD9Madr = kUncached | EeDmac::kSprToMadr;
    constexpr std::uint32_t kD9Qwc = kUncached | EeDmac::kSprToQwc;
    constexpr std::uint32_t kD9Sadr = kUncached | EeDmac::kSprToSadr;

    check(bus.write32(kDmacControl, 1U).succeeded(),
          "enable the EE DMAC before scratchpad transfers");

    // D8 copies the scratchpad into main RAM and wraps SADR at 16 KiB.
    constexpr std::uint32_t kD8Destination = 0x00100000U;
    const std::uint64_t d8FirstLow = 0x8877665544332211ULL;
    const std::uint64_t d8FirstHigh = 0x0F1E2D3C4B5A6978ULL;
    const std::uint64_t d8SecondLow = 0xFFEEDDCCBBAA0099ULL;
    const std::uint64_t d8SecondHigh = 0x1020304050607080ULL;
    check(memory.write64(EeMemory::kScratchpadBase + 0x3FF0U, d8FirstLow) &&
              memory.write64(EeMemory::kScratchpadBase + 0x3FF8U, d8FirstHigh) &&
              memory.write64(EeMemory::kScratchpadBase, d8SecondLow) &&
              memory.write64(EeMemory::kScratchpadBase + 8U, d8SecondHigh),
          "seed D8 source quadwords at the scratchpad end and beginning");

    check(bus.write32(kD8Madr, kD8Destination).succeeded() &&
              bus.write32(kD8Qwc, 2U).succeeded() &&
              bus.write32(kD8Sadr, 0x3FF0U).succeeded() &&
              bus.write32(kD8Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D8 normal-mode scratchpad-to-main-RAM transfer");
    bus.advanceCycles(1U);

    std::uint64_t value = 0U;
    check(memory.read64(kD8Destination, value) && value == d8FirstLow &&
              memory.read64(kD8Destination + 8U, value) && value == d8FirstHigh &&
              memory.read64(kD8Destination + 16U, value) && value == d8SecondLow &&
              memory.read64(kD8Destination + 24U, value) && value == d8SecondHigh,
          "D8 copies two complete quadwords across the scratchpad wrap");
    std::uint32_t reg = 0U;
    check(bus.read32(kD8Madr, reg).succeeded() && reg == kD8Destination + 32U &&
              bus.read32(kD8Sadr, reg).succeeded() && reg == 0x10U &&
              bus.read32(kD8Qwc, reg).succeeded() && reg == 0U,
          "D8 advances MADR, wraps SADR and retires QWC");
    check(bus.read32(kD8Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U &&
              bus.read32(kDmacStatus, reg).succeeded() && (reg & (1U << 8U)) != 0U,
          "D8 clears STR and latches the channel-8 completion flag");

    check(bus.write32(kDmacStatus, 1U << 8U).succeeded(),
          "acknowledge the D8 completion flag");
    check(bus.read32(kDmacStatus, reg).succeeded() && (reg & (1U << 8U)) == 0U,
          "D8 completion flag obeys DMAC_STAT write-one-to-clear");

    // D9 copies main RAM into the scratchpad, using the same circular SADR window.
    constexpr std::uint32_t kD9Source = 0x00200000U;
    const std::uint64_t d9FirstLow = 0xAABBCCDDEEFF0011ULL;
    const std::uint64_t d9FirstHigh = 0x2233445566778899ULL;
    const std::uint64_t d9SecondLow = 0xDEADBEEFCAFEBABEULL;
    const std::uint64_t d9SecondHigh = 0x0123456789ABCDEFULL;
    check(memory.write64(kD9Source, d9FirstLow) &&
              memory.write64(kD9Source + 8U, d9FirstHigh) &&
              memory.write64(kD9Source + 16U, d9SecondLow) &&
              memory.write64(kD9Source + 24U, d9SecondHigh),
          "seed D9 main-RAM source quadwords");

    check(bus.write32(kD9Madr, kD9Source).succeeded() &&
              bus.write32(kD9Qwc, 2U).succeeded() &&
              bus.write32(kD9Sadr, 0x3FF0U).succeeded() &&
              bus.write32(kD9Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D9 normal-mode main-RAM-to-scratchpad transfer");
    bus.advanceCycles(1U);

    check(memory.read64(EeMemory::kScratchpadBase + 0x3FF0U, value) &&
              value == d9FirstLow &&
              memory.read64(EeMemory::kScratchpadBase + 0x3FF8U, value) &&
              value == d9FirstHigh &&
              memory.read64(EeMemory::kScratchpadBase, value) &&
              value == d9SecondLow &&
              memory.read64(EeMemory::kScratchpadBase + 8U, value) &&
              value == d9SecondHigh,
          "D9 writes two main-RAM quadwords across the scratchpad wrap");
    check(bus.read32(kD9Madr, reg).succeeded() && reg == kD9Source + 32U &&
              bus.read32(kD9Sadr, reg).succeeded() && reg == 0x10U &&
              bus.read32(kD9Qwc, reg).succeeded() && reg == 0U,
          "D9 advances MADR, wraps SADR and retires QWC");
    check(bus.read32(kD9Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U &&
              bus.read32(kDmacStatus, reg).succeeded() && (reg & (1U << 9U)) != 0U,
          "D9 clears STR and latches the channel-9 completion flag");
}

void testScratchpadDmaHonorsGlobalEnableAndRejectsInvalidMainRam() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t kUncached = 0xA0000000U;
    constexpr std::uint32_t kDmacControl = kUncached | EeDmac::kControl;
    constexpr std::uint32_t kDmacStatus = kUncached | EeDmac::kStatus;
    constexpr std::uint32_t kD8Chcr = kUncached | EeDmac::kSprFromChcr;
    constexpr std::uint32_t kD8Madr = kUncached | EeDmac::kSprFromMadr;
    constexpr std::uint32_t kD8Qwc = kUncached | EeDmac::kSprFromQwc;
    constexpr std::uint32_t kD8Sadr = kUncached | EeDmac::kSprFromSadr;
    constexpr std::uint32_t kD9Chcr = kUncached | EeDmac::kSprToChcr;
    constexpr std::uint32_t kD9Madr = kUncached | EeDmac::kSprToMadr;
    constexpr std::uint32_t kD9Qwc = kUncached | EeDmac::kSprToQwc;
    constexpr std::uint32_t kD9Sadr = kUncached | EeDmac::kSprToSadr;

    constexpr std::uint32_t kInvalidMainRam = 0x02000000U;
    constexpr std::uint64_t kScratchSeed = 0xCAFEBABE12345678ULL;
    constexpr std::uint64_t kMainSeed = 0x0123456789ABCDEFULL;
    check(memory.write64(EeMemory::kScratchpadBase, kScratchSeed) &&
              memory.write64(0x00100000U, kMainSeed),
          "seed source data for DMA enable and address validation tests");

    // A request remains pending while global DMAE is clear and runs after it is enabled.
    check(bus.write32(kD8Madr, 0x00100020U).succeeded() &&
              bus.write32(kD8Qwc, 1U).succeeded() &&
              bus.write32(kD8Sadr, 0U).succeeded() &&
              bus.write32(kD8Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D8 while the global DMAC gate is disabled");
    bus.advanceCycles(1U);
    std::uint32_t reg = 0U;
    check(bus.read32(kD8Qwc, reg).succeeded() && reg == 1U &&
              (bus.read32(kD8Chcr, reg).succeeded() &&
               (reg & EeDmac::kChcrStartMask) != 0U),
          "D8 remains active without consuming QWC while DMAC is disabled");
    check(bus.write32(kDmacControl, 1U).succeeded(),
          "enable DMACE after the D8 request is pending");
    bus.advanceCycles(1U);
    std::uint64_t value = 0U;
    check(memory.read64(0x00100020U, value) && value == kScratchSeed,
          "D8 resumes and transfers after global DMAE is enabled");

    // The master-disable gate must hold a D9 request without partially writing SPR.
    constexpr std::uint32_t kDmacEnableWrite =
        kUncached | EeDmac::kEnableWrite;
    check(bus.write32(kDmacEnableWrite, EeDmac::kMasterDisableMask).succeeded(),
          "set the DMAC master-disable gate");
    check(bus.write32(kD9Madr, 0x00100000U).succeeded() &&
              bus.write32(kD9Qwc, 1U).succeeded() &&
              bus.write32(kD9Sadr, 0U).succeeded() &&
              bus.write32(kD9Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D9 while the DMAC master-disable gate is set");
    bus.advanceCycles(1U);
    check(bus.read32(kD9Qwc, reg).succeeded() && reg == 1U &&
              bus.read32(kD9Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) != 0U &&
              memory.read64(EeMemory::kScratchpadBase, value) &&
              value == kScratchSeed,
          "master-disable holds D9 without consuming QWC or modifying scratchpad");
    check(bus.write32(kDmacEnableWrite, 0U).succeeded(),
          "release the DMAC master-disable gate");
    bus.advanceCycles(1U);
    check(memory.read64(EeMemory::kScratchpadBase, value) && value == kMainSeed &&
              bus.read32(kD9Qwc, reg).succeeded() && reg == 0U &&
              bus.read32(kD9Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U,
          "D9 resumes from the saved quadword and completes after master-enable");

    // Restore the scratchpad seed so the invalid-source check below can prove
    // that a rejected transfer does not overwrite its destination.
    check(memory.write64(EeMemory::kScratchpadBase, kScratchSeed),
          "restore scratchpad sentinel before the invalid D9 source test");

    // Both channels must fail before touching data outside the EE's physical RAM.
    check(bus.write32(kDmacStatus, 1U << 15U).succeeded(),
          "clear the previous DMAC bus-error flag");
    check(bus.write32(kD8Madr, kInvalidMainRam).succeeded() &&
              bus.write32(kD8Qwc, 1U).succeeded() &&
              bus.write32(kD8Sadr, 0U).succeeded() &&
              bus.write32(kD8Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D8 with an invalid main-RAM destination");
    bus.advanceCycles(1U);
    check(bus.read32(kD8Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U &&
              bus.read32(kDmacStatus, reg).succeeded() &&
              (reg & EeDmac::kBusErrorInterruptMask) != 0U,
          "D8 rejects an invalid destination and raises DMAC BEIS");

    check(bus.write32(kDmacStatus, 1U << 15U).succeeded(),
          "clear D8 bus error before testing D9");
    check(bus.write32(kD9Madr, kInvalidMainRam).succeeded() &&
              bus.write32(kD9Qwc, 1U).succeeded() &&
              bus.write32(kD9Sadr, 0U).succeeded() &&
              bus.write32(kD9Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D9 with an invalid main-RAM source");
    bus.advanceCycles(1U);
    check(bus.read32(kD9Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U &&
              bus.read32(kDmacStatus, reg).succeeded() &&
              (reg & EeDmac::kBusErrorInterruptMask) != 0U,
          "D9 rejects an invalid source and raises DMAC BEIS");
    check(memory.read64(EeMemory::kScratchpadBase, value) && value == kScratchSeed,
          "invalid D9 source leaves its scratchpad destination untouched");
}

void testDmacPcrChannelEnableGatesAndResumesIndividualChannels() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t kUncached = 0xA0000000U;
    constexpr std::uint32_t kDmacControl = kUncached | EeDmac::kControl;
    constexpr std::uint32_t kDmacPcr = kUncached | EeDmac::kPriorityControl;
    constexpr std::uint32_t kD8Chcr = kUncached | EeDmac::kSprFromChcr;
    constexpr std::uint32_t kD8Madr = kUncached | EeDmac::kSprFromMadr;
    constexpr std::uint32_t kD8Qwc = kUncached | EeDmac::kSprFromQwc;
    constexpr std::uint32_t kD8Sadr = kUncached | EeDmac::kSprFromSadr;
    constexpr std::uint32_t kD9Chcr = kUncached | EeDmac::kSprToChcr;
    constexpr std::uint32_t kD9Madr = kUncached | EeDmac::kSprToMadr;
    constexpr std::uint32_t kD9Qwc = kUncached | EeDmac::kSprToQwc;
    constexpr std::uint32_t kD9Sadr = kUncached | EeDmac::kSprToSadr;

    constexpr std::uint32_t kPcrPriorityEnable = 1U << 31U;
    constexpr std::uint32_t kPcrD8Enable = 1U << 24U;
    constexpr std::uint32_t kPcrD9Enable = 1U << 25U;
    constexpr std::uint64_t kD8ScratchSeed = 0x8877665544332211ULL;
    constexpr std::uint64_t kD9MainSeed = 0x1020304050607080ULL;
    constexpr std::uint64_t kUnrestrictedSeed = 0xAABBCCDDEEFF0011ULL;

    check(bus.write32(kDmacControl, 1U).succeeded(),
          "enable the EE DMAC for D_PCR channel-enable tests");
    check(memory.write64(EeMemory::kScratchpadBase, kD8ScratchSeed) &&
              memory.write64(0x00100010U, kD9MainSeed) &&
              memory.write64(0x00100020U, kUnrestrictedSeed),
          "seed independent D8 and D9 transfer sources");

    // With PCE set, only channel 8 is enabled. D9 must remain queued while
    // D8 is allowed to complete through the same scratchpad service routine.
    check(bus.write32(kDmacPcr, kPcrPriorityEnable | kPcrD8Enable).succeeded(),
          "enable D_PCR priority gating for D8 only");
    check(bus.write32(kD9Madr, 0x00100010U).succeeded() &&
              bus.write32(kD9Qwc, 1U).succeeded() &&
              bus.write32(kD9Sadr, 0x10U).succeeded() &&
              bus.write32(kD9Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D9 while its D_PCR channel-enable bit is clear");
    check(bus.write32(kD8Madr, 0x00100000U).succeeded() &&
              bus.write32(kD8Qwc, 1U).succeeded() &&
              bus.write32(kD8Sadr, 0U).succeeded() &&
              bus.write32(kD8Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start the enabled D8 channel while D9 is waiting");

    std::uint32_t reg = 0U;
    std::uint64_t value = 0U;
    check(memory.read64(0x00100000U, value) && value == kD8ScratchSeed &&
              bus.read32(kD8Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U,
          "D8 completes while the disabled D9 channel is pending");
    check(bus.read32(kD9Qwc, reg).succeeded() && reg == 1U &&
              bus.read32(kD9Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) != 0U &&
              memory.read64(EeMemory::kScratchpadBase + 0x10U, value) &&
              value == 0U,
          "D_PCR blocks D9 without blocking D8 or modifying D9's destination");

    check(bus.write32(kDmacPcr,
                      kPcrPriorityEnable | kPcrD8Enable | kPcrD9Enable).succeeded(),
          "enable D9 through D_PCR while its transfer is pending");
    check(memory.read64(EeMemory::kScratchpadBase + 0x10U, value) &&
              value == kD9MainSeed &&
              bus.read32(kD9Qwc, reg).succeeded() && reg == 0U &&
              bus.read32(kD9Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U,
          "D9 resumes from its saved registers and completes when enabled");

    // When PCE is clear, CDE is ignored and legacy channel behavior remains.
    check(bus.write32(kDmacPcr, 0U).succeeded(),
          "disable D_PCR channel gating while clearing CDE");
    check(bus.write32(kD9Madr, 0x00100020U).succeeded() &&
              bus.write32(kD9Qwc, 1U).succeeded() &&
              bus.write32(kD9Sadr, 0x20U).succeeded() &&
              bus.write32(kD9Chcr, EeDmac::kChcrStartMask).succeeded(),
          "start D9 with PCE clear and CDE zero");
    check(memory.read64(EeMemory::kScratchpadBase + 0x20U, value) &&
              value == kUnrestrictedSeed &&
              bus.read32(kD9Chcr, reg).succeeded() &&
              (reg & EeDmac::kChcrStartMask) == 0U,
          "D_PCR CDE is ignored when PCE is clear");
}

void testBootstrapMmioAndEeRootCounters() {
    using namespace droidsx2::core::ps2;
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);

    constexpr std::uint32_t dmacExtension = 0xB000F500U;
    const auto mmioWrite = bus.write32(dmacExtension, 0xFFFFFFFFU);
    check(mmioWrite.succeeded() && mmioWrite.physicalAddress == 0x1000F500U,
          "BIOS bootstrap write to the extended DMA register window is accepted");
    std::uint32_t mmioReadBack = 0U;
    const auto mmioRead = bus.read32(dmacExtension, mmioReadBack);
    check(mmioRead.succeeded() && mmioReadBack == 0xFFFFFFFFU,
          "extended DMA register storage round-trips the written value");

    constexpr std::uint32_t timer0Count = 0xB0000000U;
    constexpr std::uint32_t timer0Mode = 0xB0000010U;
    check(bus.write32(timer0Mode, 0x80U).succeeded(),
          "EE timer 0 can be enabled with bus-clock source 0");
    check(bus.write32(timer0Count, 0U).succeeded(),
          "EE timer 0 count can be reset");
    bus.advanceCycles(20U);
    std::uint32_t count = 0U;
    check(bus.read32(timer0Count, count).succeeded() && count == 10U,
          "EE timer 0 bus-clock source increments at the divide-by-two rate");

    check(bus.write32(timer0Mode, 0x83U).succeeded(),
          "EE timer 0 accepts the BIOS-selected HBlank clock source");
    check(bus.write32(timer0Count, 0U).succeeded(),
          "EE timer 0 can be reset before HBlank sampling");
    bus.advanceCycles(EeTimers::kBootstrapHblankCycles - 21U);
    check(bus.read32(timer0Count, count).succeeded() && count == 0U,
          "HBlank timer does not advance before a bootstrap scanline pulse");
    bus.advanceCycles(1U);
    check(bus.read32(timer0Count, count).succeeded() && count == 1U,
          "EE timer 0 advances once at the bootstrap HBlank cadence");
    check(bus.read32(timer0Mode, count).succeeded() && (count & 0x83U) == 0x83U,
          "EE timer mode register preserves the BIOS clock and enable bits");
}
} // namespace

int main() {
    testDirectMappedKernelSegments();
    testCodePageStampTracksWritesAndTlbRemaps();
    testTlbReadWritePath();
    testTranslationAndMemoryFaults();
    test128BitAlignedMemoryAccess();
    testPcsx2EeMmioMapClassification();
    testUnimplementedMmioReportsKnownRegionAndBusError();
    testPcsx2IopHardwarePage3ToolRegisters();
    testPcsx2GsPrivilegedRegisters();
    testPcsx2Gs128BitRegisterAccessAndBusDirection();
    testPcsx2GsRegisterPage0SMode1Write();
    testGifRegistersAndPath2Fifo();
    testBootstrapMmioAndEeRootCounters();
    testSif0CntsUpdatesStadrOnlyWhenSif0StallControlIsSelected();
    testSif0DmaDestinationChainConsumesEndTagAndWritesPayload();
    testSif0DmaDestinationChainStallsAndResumesAfterFifoUnderflow();
    testIopDma9Sif0EeD5EndToEndTransfer();
    testIopDma9Sif0EeD5EndToEndUnderflowResume();
    testSif0EeDmaNormalTransferConsumesIopFifo();
    testSif0DmaStallsOnShortFifoAndResumesWithoutLosingData();
    testSif0DmaInvalidDestinationPreservesIopFifo();
    testSif2D7InvalidDestinationPreservesFifoAndRaisesBusError();
    testSif2D7WaitsForGlobalDmacAndMasterEnable();
    testSif2D7CompletionRaisesMaskedEeDmacInterrupt();
    testSif2D7StallsOnEmptyAndFullFifo();
    testSif2NormalDmaBothDirectionsAndFifoBackpressure();
    testScratchpadDmaNormalTransfersBothDirectionsAndWrap();
    testScratchpadDmaHonorsGlobalEnableAndRejectsInvalidMainRam();
    testDmacPcrChannelEnableGatesAndResumesIndividualChannels();
    testSif1SourceTagVariantsAndUnsupportedCallRetFallback();
    testSif1EeDmaSourceChainStreamsCntThenEndPayload();
    testSif1EeDmaSourceChainStallsAndResumesOnFifoBackpressure();
    testSif1EeDmaSourceChainTteForwardsTagBeforePayload();
    testSif1RefsStallsAtStadrAndResumes();
    testSif1RefsIgnoresStadrWithoutSif1StallSelection();
    testSif1NormalModeStallsBeforeCrossingStadr();
    testSif1EeDmaSourceChainFeedsIopDma10AcrossFifoBackpressure();
    testSif1EeDmaSourceChainFeedsIopDma10();
    testSif1EeDmaNormalTransferFeedsIopFifo();
    testSif1DmaStallsAndResumesWhenIopFifoFreesSpace();
    testSif1DmaInvalidSourceRaisesBusError();
    testVif1D1DmaReadsGsLocalToHostIntoEeRam();
    testVif1D1ReadbacksPsmct16AndPsmct16sToRamAndScratchpad();
    testVif1D1ReadbacksAllIndexedFormats();
    testVif1D1ScratchpadDestinationWrapsAt16KiB();
    testVif1D1RejectsOutOfRangeDestinationWithoutConsumingFifo();
    testVif1ReverseFifoCapsAt16AndRefillsDuringD1();
    testVif1D1DestinationChainConsumesPeripheralTags();
    testVif1D1DestinationChainRejectsSourceChainTagIds();
    testVif1D1DestinationChainTieIrqStopsAfterPayload();
    testVif1D1DestinationChainIgnoresTagIrqWhenTieDisabled();
    testVif1D1DestinationChainTransfersInitialQwcBeforeFirstTag();
    testVif1D1DestinationChainRejectsInvalidDestinationWithoutConsumingPayload();
    testVif1D1DestinationChainRejectsMisalignedDestinationWithoutConsumingPayload();
    testVif1D1DestinationChainWrapsScratchpad();
    testVif1D1DestinationChainStallsAndResumesAfterSourceUnderrun();
    testGifDmaChannel2NormalTransfer();
    testGifDmaRegListDispatchesGsRegisters();
    testGifImageUploadPath2Psmct32PageWrap();
    testGifImageUploadPath3DmaPsmct32();
    testGifImageUploadPath2Psmct16PageAndVramWrap();
    testGifImageUploadPath2Psmct24ContinuousBitstream();
    testGifImageUploadPath2Psmt8PageAndVramWrap();
    testPsmt4RejectsInvalidTransferAlignment();
    testGifImageUploadPath2Psmt4PageAndVramWrap();
    testPsmt4SwizzleRoundTripsOneCompleteBlock();
    testPsmt4NibbleWritesPreserveAdjacentLane();
    testPsmt8RejectsInvalidTransferAlignment();
    testPsmt8SwizzleRoundTripsOneCompleteBlock();
    testPsmt8ByteLanesAliasGsWordStorage();
    testGifDmaPhysicalAddressAliasMask();
    testGifDmaInvalidSourceRaisesBusError();
    testGifDmaPathArbitrationAndFifoBackpressure();
    testGifDmaChainScratchpadSourceWrap();
    testGifDmaChainTagsCallReturnAndRefsStall();
    testGifDmaNestedCallReturnStack();
    testGifDmaChainRefeAndTagInterrupt();
    testScratchpadTlbMapping();

    if (failures != 0) {
        std::cerr << failures << " EE memory bus test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE memory bus tests passed.\n";
}
