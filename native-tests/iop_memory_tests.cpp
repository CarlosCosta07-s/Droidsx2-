#include "droidsx2/core/ps2/iop_memory.hpp"
#include "droidsx2/core/ps2/iop_memory_bus.hpp"
#include "droidsx2/core/ps2/iop_clock.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"

#include <array>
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
    check(iop.write32(0x201U, 0xA1B2C3D4U) &&
              iop.read32(0x201U, word) && word == 0xA1B2C3D4U,
          "unaligned 32-bit access keeps little-endian byte order");
    check(iop.write64(0x207U, 0x8877665544332211ULL) &&
              iop.read64(0x207U, wide) && wide == 0x8877665544332211ULL,
          "unaligned 64-bit access remains safe");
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
    std::uint64_t wide = 0U;
    check(iop.read64(IopMemory::kBiosBase, wide) && wide == 0x12345678ULL,
          "64-bit ROM0 reads use the shared EE memory path");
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
    check(!bus.read32(0x1F801130U, word),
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
    check(bus.read32(IopInterruptController::kStatusAddress, value) &&
              value == sio2,
          "re-enabling I_CTRL does not alter the latched I_STAT source bits");

    bus.reset();
    check(bus.interruptController().status() == 0U &&
              bus.interruptController().mask() == 0U &&
              !bus.interruptPending(),
          "IOP bus reset clears interrupt-controller state");
}


void testIopTimersCompareAndModeReadFlags() {
    EeMemory memory;
    IopMemory iopMemory(memory);
    IopMemoryBus bus(iopMemory);

    constexpr std::uint32_t timer0 = IopTimers::kTimerBases[0];
    constexpr std::uint32_t compareIrq = 1U << 4U;
    constexpr std::uint32_t repeat = 1U << 6U;

    std::uint32_t value = 0U;
    check(bus.read32(timer0, value) && value == 0U,
          "IOP timer 0 COUNT starts at zero");
    check(bus.write32(timer0 + IopTimers::kTargetOffset, 3U),
          "IOP timer 0 TARGET accepts a 32-bit value");
    check(bus.write32(timer0 + IopTimers::kModeOffset, compareIrq | repeat),
          "IOP timer 0 MODE resets and enables its interrupt latch");
    check(bus.read32(timer0 + IopTimers::kModeOffset, value) &&
              (value & (1U << 10U)) != 0U,
          "writing IOP timer MODE sets the interrupt-enable status bit");

    bus.advanceIopCycles(2U);
    check(bus.read32(timer0, value) && value == 2U,
          "IOP timer 0 advances from system cycles");
    check(bus.interruptController().status() == 0U,
          "IOP timer compare does not fire before TARGET");

    bus.advanceIopCycles(1U);
    check(bus.read32(timer0, value) && value == 3U,
          "IOP timer 0 reaches TARGET");
    check((bus.interruptController().status() & (1U << 4U)) != 0U,
          "IOP timer 0 compare raises I_STAT source 4");
    check(bus.read32(timer0 + IopTimers::kModeOffset, value) &&
              (value & (1U << 11U)) != 0U,
          "IOP timer MODE exposes the compare-raised flag");
    check(bus.read32(timer0 + IopTimers::kModeOffset, value) &&
              (value & (1U << 11U)) == 0U,
          "reading timer MODE clears the compare-raised flag");

    bus.advanceIopCycles(3U);
    check(bus.read32(timer0, value) && value == 6U,
          "IOP timer continues past TARGET when zero-return is disabled");
    check((bus.interruptController().status() & (1U << 4U)) != 0U,
          "repeat compare IRQ remains latched in I_STAT");
}

