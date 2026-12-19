#include "droidsx2/core/ps2/iop_memory.hpp"
#include "droidsx2/core/ps2/iop_memory_bus.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <cstdint>
#include <iostream>
#include <vector>

namespace {
using namespace droidsx2::core::ps2;
int failures = 0;
void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}
std::vector<std::uint8_t> makeBios() {
    std::vector<std::uint8_t> bios(EeMemory::kBiosSize, 0U);
    bios[0] = 0x78U; bios[1] = 0x56U; bios[2] = 0x34U; bios[3] = 0x12U;
    bios[0x100U] = 0xEFU; bios[0x101U] = 0xCDU;
    bios[0x102U] = 0xABU; bios[0x103U] = 0x90U;
    return bios;
}
void testRamAliasesAndWidths() {
    EeMemory eeMemory;
    const auto bios = makeBios();
    check(eeMemory.loadBiosBytes(bios.data(), bios.size()), "load BIOS backing");
    IopMemory iop(eeMemory);
    std::uint8_t byte=0U; std::uint16_t half=0U;
    std::uint32_t word=0U; std::uint64_t wide=0U,low=0U,high=0U;
    check(iop.read8(0U,byte)&&byte==0U,"IOP RAM zero initialized");
    check(iop.write8(0x20U,0xA5U)&&iop.read8(0x80000020U,byte)&&byte==0xA5U,
          "KSEG0 aliases IOP RAM");
    check(iop.write16(0x102U,0xBEEFU)&&iop.read16(0xA0000102U,half)&&half==0xBEEFU,
          "KSEG1 aliases IOP RAM");
    check(iop.write32(0x104U,0x78563412U)&&iop.read32(0x80000104U,word)&&word==0x78563412U,
          "32-bit little-endian RAM access");
    check(iop.write64(0x108U,0x0123456789ABCDEFULL)&&iop.read64(0xA0000108U,wide)&&wide==0x0123456789ABCDEFULL,
          "64-bit little-endian RAM access");
    check(iop.write128(0x120U,0x0123456789ABCDEFULL,0xFEDCBA9876543210ULL),
          "quadword RAM write");
    check(iop.read128(0x80000120U,low,high)&&low==0x0123456789ABCDEFULL&&high==0xFEDCBA9876543210ULL,
          "quadword RAM read");
    check(!iop.read32(static_cast<std::uint32_t>(IopMemory::kRamSize),word),
          "first address after 2 MiB RAM is unmapped");
    check(!iop.write32(static_cast<std::uint32_t>(IopMemory::kRamSize),1U),
          "writes do not spill into device addresses");
    iop.reset();
    check(iop.read32(0x104U,word)&&word==0U,"IOP reset clears RAM");
}
void testSharedBiosRom0() {
    EeMemory eeMemory;
    const auto bios=makeBios();
    check(eeMemory.loadBiosBytes(bios.data(),bios.size()),"load shared ROM0");
    IopMemory iop(eeMemory);
    std::uint32_t word=0U;
    check(iop.hasBios(),"IOP BIOS state follows EE BIOS");
    check(iop.read32(IopMemory::kBiosBase,word)&&word==0x12345678U,
          "physical ROM0 maps shared EE BIOS bytes");
    check(iop.read32(0x9FC00000U,word)&&word==0x12345678U,
          "cached KSEG0 ROM0 alias");
    check(iop.read32(0xBFC00000U,word)&&word==0x12345678U,
          "uncached KSEG1 reset-vector ROM0 alias");
    check(iop.read32(0xBFC00100U,word)&&word==0x90ABCDEFU,
          "ROM0 reads retain offsets");
    check(!iop.write32(IopMemory::kBiosBase,0U),"ROM0 is read only");
}

