#include "droidsx2/core/ps2/iop_memory.hpp"
#include "droidsx2/core/ps2/iop_memory_bus.hpp"
#include "droidsx2/core/ps2/iop_sif_dma.hpp"
#include <array>
#include <cstdint>
#include <iostream>
namespace {
using namespace droidsx2::core::ps2;
int failures=0;
void check(bool ok,const char* msg){if(!ok){++failures;std::cerr<<"[FAIL] "<<msg<<'\n';}}
void testDma9(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);
 constexpr std::uint32_t t=0x1000U,s=0x2000U;
 const std::array<std::uint32_t,6> payload{0x11111111U,0x22222222U,0x33333333U,0x44444444U,0x55555555U,0x66666666U};
 for(std::size_t i=0;i<payload.size();++i)check(mem.write32(s+static_cast<std::uint32_t>(i*4U),payload[i]),"seed DMA9 payload");
 check(mem.write32(t,0xC0000000U|s)&&mem.write32(t+4U,6U)&&mem.write32(t+8U,0xAABBCCDDU)&&mem.write32(t+12U,0x11223344U)&&mem.write32(t+16U,0x55667788U)&&mem.write32(t+20U,0x99AABBCCU),"seed DMA9 descriptor");
 check(bus.write32(IopSifDma::kDmaInterruptControlGlobal,IopSifDma::kDmaGlobalInterruptEnableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl,IopSifDma::kDmaMasterEnableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2TagInterruptDma9Mask|IopSifDma::kDma2Channel9Mask),
       "enable DMA9 completion and tag interrupts");
 check(bus.write32(IopSifDma::kDma9Tadr,t)&&bus.write32(IopSifDma::kDma9Chcr,IopSifDma::kStartMask),"start DMA9");
  bus.advanceIopCycles(3U);
 check(!bus.sifDmaUnit().channel9Active()&&!bus.sifDmaUnit().channel9BusError()&&bus.sifDmaUnit().channel9Madr()==s+24U&&bus.sifDmaUnit().channel9Tadr()==t+16U,"DMA9 completes and updates addresses");
 check(bus.sif().sif0WordsAvailable()==12U,"DMA9 emits tag, payload and padding");
 std::array<std::uint32_t,12> got{};bus.sif().popSif0ForEe(got.data(),got.size());
 const std::array<std::uint32_t,12> expected{0xAABBCCDDU,0x11223344U,0x55667788U,0x99AABBCCU,0x11111111U,0x22222222U,0x33333333U,0x44444444U,0x55555555U,0x66666666U,0x33333333U,0x44444444U};
 check(got==expected,"DMA9 pads partial packet with previous quadword tail");
 check((bus.interruptController().status()&(1U<<3U))!=0U,"DMA9 raises DMA IRQ");
 std::uint32_t dicr2=0U,dicr=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel9FlagMask)!=0U&&
       (dicr2&IopSifDma::kDmaMasterFlagMask)==0U,
       "DICR2 records SIF0 completion while its reserved master bits remain clear");
 check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
       (dicr&IopSifDma::kDmaMasterFlagMask)!=0U,
       "DICR master flag aggregates enabled DICR2 SIF0 completion");
 check(bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2Channel9FlagMask),
       "acknowledge DMA9 DICR2 channel flag with W1C");
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel9FlagMask)==0U&&
       bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
       (dicr&IopSifDma::kDmaMasterFlagMask)==0U,
       "DICR2 W1C clears the channel flag and recomputes DICR master status");
}
void testDma10(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x3000U;
 const std::array<std::uint32_t,8> p{0xC0000000U|dst,4U,0U,0U,0xDEADBEEFU,0xCAFEBABEU,0x01020304U,0xA0B0C0D0U};
 check(bus.sif().pushSif1FromEe(p.data(),p.size())==p.size(),"push DMA10 tagged packet");
 check(bus.write32(IopSifDma::kDmaInterruptControlGlobal,IopSifDma::kDmaGlobalInterruptEnableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl,IopSifDma::kDmaMasterEnableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2TagInterruptDma10Mask|IopSifDma::kDma2Channel10Mask),
       "enable DMA10 completion and tag interrupts");
 check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),"start DMA10");
  bus.advanceIopCycles(2U);
 check(!bus.sifDmaUnit().channel10Active()&&!bus.sifDmaUnit().channel10BusError()&&bus.sifDmaUnit().channel10Madr()==dst+16U&&bus.sif().sif1WordsAvailable()==0U,"DMA10 drains SIF1 to RAM");
 for(std::size_t i=0;i<4U;++i){std::uint32_t v=0;check(mem.read32(dst+static_cast<std::uint32_t>(i*4U),v)&&v==p[4U+i],"DMA10 payload order");}
 check((bus.interruptController().status()&(1U<<3U))!=0U,"DMA10 raises DMA IRQ");
 std::uint32_t dicr2=0U,dicr=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel10FlagMask)!=0U&&
       (dicr2&IopSifDma::kDmaMasterFlagMask)==0U,
       "DICR2 records SIF1 completion and leaves its reserved master bit clear");
 check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
       (dicr&IopSifDma::kDmaMasterFlagMask)!=0U,
       "DICR master flag aggregates enabled DICR2 SIF1 completion");
}
void testDma10StallResume(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x4000U;
 const std::array<std::uint32_t,6> first{0xC0000000U|dst,4U,0U,0U,0x11112222U,0x33334444U};
 bus.sif().pushSif1FromEe(first.data(),first.size());
 check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),"start partial DMA10");
  bus.advanceIopCycles(2U);
 check(bus.sifDmaUnit().channel10Active()&&bus.sifDmaUnit().channel10Madr()==dst+8U&&bus.sif().sif1WordsAvailable()==0U,"DMA10 waits on underflow");
 const std::array<std::uint32_t,2> rest{0x55556666U,0x77778888U};bus.sif().pushSif1FromEe(rest.data(),rest.size());bus.advanceIopCycles(1U);
 check(!bus.sifDmaUnit().channel10Active()&&bus.sifDmaUnit().channel10Madr()==dst+16U,"DMA10 resumes at saved address");
 const std::array<std::uint32_t,4> exp{0x11112222U,0x33334444U,0x55556666U,0x77778888U};
 for(std::size_t i=0;i<4U;++i){std::uint32_t v=0;check(mem.read32(dst+static_cast<std::uint32_t>(i*4U),v)&&v==exp[i],"DMA10 resumes without loss or duplication");}
}
void testDma10TagInterruptDoesNotEndChannel(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x5000U;
 check(bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2TagInterruptDma10Mask),
       "enable independent SIF1 IRQ-tag interrupt");
 const std::array<std::uint32_t,4> irqTag{0x40000000U|dst,0U,0U,0U};
 check(bus.sif().pushSif1FromEe(irqTag.data(),irqTag.size())==irqTag.size(),
       "push SIF1 IRQ tag without END bit");
 check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),
       "start DMA10 on a tag-IRQ-only packet");
  bus.advanceIopCycles(2U);
 check(bus.sifDmaUnit().channel10Active()&&
       bus.sif().sif1WordsAvailable()==0U&&
       (bus.interruptController().status()&(1U<<3U))!=0U,
       "IRQ tag raises IRQ3 but does not terminate DMA10");
 std::uint32_t dicr=0U,dicr2=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
       (dicr&IopSifDma::kDmaMasterFlagMask)==0U&&
       bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel10FlagMask)==0U,
       "tag IRQ is independent of transfer-completion flags");
 const std::array<std::uint32_t,4> endTag{0x80000000U|dst,0U,0U,0U};
 check(bus.sif().pushSif1FromEe(endTag.data(),endTag.size())==endTag.size(),
       "push a separate SIF1 END tag");
 bus.advanceIopCycles(2U);
 check(!bus.sifDmaUnit().channel10Active()&&!bus.sifDmaUnit().channel10BusError(),
       "DMA10 only terminates after the separate END tag");
}
void testDmacIntenSeparatesMasterFlagFromIopIrqDelivery(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);
 constexpr std::uint32_t dst=0x5800U;
 const std::array<std::uint32_t,8> packet{
  0xC0000000U|dst,4U,0U,0U,0x12345678U,0x23456789U,0x3456789AU,0x456789ABU
 };
 check(bus.sif().pushSif1FromEe(packet.data(),packet.size())==packet.size(),
       "seed DMA10 packet for DMACINTEN interrupt suppression");
 check(bus.write32(IopSifDma::kDmaInterruptControlGlobal,
                   IopSifDma::kDmaGlobalInterruptEnableMask|
                   IopSifDma::kDmaGlobalInterruptDisableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl,IopSifDma::kDmaMasterEnableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl2,IopSifDma::kDma2Channel10Mask),
       "enable DICR master and SIF1 completion while globally suppressing IRQ3");
 check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),
       "complete DMA10 with global IRQ3 suppression active");
  bus.advanceIopCycles(2U);
 std::uint32_t dicr=0U,dicr2=0U,dmacInten=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
       (dicr&IopSifDma::kDmaMasterFlagMask)!=0U&&
       bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel10FlagMask)!=0U,
       "DICR master status and DICR2 completion flag remain set while IRQ3 is gated");
 check(bus.read32(IopSifDma::kDmaInterruptControlGlobal,dmacInten)&&
       dmacInten==3U&&
       (bus.interruptController().status()&(1U<<3U))==0U,
       "DMACINTEN bit 1 suppresses IOP IRQ3 without clearing DICR.31");
}
void testDmacMasterFlagOnlyRaisesIrqOnRisingEdge(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);
 constexpr std::uint32_t dst=0x5900U;
 const std::array<std::uint32_t,8> packet{
  0xC0000000U|dst,4U,0U,0U,0x11112222U,0x33334444U,0x55556666U,0x77778888U
 };
 check(bus.sif().pushSif1FromEe(packet.data(),packet.size())==packet.size(),
       "seed DMA10 packet for master-flag edge test");
 check(bus.write32(IopSifDma::kDmaInterruptControlGlobal,
                   IopSifDma::kDmaGlobalInterruptEnableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl,IopSifDma::kDmaMasterEnableMask)&&
       bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2TagInterruptDma10Mask|
                   IopSifDma::kDma2Channel10Mask),
       "enable DICR and SIF1 completion interrupts");
 check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),
       "complete DMA10 to raise the DICR master flag");
  bus.advanceIopCycles(2U);
 check((bus.interruptController().status()&(1U<<3U))!=0U,
       "the DICR master-flag rising edge asserts IOP IRQ3");
 check(bus.write32(IopInterruptController::kStatusAddress,~(1U<<3U)),
       "acknowledge IOP IRQ3 while keeping DICR flags latched");
 check(bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2TagInterruptDma10Mask|
                   IopSifDma::kDma2Channel10Mask),
       "rewrite DICR2 enables without acknowledging its completion flag");
 check((bus.interruptController().status()&(1U<<3U))==0U,
       "a persistent DICR master flag does not retrigger IRQ3 without a new rising edge");
}

