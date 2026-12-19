#include "droidsx2/core/ps2/iop_memory.hpp"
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

}
int main() {
    testRamAliasesAndWidths();
    testSharedBiosRom0();
    testEeBusMirrorsEightMiBApertureToTwoMiBBacking();
    if(failures) {
        std::cerr<<failures<<" IOP memory test(s) failed.\n";
        return 1;
    }
    std::cout<<"All Droidsx2 IOP memory tests passed.\n";
    return 0;
}