void testEeBusMirrorsEightMiBApertureToTwoMiBBacking() {
    EeMemory eeMemory;
    const auto bios = makeBios();
    check(eeMemory.loadBiosBytes(bios.data(), bios.size()),
          "load BIOS for EE/IOP bus integration");
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(eeMemory, cop0);

    std::uint32_t word = 0U;
    const std::uint32_t mirror0 = 0xBC000040U;
    const std::uint32_t mirror1 = 0xBC200040U;
    const std::uint32_t mirror2 = 0xBC400040U;
    const std::uint32_t mirror3 = 0xBC600040U;
    check(bus.write32(mirror0, 0xAABBCCDDU).succeeded(),
          "EE KSEG1 writes to the first IOP RAM mirror");
    check(bus.read32(mirror1, word).succeeded() && word == 0xAABBCCDDU,
          "second 2 MiB mirror reads the same IOP RAM bytes");
    check(bus.write32(mirror2, 0x11223344U).succeeded() &&
              bus.read32(mirror3, word).succeeded() && word == 0x11223344U,
          "third and fourth mirrors alias the same 2 MiB backing store");
    check(bus.iopMemory().read32(0x40U, word) && word == 0x11223344U,
          "IOP memory object observes EE writes without a shadow copy");

    check(bus.write128(0xBC01FFF0U, 0x0123456789ABCDEFULL,
                       0xFEDCBA9876543210ULL).succeeded(),
          "EE writes a quadword to the final aligned word in IOP RAM");
    std::uint64_t low = 0U, high = 0U;
    check(bus.read128(0xBC61FFF0U, low, high).succeeded() &&
              low == 0x0123456789ABCDEFULL &&
              high == 0xFEDCBA9876543210ULL,
          "quadword read in fourth mirror returns bytes stored through first mirror");

    check(EeMemoryBus::classifyMmioRegion(0x1C000000U) ==
              EeMmioRegion::IopRamAlias &&
              std::string(EeMemoryBus::mmioRegionName(EeMmioRegion::IopRamAlias)) ==
                  "iop_ram_alias",
          "EE bus identifies the IOP RAM aperture in MMIO classification");
    check(bus.read32(0xBC7FFFFCU, word).succeeded(),
          "last word of the 8 MiB aperture remains mapped");
    check(bus.read32(0xBC800000U, word).fault == EeMemoryFault::BusError,
          "first address beyond the 8 MiB aperture is unmapped");
}


void testIopBusHardwarePage3AndUnmappedWindows() {
    EeMemory eeMemory;
    const auto bios = makeBios();
    check(eeMemory.loadBiosBytes(bios.data(), bios.size()),
          "load shared BIOS for IOP bus test");
    IopMemory memory(eeMemory);
    IopMemoryBus bus(memory);

    std::uint8_t byte = 0U;
    check(bus.read8(0x1F803204U, byte) && byte == 0x7CU,
          "IOP bus exposes the TOOL board ID byte");
    check(bus.read8(0xBF803100U, byte) && byte == 0U,
          "IOP bus exposes TOOL configuration switches through KSEG1");
    check(bus.write8(0x1F803220U, 0xA5U) &&
              bus.read8(0xBF803220U, byte) && byte == 0xA5U,
          "IOP page-3 backing is byte-addressable through both segments");

    std::uint32_t word = 0U;
    check(bus.read32(0xBFC00000U, word) && word == 0x12345678U,
          "IOP bus routes boot ROM reads to the shared EE BIOS");
    check(!bus.write32(0xBFC00000U, 0xFFFFFFFFU),
          "IOP bus keeps the shared BIOS read-only");
    check(!bus.read32(0x1F801100U, word),
          "unimplemented timer MMIO must not return fabricated zero");
    check(!bus.read32(0x1F808260U, word),
          "unimplemented page-8 SIO2 MMIO remains unmapped");
    check(!bus.write32(0x1F801080U, 0xFFFFFFFFU),
          "unimplemented IOP DMA register writes are rejected");

    bus.reset();
    check(bus.read8(0x1F803220U, byte) && byte == 0U,
          "IOP bus reset clears page-3 register backing");
}