void testCompletionInterruptRequiresEnabledChannelFlags(){
 {
  EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x6000U;
  const std::array<std::uint32_t,8> packet{
   0x80000000U|dst,4U,0U,0U,0x11112222U,0x33334444U,0x55556666U,0x77778888U
  };
  check(bus.sif().pushSif1FromEe(packet.data(),packet.size())==packet.size(),
        "seed SIF1 completion packet without an IRQ tag");
  check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),
        "complete DMA10 without enabling completion interrupts");
  bus.advanceIopCycles(2U);
  std::uint32_t dicr=0U,dicr2=0U;
  check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
        bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
        (dicr&IopSifDma::kDmaMasterFlagMask)==0U&&
        (dicr2&IopSifDma::kDma2Channel10FlagMask)==0U&&
        (bus.interruptController().status()&(1U<<3U))==0U,
        "masked SIF1 completion does not set DICR flags or assert IRQ3");
 }
 {
  EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x6100U;
  const std::array<std::uint32_t,8> packet{
   0x80000000U|dst,4U,0U,0U,0x12345678U,0x23456789U,0x3456789AU,0x456789ABU
  };
  check(bus.sif().pushSif1FromEe(packet.data(),packet.size())==packet.size(),
        "seed SIF1 packet for DMACINTEN global-gate test");
  check(bus.write32(IopSifDma::kDmaInterruptControl,
                    IopSifDma::kDmaMasterEnableMask)&&
        bus.write32(IopSifDma::kDmaInterruptControl2,
                    IopSifDma::kDma2Channel10Mask),
        "enable DICR master and SIF1 channel mask without DMACINTEN bit zero");
  check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),
        "complete SIF1 with global channel interrupts disabled");
  bus.advanceIopCycles(2U);
  std::uint32_t dicr=0U,dicr2=0U;
  check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
        (dicr&IopSifDma::kDmaMasterFlagMask)==0U&&
        bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
        (dicr2&IopSifDma::kDma2Channel10FlagMask)!=0U&&
        (bus.interruptController().status()&(1U<<3U))==0U,
        "DMACINTEN bit zero suppresses the master IRQ without bypassing DICR2 status");
 }
 {
  EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x6200U;
  const std::array<std::uint32_t,8> packet{
   0x80000000U|dst,4U,0U,0U,0xAABBCCDDU,0x11223344U,0x55667788U,0x99AABBCCU
  };
  check(bus.sif().pushSif1FromEe(packet.data(),packet.size())==packet.size(),
        "seed SIF1 packet with all completion gates enabled");
  check(bus.write32(IopSifDma::kDmaInterruptControlGlobal,
                    IopSifDma::kDmaGlobalInterruptEnableMask)&&
        bus.write32(IopSifDma::kDmaInterruptControl,
                    IopSifDma::kDmaMasterEnableMask)&&
        bus.write32(IopSifDma::kDmaInterruptControl2,
                    IopSifDma::kDma2Channel10Mask),
        "enable DMACINTEN, DICR master and SIF1 channel completion mask");
  check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),
        "complete SIF1 with every completion interrupt gate enabled");
  bus.advanceIopCycles(2U);
  std::uint32_t dicr=0U,dicr2=0U;
  check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
        (dicr&IopSifDma::kDmaMasterFlagMask)!=0U&&
        bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
        (dicr2&IopSifDma::kDma2Channel10FlagMask)!=0U&&
        (bus.interruptController().status()&(1U<<3U))!=0U,
        "enabled SIF1 completion sets DICR2, the master flag and IOP IRQ3");
 }
}