void testIopTimersOneShotZeroReturnAndOverflow() {
    EeMemory memory;
    IopMemory iopMemory(memory);
    IopMemoryBus bus(iopMemory);

    constexpr std::uint32_t timer0 = IopTimers::kTimerBases[0];
    constexpr std::uint32_t timer1 = IopTimers::kTimerBases[1];
    constexpr std::uint32_t compareIrq = 1U << 4U;
    constexpr std::uint32_t overflowIrq = 1U << 5U;
    constexpr std::uint32_t zeroReturn = 1U << 3U;

    std::uint32_t value = 0U;
    check(bus.write32(timer0 + IopTimers::kTargetOffset, 2U),
          "timer 0 target configured for one-shot");
    check(bus.write32(timer0 + IopTimers::kModeOffset,
                      compareIrq | zeroReturn),
          "timer 0 one-shot and zero-return mode configured");
    bus.advanceIopCycles(2U);
    check(bus.read32(timer0, value) && value == 0U,
          "zero-return timer resets at TARGET");
    check(bus.read32(timer0 + IopTimers::kModeOffset, value) &&
              (value & (1U << 10U)) == 0U,
          "one-shot compare clears the interrupt-enable status bit");

    bus.advanceIopCycles(4U);
    check((bus.interruptController().status() & (1U << 4U)) != 0U,
          "one-shot timer preserves its already-raised I_STAT request");
    check(bus.read32(timer0 + IopTimers::kModeOffset, value) &&
              (value & (1U << 11U)) == 0U,
          "one-shot timer does not raise another compare flag after disabling");

    check(bus.write32(timer1 + IopTimers::kModeOffset, overflowIrq),
          "timer 1 overflow IRQ enabled");
    check(bus.write32(timer1, 0xFFFFU),
          "timer 1 COUNT can be initialized at its 16-bit maximum");
    bus.advanceIopCycles(1U);
    check(bus.read32(timer1, value) && value == 0U,
          "16-bit IOP timer wraps to zero");
    check((bus.interruptController().status() & (1U << 5U)) != 0U,
          "timer 1 overflow raises I_STAT source 5");
    check(bus.read32(timer1 + IopTimers::kModeOffset, value) &&
              (value & (1U << 12U)) != 0U,
          "timer MODE exposes the overflow-raised flag");
}

void testIopTimerWidthsPrescalersAndExternalClock() {
    EeMemory memory;
    IopMemory iopMemory(memory);
    IopMemoryBus bus(iopMemory);

    constexpr std::uint32_t timer2 = IopTimers::kTimerBases[2];
    constexpr std::uint32_t timer3 = IopTimers::kTimerBases[3];
    constexpr std::uint32_t timer4 = IopTimers::kTimerBases[4];
    constexpr std::uint32_t timer1 = IopTimers::kTimerBases[1];

    std::uint32_t value = 0U;
    check(bus.write32(timer2 + IopTimers::kModeOffset, 1U << 9U),
          "timer 2 /8 prescaler can be selected");
    bus.advanceIopCycles(7U);
    check(bus.read32(timer2, value) && value == 0U,
          "timer 2 /8 prescaler holds its count for seven source cycles");
    bus.advanceIopCycles(1U);
    check(bus.read32(timer2, value) && value == 1U,
          "timer 2 /8 prescaler advances on its eighth source cycle");

    check(bus.write32(timer4 + IopTimers::kModeOffset, 3U << 13U),
          "timer 4 /256 prescaler can be selected");
    bus.advanceIopCycles(255U);
    check(bus.read32(timer4, value) && value == 0U,
          "timer 4 /256 prescaler accumulates partial cycles");
    bus.advanceIopCycles(1U);
    check(bus.read32(timer4, value) && value == 1U,
          "timer 4 /256 prescaler emits one timer tick after 256 cycles");

    check(bus.write32(timer3 + IopTimers::kModeOffset, 1U << 5U),
          "timer 3 overflow IRQ configured");
    check(bus.write32(timer3, 0xFFFFFFFEU),
          "timer 3 accepts a full 32-bit starting count");
    bus.advanceIopCycles(2U);
    check(bus.read32(timer3, value) && value == 0U,
          "timer 3 uses a 32-bit counter width");

    check(bus.write32(timer1 + IopTimers::kModeOffset, 1U << 8U),
          "timer 1 selects its external HBlank clock");
    bus.advanceIopCycles(100U);
    check(bus.read32(timer1, value) && value == 0U,
          "external-clock timer does not consume system cycles");
    check(bus.advanceExternalTimerTicks(1U, 4U),
          "timer 1 accepts four explicit external ticks");
    check(bus.read32(timer1, value) && value == 4U,
          "timer 1 advances only for externally supplied HBlank ticks");
    check(!bus.advanceExternalTimerTicks(2U, 1U),
          "timer 2 rejects an unsupported external clock input");
    check(!bus.advanceExternalTimerTicks(6U, 1U),
          "invalid external timer index is rejected");
}


