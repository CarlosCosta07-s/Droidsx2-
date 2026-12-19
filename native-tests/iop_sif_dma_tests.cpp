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
 check(bus.write32(IopSifDma::kDma9Tadr,t)&&bus.write32(IopSifDma::kDma9Chcr,IopSifDma::kStartMask),"start DMA9");
 check(!bus.sifDmaUnit().channel9Active()&&!bus.sifDmaUnit().channel9BusError()&&bus.sifDmaUnit().channel9Madr()==s+24U&&bus.sifDmaUnit().channel9Tadr()==t+16U,"DMA9 completes and updates addresses");
 check(bus.sif().sif0WordsAvailable()==12U,"DMA9 emits tag, payload and padding");
 std::array<std::uint32_t,12> got{};bus.sif().popSif0ForEe(got.data(),got.size());
 const std::array<std::uint32_t,12> expected{0xAABBCCDDU,0x11223344U,0x55667788U,0x99AABBCCU,0x11111111U,0x22222222U,0x33333333U,0x44444444U,0x55555555U,0x66666666U,0x33333333U,0x44444444U};
 check(got==expected,"DMA9 pads partial packet with previous quadword tail");
 check((bus.interruptController().status()&(1U<<3U))!=0U,"DMA9 raises DMA IRQ");
 std::uint32_t dicr2=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel9FlagMask)!=0U&&
       (dicr2&IopSifDma::kDma2MasterFlagMask)==0U,
       "DMA9 records its DICR2 completion flag without a masked master IRQ");
 check(bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2MasterEnableMask|(1U<<18U)),
       "enable DICR2 master and DMA9 channel mask");
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2MasterFlagMask)!=0U,
       "DICR2 master flag follows enabled DMA9 completion");
 check(bus.write32(IopSifDma::kDmaInterruptControl2,
                   IopSifDma::kDma2MasterEnableMask|(1U<<18U)|
                   IopSifDma::kDma2Channel9FlagMask),
       "acknowledge DMA9 DICR2 flag with W1C");
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel9FlagMask)==0U&&
       (dicr2&IopSifDma::kDma2MasterFlagMask)==0U,
       "DICR2 W1C clears the channel and derived master flags");
}
void testDma10(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x3000U;
 const std::array<std::uint32_t,8> p{0xC0000000U|dst,4U,0U,0U,0xDEADBEEFU,0xCAFEBABEU,0x01020304U,0xA0B0C0D0U};
 check(bus.sif().pushSif1FromEe(p.data(),p.size())==p.size(),"push DMA10 tagged packet");
 check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),"start DMA10");
 check(!bus.sifDmaUnit().channel10Active()&&!bus.sifDmaUnit().channel10BusError()&&bus.sifDmaUnit().channel10Madr()==dst+16U&&bus.sif().sif1WordsAvailable()==0U,"DMA10 drains SIF1 to RAM");
 for(std::size_t i=0;i<4U;++i){std::uint32_t v=0;check(mem.read32(dst+static_cast<std::uint32_t>(i*4U),v)&&v==p[4U+i],"DMA10 payload order");}
 check((bus.interruptController().status()&(1U<<3U))!=0U,"DMA10 raises DMA IRQ");
 std::uint32_t dicr2=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&IopSifDma::kDma2Channel10FlagMask)!=0U,
       "DMA10 records its DICR2 completion flag");
}
void testDma10StallResume(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);constexpr std::uint32_t dst=0x4000U;
 const std::array<std::uint32_t,6> first{0xC0000000U|dst,4U,0U,0U,0x11112222U,0x33334444U};
 bus.sif().pushSif1FromEe(first.data(),first.size());
 check(bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask),"start partial DMA10");
 check(bus.sifDmaUnit().channel10Active()&&bus.sifDmaUnit().channel10Madr()==dst+8U&&bus.sif().sif1WordsAvailable()==0U,"DMA10 waits on underflow");
 const std::array<std::uint32_t,2> rest{0x55556666U,0x77778888U};bus.sif().pushSif1FromEe(rest.data(),rest.size());bus.advanceIopCycles(1U);
 check(!bus.sifDmaUnit().channel10Active()&&bus.sifDmaUnit().channel10Madr()==dst+16U,"DMA10 resumes at saved address");
 const std::array<std::uint32_t,4> exp{0x11112222U,0x33334444U,0x55556666U,0x77778888U};
 for(std::size_t i=0;i<4U;++i){std::uint32_t v=0;check(mem.read32(dst+static_cast<std::uint32_t>(i*4U),v)&&v==exp[i],"DMA10 resumes without loss or duplication");}
}
void testDma10InvalidDestination(){
 EeMemory ee;IopMemory mem(ee);IopMemoryBus bus(mem);const std::uint32_t bad=static_cast<std::uint32_t>(IopMemory::kRamSize);
 const std::array<std::uint32_t,8> p{0xC0000000U|bad,4U,0U,0U,1U,2U,3U,4U};bus.sif().pushSif1FromEe(p.data(),p.size());
 bus.write32(IopSifDma::kDma10Chcr,IopSifDma::kStartMask);
 check(!bus.sifDmaUnit().channel10Active()&&bus.sifDmaUnit().channel10BusError()&&bus.sif().sif1WordsAvailable()==4U,"invalid destination preserves payload and sets bus error");
 std::uint32_t dicr2=0U;
 check(bus.read32(IopSifDma::kDmaInterruptControl2,dicr2)&&
       (dicr2&(1U<<15U))!=0U&&
       (dicr2&IopSifDma::kDma2Channel10FlagMask)!=0U&&
       (dicr2&IopSifDma::kDma2MasterFlagMask)!=0U,
       "invalid DMA10 destination latches the DICR2 bus-error and master flags");
}
}
int main(){testDma9();testDma10();testDma10StallResume();testDma10InvalidDestination();if(failures){std::cerr<<failures<<" IOP SIF DMA tests failed.\\n";return 1;}std::cout<<"All Droidsx2 IOP SIF DMA tests passed.\\n";}