void testDma10InvalidDestination(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);const std::uint32_t bad=static_cast<std::uint32_t>(IopMemory::kRamSize);
 const std::array<std::uint32_t,8> p{0xC0000000U|bad,4U,0U,0U,1U,2U,3U,4U};bus.sif().pushSif1FromEe(p.data(),p.size());
 bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask);
 bus.advanceIopCycles(2U);
 check(!bus.sifDmaUnit().channel10Active()&&bus.sifDmaUnit().channel10BusError()&&bus.sif().sif1WordsAvailable()==4U,"invalid destination preserves payload and sets bus error");
 std::uint32_t dicr=0U,dicr2=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl,dicr)&&
       (dicr&IopSifDma::kDmaBusErrorMask)!=0U&&
       (dicr&IopSifDma::kDmaMasterFlagMask)!=0U,
       "invalid DMA10 destination latches DICR bus-error and master flags");
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel10FlagMask)==0U,
       "failed DMA10 transfer does not set its DICR2 completion flag");
}
void testDma2InvalidDestinationPreservesFifoAndRaisesBusError() {
    EeMemory ee;
    IopMemory memory(ee);
    IopMemoryBus bus(memory);
    const std::array<std::uint32_t, 4U> payload{
        0x13572468U, 0x24681357U, 0x89ABCDEFU, 0x10293847U
    };
    const std::uint32_t invalidDestination =
        static_cast<std::uint32_t>(IopMemory::kRamSize);
    check(bus.sif().pushSif2FromEe(
              payload.data(), payload.size()) == payload.size(),
          "seed SIF2 FIFO before invalid IOP destination test");
    check(bus.write32(IopSifDma::kDmaPriorityControl,
                      IopSifDma::kDma2PriorityEnableMask) &&
              bus.write32(IopSifDma::kDma2Madr, invalidDestination) &&
              bus.write32(IopSifDma::kDma2Bcr, (1U << 16U) | 4U) &&
              bus.write32(IopSifDma::kDma2Chcr,
                          IopSifDma::kStartMask |
                          IopSifDma::kDma2ToMemoryMask),
          "start D2 with an out-of-range IOP RAM destination");
    bus.advanceIopCycles(1U);

    std::uint32_t dicr = 0U;
    check(!bus.sifDmaUnit().channel2Active() &&
              bus.sifDmaUnit().channel2BusError() &&
              bus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
              (dicr & IopSifDma::kDmaBusErrorMask) != 0U &&
              bus.sif().sif2WordsAvailable() == payload.size() &&
              (bus.sif().controlState() &
               IopSif::kControlSif2IopBusyMask) == 0U,
          "D2 raises BEIS and keeps all queued words on invalid destination");
    std::array<std::uint32_t, 4U> received{};
    check(bus.sif().popSif2ForIop(
              received.data(), received.size()) == received.size() &&
              received == payload,
          "D2 destination error does not consume the source FIFO");
}