void testIopTimerToggleInterruptMode() {
    EeMemory memory;
    IopMemory iopMemory(memory);
    IopMemoryBus bus(iopMemory);
    constexpr std::uint32_t timer = IopTimers::kTimerBases[0];
    constexpr std::uint32_t irqSource = 1U << 4U;
    constexpr std::uint32_t mode =
        (1U << 3U) | (1U << 4U) | (1U << 6U) | (1U << 7U);

    check(bus.write32(timer + IopTimers::kTargetOffset, 1U),
          "toggle timer target configured");
    check(bus.write32(timer + IopTimers::kModeOffset, mode),
          "toggle/repeat/zero-return timer mode configured");

    bus.advanceIopCycles(1U);
    check((bus.interruptController().status() & irqSource) != 0U,
          "toggle timer raises an IRQ when interrupt-enable toggles 1 to 0");
    std::uint32_t modeValue = 0U;
    check(bus.read32(timer + IopTimers::kModeOffset, modeValue) &&
              (modeValue & (1U << 10U)) == 0U &&
              (modeValue & (1U << 11U)) != 0U,
          "toggle timer exposes disabled INTF and compare flag after first event");

    check(bus.write32(IopInterruptController::kStatusAddress, ~irqSource),
          "test acknowledges first toggle timer IRQ");
    bus.advanceIopCycles(1U);
    check((bus.interruptController().status() & irqSource) == 0U,
          "toggle timer does not raise an IRQ when INTF toggles 0 to 1");
    check(bus.read32(timer + IopTimers::kModeOffset, modeValue) &&
              (modeValue & (1U << 10U)) != 0U &&
              (modeValue & (1U << 11U)) == 0U,
          "toggle timer re-enables INTF without setting compare IRQ flag");

    bus.advanceIopCycles(1U);
    check((bus.interruptController().status() & irqSource) != 0U,
          "toggle timer raises another IRQ on the next 1-to-0 transition");
}

void testIopTimer3IgnoresTimer45PrescalerBits() {
    EeMemory memory;
    IopMemory iopMemory(memory);
    IopMemoryBus bus(iopMemory);
    constexpr std::uint32_t timer3 = IopTimers::kTimerBases[3];

    check(bus.write32(timer3 + IopTimers::kModeOffset, 3U << 13U),
          "timer 3 ignores timer 4/5 prescaler fields");
    bus.advanceIopCycles(1U);
    std::uint32_t value = 0U;
    check(bus.read32(timer3, value) && value == 1U,
          "timer 3 remains on its unscaled system clock when reserved bits are written");
}


