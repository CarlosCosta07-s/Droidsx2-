#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"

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
    testScratchpadTlbMapping();

    if (failures != 0) {
        std::cerr << failures << " EE memory bus test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE memory bus tests passed.\n";
}