void testDma2RequiresDpcrAndTransfersWordsThroughSif2() {
    EeMemory ee;
    IopMemory memory(ee);
    IopMemoryBus bus(memory);
    constexpr std::uint32_t source = 0x7000U;
    const std::array<std::uint32_t, 8U> words{
        0x01020304U, 0x11121314U, 0x21222324U, 0x31323334U,
        0x41424344U, 0x51525354U, 0x61626364U, 0x71727374U
    };
    for (std::size_t i = 0U; i < words.size(); ++i) {
        check(memory.write32(source + static_cast<std::uint32_t>(i * 4U),
                             words[i]),
              "seed IOP DMA2 source word");
    }
    check(bus.write32(IopSifDma::kDma2Madr, source) &&
              bus.write32(IopSifDma::kDma2Bcr, (2U << 16U) | 4U) &&
              bus.write32(IopSifDma::kDma2Chcr,
                          IopSifDma::kStartMask |
                          IopSifDma::kDma2FromMemoryMask),
          "arm a two-block IOP D2 transfer before enabling its DPCR channel");

    bus.advanceIopCycles(2U);
    check(bus.sifDmaUnit().channel2Active() &&
              bus.sif().sif2WordsAvailable() == 0U,
          "D2 waits while DPCR bit 11 is disabled");
    check(bus.write32(IopSifDma::kDmaPriorityControl,
                      IopSifDma::kDma2PriorityEnableMask),
          "enable D2 through DPCR bit 11");
    bus.advanceIopCycles(1U);

    std::uint32_t bcr = 0U;
    check(bus.sifDmaUnit().channel2Active() &&
              bus.sifDmaUnit().channel2WordsRemaining() == 4U &&
              bus.read32(IopSifDma::kDma2Bcr, bcr) &&
              bcr == ((1U << 16U) | 4U) &&
              bus.sif().sif2WordsAvailable() == 4U,
          "D2 updates BCR block count after the first four-word block");
    bus.advanceIopCycles(1U);

    std::array<std::uint32_t, 8U> received{};
    check(!bus.sifDmaUnit().channel2Active() &&
              bus.read32(IopSifDma::kDma2Bcr, bcr) &&
              bcr == 4U &&
              bus.sif().popSif2ForEe(received.data(), received.size()) ==
                  received.size() &&
              received == words,
          "D2 completes both blocks and preserves their word order");
    check((bus.sif().controlState() &
           IopSif::kControlSif2IopBusyMask) == 0U,
          "D2 clears its SIF_CTRL busy bit when it completes");
}