void testSifMailboxesAndFlagsAreSharedBetweenEeAndIop() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus eeBus(memory, cop0);
    IopMemoryBus& iopBus = eeBus.iopBus();

    constexpr std::uint32_t iopBase = IopSif::kIopRegisterBase;
    constexpr std::uint32_t eeAlias = 0xB000F200U;
    constexpr std::uint32_t mscomValue = 0x00123450U;
    constexpr std::uint32_t smcomValue = 0x00045670U;

    std::uint32_t value = 0U;
    check(eeBus.write32(eeAlias, mscomValue).succeeded() &&
              iopBus.read32(iopBase + IopSif::kMscomOffset, value) &&
              value == mscomValue,
          "EE-owned MSCOM mailbox is visible at the IOP SIF address");
    check(!iopBus.write32(iopBase + IopSif::kMscomOffset, 0xFFFFFFFFU),
          "IOP cannot overwrite the EE-owned MSCOM mailbox");

    check(iopBus.write32(iopBase + IopSif::kSmcomOffset, smcomValue) &&
              eeBus.read32(eeAlias + IopSif::kSmcomOffset, value).succeeded() &&
              value == smcomValue,
          "IOP-owned SMCOM mailbox is visible at the EE SIF address");
    check(!eeBus.write32(eeAlias + IopSif::kSmcomOffset, 0xFFFFFFFFU).succeeded(),
          "EE cannot overwrite the IOP-owned SMCOM mailbox");

    constexpr std::uint32_t eeFlags = 0x00070000U;
    check(eeBus.write32(eeAlias + IopSif::kMsflagOffset, eeFlags).succeeded() &&
              iopBus.read32(iopBase + IopSif::kMsflagOffset, value) &&
              value == eeFlags,
          "EE raises MSFLAG semaphore bits for the IOP to observe");
    check(iopBus.write32(iopBase + IopSif::kMsflagOffset, 0x00030000U) &&
              eeBus.read32(eeAlias + IopSif::kMsflagOffset, value).succeeded() &&
              value == 0x00040000U,
          "IOP acknowledges selected MSFLAG bits without clearing other flags");

    constexpr std::uint32_t iopFlags = 0x00050000U;
    check(iopBus.write32(iopBase + IopSif::kSmflagOffset, iopFlags) &&
              eeBus.read32(eeAlias + IopSif::kSmflagOffset, value).succeeded() &&
              value == iopFlags,
          "IOP raises SMFLAG semaphore bits for the EE to observe");
    check(eeBus.write32(eeAlias + IopSif::kSmflagOffset, 0x00010000U).succeeded() &&
              iopBus.read32(iopBase + IopSif::kSmflagOffset, value) &&
              value == 0x00040000U,
          "EE acknowledges selected SMFLAG bits without clearing other flags");

    check(!eeBus.write8(eeAlias + IopSif::kMscomOffset, 0xAAU).succeeded() &&
              !iopBus.write16(iopBase + IopSif::kSmcomOffset, 0x1234U),
          "SIF mailbox registers reject partial-width accesses");
    check(eeBus.read32(eeAlias + IopSif::kControlOffset, value).succeeded() &&
              value == (IopSif::kControlReadbackOnesMask |
                        IopSif::kControlMsClockMask),
          "EE SIF_CTRL exposes fixed bits and the EE MSCLK readback");
    check(iopBus.read32(iopBase + IopSif::kControlOffset, value) &&
              value == IopSif::kControlReadbackOnesMask,
          "IOP SIF_CTRL exposes its processor-specific MSCLK readback");

    iopBus.reset();
    check(eeBus.read32(eeAlias + IopSif::kMscomOffset, value).succeeded() &&
              value == 0U &&
              eeBus.read32(eeAlias + IopSif::kMsflagOffset, value).succeeded() &&
              value == 0U &&
              iopBus.read32(iopBase + IopSif::kSmcomOffset, value) &&
              value == 0U &&
              iopBus.read32(iopBase + IopSif::kSmflagOffset, value) &&
              value == 0U,
          "SIF mailboxes and semaphore flags return to zero on IOP bus reset");
}