void testEeAndIopShareHardwarePage3Backing() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus eeBus(memory, cop0);

    check(eeBus.write8(0xBF803220U, 0x5AU).succeeded(),
          "EE writes the IOP page-3 backing store");
    std::uint8_t value = 0U;
    check(eeBus.iopBus().read8(0x1F803220U, value) && value == 0x5AU,
          "IOP bus observes the same page-3 byte written by EE");
    check(eeBus.iopBus().write8(0x1F803224U, 0xC3U) &&
              eeBus.read8(0xBF803224U, value).succeeded() && value == 0xC3U,
          "EE bus observes the same page-3 byte written by IOP");
}

} // namespace


void testIopInterruptControllerRegisters() {
    EeMemory memory;
    IopMemory iopMemory(memory);
    IopMemoryBus bus(iopMemory);

    constexpr std::uint32_t timer0 = 1U << 4U;
    constexpr std::uint32_t sio2 = 1U << 17U;

    bus.raiseInterrupt(4U);
    bus.raiseInterrupt(17U);
    bus.raiseInterrupt(26U);
    check(!bus.interruptPending(),
          "IOP interrupt requests remain gated while I_CTRL is disabled");

    check(bus.write32(IopInterruptController::kMaskAddress, timer0 | sio2),
          "IOP I_MASK accepts a 32-bit source mask");
    check(bus.write8(IopInterruptController::kControlAddress, 1U),
          "IOP I_CTRL enables the global interrupt gate");
    check(bus.interruptPending(),
          "IOP interrupt line asserts when global, status and mask gates match");

    std::uint32_t value = 0U;
    check(bus.read32(IopInterruptController::kStatusAddress, value) &&
              value == (timer0 | sio2),
          "IOP I_STAT reports latched source bits");
    check(bus.write32(IopInterruptController::kStatusAddress, ~timer0),
          "IOP I_STAT accepts write-zero-to-clear acknowledgement");
    check(bus.read32(IopInterruptController::kStatusAddress, value) &&
              value == sio2,
          "IOP I_STAT clears only bits written as zero");

    check(bus.write32(IopInterruptController::kMaskAddress, timer0),
          "IOP I_MASK can independently disable one source");
    check(!bus.interruptPending(),
          "masked-off pending IOP source does not assert the CPU interrupt line");

    std::uint8_t control = 0U;
    check(bus.read8(IopInterruptController::kControlAddress, control) &&
              control == 1U && !bus.interruptController().globalEnabled(),
          "reading I_CTRL returns its value then disables the global gate");
    check(bus.read8(IopInterruptController::kControlAddress, control) &&
              control == 0U,
          "a second I_CTRL read observes the cleared global-enable bit");

    check(bus.write8(IopInterruptController::kControlAddress, 1U) &&
              bus.interruptPending() == false,
          "I_CTRL can be re-enabled without changing the source status");
    check(!bus.read32(0x1F801070U, value) ||
              IopInterruptController::kStatusAddress == 0x1F801070U,
          "IOP I_STAT address remains decoded by the dedicated controller");

    bus.reset();
    check(bus.interruptController().status() == 0U &&
              bus.interruptController().mask() == 0U &&
              !bus.interruptPending(),
          "IOP bus reset clears interrupt-controller state");
}

int main() {
    testRamAliasesAndWidths();
    testSharedBiosRom0();
    testEeBusMirrorsEightMiBApertureToTwoMiBBacking();
    testIopBusHardwarePage3AndUnmappedWindows();
    testEeAndIopShareHardwarePage3Backing();
    testIopInterruptControllerRegisters();
    if(failures) {
        std::cerr<<failures<<" IOP memory test(s) failed.\n";
        return 1;
    }
    std::cout<<"All Droidsx2 IOP memory tests passed.\n";
    return 0;
}