void testDma2Sif2ToIopRamCompletesAndRaisesDmaInterrupt() {
    EeMemory ee;
    IopMemory memory(ee);
    IopMemoryBus bus(memory);
    constexpr std::uint32_t destination = 0xA000U;
    const std::array<std::uint32_t, 4U> payload{
        0x10293847U, 0x56473829U, 0x89ABCDEFU, 0x76543210U
    };
    check(bus.sif().pushSif2FromEe(payload.data(), payload.size()) ==
              payload.size(),
          "seed EE-to-IOP payload in the shared SIF2 FIFO");
    check(bus.write32(IopSifDma::kDmaPriorityControl,
                      IopSifDma::kDma2PriorityEnableMask) &&
              bus.write32(IopSifDma::kDmaInterruptControlGlobal,
                          IopSifDma::kDmaGlobalInterruptEnableMask) &&
              bus.write32(IopSifDma::kDmaInterruptControl,
                          IopSifDma::kDmaMasterEnableMask |
                          IopSifDma::kDma2ChannelInterruptMask) &&
              bus.write32(IopSifDma::kDma2Madr, destination) &&
              bus.write32(IopSifDma::kDma2Bcr, (1U << 16U) | 4U) &&
              bus.write32(IopSifDma::kDma2Chcr,
                          IopSifDma::kStartMask |
                          IopSifDma::kDma2ToMemoryMask),
          "start SIF2 receive DMA with its CHCR.30 mode marker");
    bus.advanceIopCycles(1U);

    bool payloadMatches = true;
    for (std::size_t i = 0U; i < payload.size(); ++i) {
        std::uint32_t actual = 0U;
        payloadMatches = payloadMatches &&
            memory.read32(destination + static_cast<std::uint32_t>(i * 4U),
                          actual) &&
            actual == payload[i];
    }
    std::uint32_t dicr = 0U;
    check(!bus.sifDmaUnit().channel2Active() &&
              !bus.sifDmaUnit().channel2BusError() &&
              payloadMatches &&
              bus.sif().sif2WordsAvailable() == 0U &&
              (bus.sif().controlState() &
               IopSif::kControlSif2IopBusyMask) == 0U,
          "SIF2 receive DMA writes all FIFO words to IOP RAM and clears busy");
    check(bus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
              (dicr & IopSifDma::kDma2ChannelFlagMask) != 0U &&
              (dicr & IopSifDma::kDmaMasterFlagMask) != 0U &&
              (dicr & IopSifDma::kDmaBusErrorMask) == 0U &&
              (bus.interruptController().status() & (1U << 3U)) != 0U,
          "D2 completion raises DICR channel 2, master flag and IOP IRQ3");

    check(bus.write32(IopSifDma::kDmaInterruptControl,
                      IopSifDma::kDma2ChannelFlagMask) &&
              bus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
              (dicr & IopSifDma::kDma2ChannelFlagMask) == 0U &&
              (dicr & IopSifDma::kDmaMasterFlagMask) == 0U &&
              (bus.interruptController().status() & (1U << 3U)) != 0U,
          "DICR W1C clears D2 and master flags but leaves I_STAT latched");
    check(bus.write32(IopInterruptController::kStatusAddress, ~(1U << 3U)) &&
              (bus.interruptController().status() & (1U << 3U)) == 0U,
          "IOP I_STAT independently acknowledges the latched DMA IRQ3");
}

void testDma2CompletionHonorsChannelAndGlobalInterruptGates() {
    {
        EeMemory ee;
        IopMemory memory(ee);
        IopMemoryBus bus(memory);
        constexpr std::uint32_t source = 0xB000U;
        const std::array<std::uint32_t, 4U> payload{1U, 2U, 3U, 4U};
        for (std::size_t i = 0U; i < payload.size(); ++i) {
            check(memory.write32(
                      source + static_cast<std::uint32_t>(i * 4U), payload[i]),
                  "seed D2 source for unrelated-channel mask test");
        }
        check(bus.write32(IopSifDma::kDmaInterruptControlGlobal,
                          IopSifDma::kDmaGlobalInterruptEnableMask) &&
                  bus.write32(IopSifDma::kDmaInterruptControl,
                              IopSifDma::kDmaMasterEnableMask | (1U << 17U)) &&
                  bus.write32(IopSifDma::kDmaPriorityControl,
                              IopSifDma::kDma2PriorityEnableMask) &&
                  bus.write32(IopSifDma::kDma2Madr, source) &&
                  bus.write32(IopSifDma::kDma2Bcr, (1U << 16U) | 4U) &&
                  bus.write32(IopSifDma::kDma2Chcr,
                              IopSifDma::kStartMask |
                              IopSifDma::kDma2FromMemoryMask),
              "start D2 while only another channel's DICR mask is enabled");
        bus.advanceIopCycles(1U);
        std::uint32_t dicr = 0U;
        check(bus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
                  (dicr & IopSifDma::kDma2ChannelFlagMask) == 0U &&
                  (dicr & IopSifDma::kDmaMasterFlagMask) == 0U &&
                  (bus.interruptController().status() & (1U << 3U)) == 0U,
              "another channel's DICR mask cannot signal D2 completion");
    }
    {
        EeMemory ee;
        IopMemory memory(ee);
        IopMemoryBus bus(memory);
        constexpr std::uint32_t source = 0xC000U;
        const std::array<std::uint32_t, 4U> payload{
            0x11112222U, 0x33334444U, 0x55556666U, 0x77778888U
        };
        for (std::size_t i = 0U; i < payload.size(); ++i) {
            check(memory.write32(
                      source + static_cast<std::uint32_t>(i * 4U), payload[i]),
                  "seed D2 source for delayed global-gate test");
        }
        check(bus.write32(IopSifDma::kDmaInterruptControl,
                          IopSifDma::kDmaMasterEnableMask |
                          IopSifDma::kDma2ChannelInterruptMask) &&
                  bus.write32(IopSifDma::kDmaPriorityControl,
                              IopSifDma::kDma2PriorityEnableMask) &&
                  bus.write32(IopSifDma::kDma2Madr, source) &&
                  bus.write32(IopSifDma::kDma2Bcr, (1U << 16U) | 4U) &&
                  bus.write32(IopSifDma::kDma2Chcr,
                              IopSifDma::kStartMask |
                              IopSifDma::kDma2FromMemoryMask),
              "complete D2 while DMACINTEN channel delivery is disabled");
        bus.advanceIopCycles(1U);
        std::uint32_t dicr = 0U;
        check(bus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
                  (dicr & IopSifDma::kDma2ChannelFlagMask) != 0U &&
                  (dicr & IopSifDma::kDmaMasterFlagMask) == 0U &&
                  (bus.interruptController().status() & (1U << 3U)) == 0U,
              "D2 flag is retained while DMACINTEN blocks the master IRQ");
        check(bus.write32(IopSifDma::kDmaInterruptControlGlobal,
                          IopSifDma::kDmaGlobalInterruptEnableMask) &&
                  bus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
                  (dicr & IopSifDma::kDmaMasterFlagMask) != 0U &&
                  (bus.interruptController().status() & (1U << 3U)) != 0U,
              "opening DMACINTEN promotes the pending D2 flag and raises IRQ3");
    }
}