void testSifFifosPreserveDirectionCapacityAndWrap() {
    IopSif sif;
    std::array<std::uint32_t, IopSif::kFifoWordCapacity> initial{};
    for (std::size_t i = 0U; i < initial.size(); ++i) {
        initial[i] = static_cast<std::uint32_t>(i);
    }

    check(sif.pushSif0FromIop(initial.data(), initial.size()) ==
              IopSif::kFifoWordCapacity &&
              sif.sif0WordsAvailable() == IopSif::kFifoWordCapacity &&
              sif.sif0WordsFree() == 0U,
          "SIF0 accepts exactly its fixed 128-word capacity");

    std::array<std::uint32_t, 96U> first{};
    check(sif.popSif0ForEe(first.data(), first.size()) == first.size() &&
              first.front() == 0U && first.back() == 95U &&
              sif.sif0WordsAvailable() == 32U,
          "EE drains SIF0 in order and releases FIFO capacity");

    std::array<std::uint32_t, 80U> wrappedInput{};
    for (std::size_t i = 0U; i < wrappedInput.size(); ++i) {
        wrappedInput[i] = 1000U + static_cast<std::uint32_t>(i);
    }
    check(sif.pushSif0FromIop(wrappedInput.data(), wrappedInput.size()) ==
              wrappedInput.size() &&
              sif.sif0WordsAvailable() == 112U,
          "SIF0 producer wraps around and appends into newly freed slots");

    std::array<std::uint32_t, 112U> drained{};
    check(sif.popSif0ForEe(drained.data(), drained.size()) == drained.size(),
          "EE drains all queued SIF0 words");
    bool fifoOrderValid = true;
    for (std::size_t i = 0U; i < 32U; ++i) {
        fifoOrderValid = fifoOrderValid && drained[i] == 96U + i;
    }
    for (std::size_t i = 0U; i < wrappedInput.size(); ++i) {
        fifoOrderValid = fifoOrderValid &&
                         drained[32U + i] == wrappedInput[i];
    }
    check(fifoOrderValid && sif.sif0WordsAvailable() == 0U,
          "SIF0 preserves FIFO order across its circular boundary");

    std::array<std::uint32_t, 140U> oversized{};
    check(sif.pushSif0FromIop(oversized.data(), oversized.size()) ==
              IopSif::kFifoWordCapacity &&
              sif.pushSif0FromIop(oversized.data(), 1U) == 0U,
          "SIF0 applies backpressure instead of overwriting unread words");

    std::array<std::uint32_t, 3U> sif1Words{0x11223344U, 0x55667788U,
                                            0x99AABBCCU};
    check(sif.pushSif1FromEe(sif1Words.data(), sif1Words.size()) ==
              sif1Words.size() &&
              sif.sif1WordsAvailable() == sif1Words.size() &&
              sif.sif0WordsAvailable() == IopSif::kFifoWordCapacity,
          "SIF1 has an independent EE-to-IOP FIFO");
    std::array<std::uint32_t, 3U> sif1Read{};
    check(sif.popSif1ForIop(sif1Read.data(), sif1Read.size()) ==
              sif1Read.size() &&
              sif1Read == sif1Words,
          "IOP reads SIF1 words in producer order");

    sif.reset();
    check(sif.sif0WordsAvailable() == 0U && sif.sif0WordsFree() ==
              IopSif::kFifoWordCapacity &&
              sif.sif1WordsAvailable() == 0U &&
              sif.sif1WordsFree() == IopSif::kFifoWordCapacity,
          "SIF reset clears both FIFO cursors and occupancy");
    check(sif.pushSif0FromIop(nullptr, 4U) == 0U &&
              sif.popSif1ForIop(nullptr, 4U) == 0U,
          "SIF FIFO rejects null buffers without changing state");
}

void testIopClockDividerPreservesFractionalCycles() {
    IopClockDivider divider;
    check(divider.advanceEeCycles(7U) == 0U &&
              divider.remainder() == 7U,
          "seven EE cycles do not produce a whole IOP cycle");
    check(divider.advanceEeCycles(1U) == 1U &&
              divider.remainder() == 0U,
          "the eighth EE cycle produces one IOP cycle");

    check(divider.advanceEeCycles(17U) == 2U &&
              divider.remainder() == 1U,
          "bulk EE advancement keeps the fractional IOP remainder");
    check(divider.advanceEeCycles(7U) == 1U &&
              divider.remainder() == 0U,
          "fractional cycles carry between separate runner batches");

    IopClockDivider batched;
    IopClockDivider continuous;
    const std::uint64_t batchA = batched.advanceEeCycles(19U);
    const std::uint64_t batchB = batched.advanceEeCycles(37U);
    const std::uint64_t totalContinuous = continuous.advanceEeCycles(56U);
    check(batchA + batchB == totalContinuous &&
              batched.remainder() == continuous.remainder(),
          "split and continuous clock advancement produce identical cycle totals");

    divider.reset();
    check(divider.remainder() == 0U &&
              divider.advanceEeCycles(8U) == 1U,
          "clock divider reset clears fractional phase");
}

int main() {
    testRamAliasesAndWidths();
    testSharedBiosRom0();
    testEeBusMirrorsEightMiBApertureToTwoMiBBacking();
    testIopBusHardwarePage3AndUnmappedWindows();
    testEeAndIopShareHardwarePage3Backing();
    testIopInterruptControllerRegisters();
    testIopTimersCompareAndModeReadFlags();
    testIopTimersOneShotZeroReturnAndOverflow();
    testIopTimerWidthsPrescalersAndExternalClock();
    testIopTimerToggleInterruptMode();
    testIopTimer3IgnoresTimer45PrescalerBits();
    testSifMailboxesAndFlagsAreSharedBetweenEeAndIop();
    testSifFifosPreserveDirectionCapacityAndWrap();
    testIopClockDividerPreservesFractionalCycles();
    if(failures) {
        std::cerr<<failures<<" IOP memory test(s) failed.\n";
        return 1;
    }
    std::cout<<"All Droidsx2 IOP memory tests passed.\n";
    return 0;
}