void testDma2RejectsContinuousAndLinkedListModes() {
    const std::array<std::uint32_t, 2U> unsupportedModes{
        IopSifDma::kDma2ContinuousMask,
        IopSifDma::kDma2LinkedListMask
    };
    for (const std::uint32_t modeMask : unsupportedModes) {
        EeMemory ee;
        IopMemory memory(ee);
        IopMemoryBus bus(memory);
        constexpr std::uint32_t source = 0x9000U;
        const std::array<std::uint32_t, 4U> words{1U, 2U, 3U, 4U};
        for (std::size_t i = 0U; i < words.size(); ++i) {
            check(memory.write32(
                      source + static_cast<std::uint32_t>(i * 4U), words[i]),
                  "seed source words for unsupported D2 mode");
        }
        check(bus.write32(IopSifDma::kDmaPriorityControl,
                          IopSifDma::kDma2PriorityEnableMask) &&
                  bus.write32(IopSifDma::kDma2Madr, source) &&
                  bus.write32(IopSifDma::kDma2Bcr, (1U << 16U) | 4U) &&
                  bus.write32(IopSifDma::kDma2Chcr,
                              IopSifDma::kStartMask |
                              IopSifDma::kDma2FromMemoryMask |
                              modeMask),
              "start D2 with an unsupported CO/LI mode");
        bus.advanceIopCycles(1U);
        std::uint32_t dicr = 0U;
        check(!bus.sifDmaUnit().channel2Active() &&
                  bus.sifDmaUnit().channel2BusError() &&
                  bus.sif().sif2WordsAvailable() == 0U &&
                  (bus.sif().controlState() &
                   IopSif::kControlSif2IopBusyMask) == 0U &&
                  bus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
                  (dicr & IopSifDma::kDmaBusErrorMask) != 0U,
              "unsupported CO/LI D2 modes fail with BEIS without moving data");
    }
}

void testSif2SharedFifoFoundation(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);
 const std::array<std::uint32_t,5> a{10U,11U,12U,13U,14U};
 const std::array<std::uint32_t,3> b{20U,21U,22U};
 check(bus.sif().pushSif2FromIop(a.data(),a.size())==a.size(),"SIF2 IOP pushes into the shared FIFO");
 std::array<std::uint32_t,2> first{};
 check(bus.sif().popSif2ForEe(first.data(),first.size())==2U&&first[0]==10U&&first[1]==11U,"SIF2 EE consumes oldest shared words");
 check(bus.sif().pushSif2FromEe(b.data(),b.size())==b.size()&&bus.sif().sif2WordsAvailable()==6U,"SIF2 EE appends to the same queue");
 std::array<std::uint32_t,6> rest{};
 check(bus.sif().popSif2ForIop(rest.data(),rest.size())==6U&&rest==std::array<std::uint32_t,6>{12U,13U,14U,20U,21U,22U},"SIF2 IOP observes ordered words from both endpoints");
 bus.reset();
 check(bus.sif().sif2WordsAvailable()==0U&&bus.sif().sif2WordsFree()==IopSif::kFifoWordCapacity,"SIF2 queue resets with IOP bus");
}
void testDma2SharesIopCycleBudgetFairlyWithDma9AndDma10() {
    EeMemory ee;
    IopMemory memory(ee);
    IopMemoryBus bus(memory);
    constexpr std::uint32_t dma9Tag = 0x1000U;
    constexpr std::uint32_t dma9Source = 0x2000U;
    constexpr std::uint32_t dma9TagPayload = 0x3000U;
    constexpr std::uint32_t dma10Destination = 0x4000U;
    constexpr std::uint32_t dma2Source = 0x5000U;

    const std::array<std::uint32_t, 8U> dma9Payload{
        0x11111111U, 0x22222222U, 0x33333333U, 0x44444444U,
        0x55555555U, 0x66666666U, 0x77777777U, 0x88888888U
    };
    const std::array<std::uint32_t, 4U> dma10Payload{
        0xA1A2A3A4U, 0xB1B2B3B4U, 0xC1C2C3C4U, 0xD1D2D3D4U
    };
    const std::array<std::uint32_t, 8U> dma2Payload{
        0x01020304U, 0x11121314U, 0x21222324U, 0x31323334U,
        0x41424344U, 0x51525354U, 0x61626364U, 0x71727374U
    };

    check(memory.write32(dma9Tag, 0xC0000000U | dma9Source) &&
              memory.write32(dma9Tag + 4U, 8U) &&
              memory.write32(dma9Tag + 8U, 0xABCDEF01U) &&
              memory.write32(dma9Tag + 12U, 0xABCDEF02U) &&
              memory.write32(dma9Tag + 16U, 0xABCDEF03U) &&
              memory.write32(dma9Tag + 20U, 0xABCDEF04U),
          "seed DMA9 tag while all three channels are scheduled");
    for (std::size_t i = 0U; i < dma9Payload.size(); ++i) {
        check(memory.write32(
                  dma9Source + static_cast<std::uint32_t>(i * 4U),
                  dma9Payload[i]),
              "seed DMA9 payload for three-channel arbitration");
    }
    const std::array<std::uint32_t, 8U> dma10Packet{
        0xC0000000U | dma10Destination, 4U, 0U, 0U,
        dma10Payload[0], dma10Payload[1], dma10Payload[2], dma10Payload[3]
    };
    check(bus.sif().pushSif1FromEe(
              dma10Packet.data(), dma10Packet.size()) == dma10Packet.size(),
          "seed DMA10 packet for three-channel arbitration");
    for (std::size_t i = 0U; i < dma2Payload.size(); ++i) {
        check(memory.write32(
                  dma2Source + static_cast<std::uint32_t>(i * 4U),
                  dma2Payload[i]),
              "seed DMA2 payload for three-channel arbitration");
    }

    check(bus.write32(IopSifDma::kDmaPriorityControl,
                      IopSifDma::kDma2PriorityEnableMask) &&
              bus.write32(IopSifDma::kDma9Tadr, dma9Tag) &&
              bus.write32(IopSifDma::kDma9Chcr, IopSifDma::kStartMask) &&
              bus.write32(IopSifDma::kDma10Chcr, IopSifDma::kStartMask) &&
              bus.write32(IopSifDma::kDma2Madr, dma2Source) &&
              bus.write32(IopSifDma::kDma2Bcr, (2U << 16U) | 4U) &&
              bus.write32(IopSifDma::kDma2Chcr,
                          IopSifDma::kStartMask |
                          IopSifDma::kDma2FromMemoryMask),
          "start DMA9, DMA10 and DMA2 together");

    bus.advanceIopCycles(1U);
    check(bus.sif().sif0WordsAvailable() == 4U &&
              bus.sifDmaUnit().channel9Tadr() == dma9Tag + 16U &&
              bus.sif().sif1WordsAvailable() == 8U &&
              bus.sifDmaUnit().channel2WordsRemaining() == 8U &&
              bus.sif().sif2WordsAvailable() == 0U,
          "tick one schedules DMA9 tag and leaves DMA10/DMA2 pending");

    bus.advanceIopCycles(1U);
    check(bus.sif().sif1WordsAvailable() == 4U &&
              bus.sifDmaUnit().channel10Madr() == dma10Destination &&
              bus.sifDmaUnit().channel2WordsRemaining() == 8U,
          "tick two schedules DMA10 tag after DMA9");

    bus.advanceIopCycles(1U);
    check(bus.sif().sif2WordsAvailable() == 4U &&
              bus.sifDmaUnit().channel2WordsRemaining() == 4U &&
              bus.sif().sif0WordsAvailable() == 4U &&
              bus.sif().sif1WordsAvailable() == 4U,
          "tick three schedules DMA2 after DMA10");

    bus.advanceIopCycles(1U);
    check(bus.sif().sif0WordsAvailable() == 8U &&
              bus.sifDmaUnit().channel9Madr() == dma9Source + 16U &&
              bus.sifDmaUnit().channel2WordsRemaining() == 4U,
          "tick four rotates service back to DMA9 payload");

    bus.advanceIopCycles(1U);
    check(!bus.sifDmaUnit().channel10Active() &&
              bus.sif().sif1WordsAvailable() == 0U &&
              bus.sifDmaUnit().channel2WordsRemaining() == 4U,
          "tick five schedules DMA10 payload and completes that channel");

    bus.advanceIopCycles(1U);
    check(!bus.sifDmaUnit().channel2Active() &&
              bus.sif().sif2WordsAvailable() == 8U,
          "tick six returns service to DMA2 and completes its two blocks");

    bus.advanceIopCycles(1U);
    check(!bus.sifDmaUnit().channel9Active() &&
              bus.sif().sif0WordsAvailable() == 12U,
          "tick seven lets DMA9 resume and finish after both other channels");

    std::array<std::uint32_t, 12U> dma9Received{};
    const std::array<std::uint32_t, 12U> expectedDma9{
        0xABCDEF01U, 0xABCDEF02U, 0xABCDEF03U, 0xABCDEF04U,
        0x11111111U, 0x22222222U, 0x33333333U, 0x44444444U,
        0x55555555U, 0x66666666U, 0x77777777U, 0x88888888U
    };
    check(bus.sif().popSif0ForEe(
              dma9Received.data(), dma9Received.size()) == dma9Received.size() &&
              dma9Received == expectedDma9,
          "DMA9 tag and payload survive three-channel arbitration");
    std::array<std::uint32_t, 8U> dma2Received{};
    check(bus.sif().popSif2ForEe(
              dma2Received.data(), dma2Received.size()) == dma2Received.size() &&
              dma2Received == dma2Payload,
          "DMA2 payload survives three-channel arbitration");
    for (std::size_t i = 0U; i < dma10Payload.size(); ++i) {
        std::uint32_t actual = 0U;
        check(memory.read32(
                  dma10Destination + static_cast<std::uint32_t>(i * 4U),
                  actual) && actual == dma10Payload[i],
              "DMA10 payload survives three-channel arbitration");
    }
}

void testSifDmaRoundRobinSharesIopCycleBudget(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);
 constexpr std::uint32_t tag=0x1000U,source=0x2000U,destination=0x3000U;
 const std::array<std::uint32_t,8> payload{0x11111111U,0x22222222U,0x33333333U,0x44444444U,0x55555555U,0x66666666U,0x77777777U,0x88888888U};
 for(std::size_t i=0;i<payload.size();++i)check(mem.write32(source+static_cast<std::uint32_t>(i*4U),payload[i]),"seed DMA9 payload for fair scheduling");
 check(mem.write32(tag,0xC0000000U|source)&&mem.write32(tag+4U,8U)&&mem.write32(tag+8U,0U)&&mem.write32(tag+12U,0U)&&mem.write32(tag+16U,0U)&&mem.write32(tag+20U,0U),"seed DMA9 descriptor for fair scheduling");
 const std::array<std::uint32_t,8> packet{0xC0000000U|destination,4U,0U,0U,0xA1A2A3A4U,0xB1B2B3B4U,0xC1C2C3C4U,0xD1D2D3D4U};
 check(bus.sif().pushSif1FromEe(packet.data(),packet.size())==packet.size(),"seed concurrent DMA10 packet");
 check(bus.write32(IopSifDma::kDma9Tadr,tag)&&bus.write32(IopSifDma::kDma9Chcr,IopSifDma::kStartMask)&&bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),"start DMA9 and DMA10 together");
 bus.advanceIopCycles(1U);
 check(bus.sif().sif0WordsAvailable()==4U&&bus.sifDmaUnit().channel9Tadr()==tag+16U&&bus.sif().sif1WordsAvailable()==8U,"cycle one spends its four-word budget on DMA9 tag only");
 bus.advanceIopCycles(1U);
 check(bus.sif().sif0WordsAvailable()==4U&&bus.sifDmaUnit().channel9Madr()==source&&bus.sifDmaUnit().channel10Madr()==destination&&bus.sif().sif1WordsAvailable()==4U,"cycle two gives DMA10 the first four-word slot");
 bus.advanceIopCycles(1U);
 check(bus.sif().sif0WordsAvailable()==8U&&bus.sifDmaUnit().channel9Madr()==source+16U&&bus.sifDmaUnit().channel10Madr()==destination,"cycle three returns first access to DMA9");
 bus.advanceIopCycles(1U);
 check(!bus.sifDmaUnit().channel10Active()&&bus.sif().sif1WordsAvailable()==0U&&bus.sifDmaUnit().channel9Madr()==source+16U,"cycle four lets DMA10 complete while DMA9 waits");
 const std::array<std::uint32_t,4> expected{0xA1A2A3A4U,0xB1B2B3B4U,0xC1C2C3C4U,0xD1D2D3D4U};
 for(std::size_t i=0;i<4U;++i){std::uint32_t v=0U;check(mem.read32(destination+static_cast<std::uint32_t>(i*4U),v)&&v==expected[i],"DMA10 payload survives fair arbitration");}
 bus.advanceIopCycles(1U);
 check(!bus.sifDmaUnit().channel9Active()&&bus.sifDmaUnit().channel9Madr()==source+32U&&bus.sif().sif0WordsAvailable()==12U,"cycle five resumes and completes DMA9");
}

}
int main(){testDma2SharesIopCycleBudgetFairlyWithDma9AndDma10();testDma2Sif2ToIopRamCompletesAndRaisesDmaInterrupt();testDma2CompletionHonorsChannelAndGlobalInterruptGates();testDma2InvalidDestinationPreservesFifoAndRaisesBusError();testDma2RejectsContinuousAndLinkedListModes();testDma2RequiresDpcrAndTransfersWordsThroughSif2();testSif2SharedFifoFoundation();testSifDmaRoundRobinSharesIopCycleBudget();testDma9();testDma10();testDma10StallResume();testDma10TagInterruptDoesNotEndChannel();testDmacIntenSeparatesMasterFlagFromIopIrqDelivery();testDmacMasterFlagOnlyRaisesIrqOnRisingEdge();testCompletionInterruptRequiresEnabledChannelFlags();testDma10InvalidDestination();if(failures){std::cerr<<failures<<" IOP SIF DMA tests failed.\\n";return 1;}std::cout<<"All Droidsx2 IOP SIF DMA tests passed.\\n";}
