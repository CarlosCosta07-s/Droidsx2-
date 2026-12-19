#include "droidsx2/core/ps2/iop_sif_dma.hpp"
namespace droidsx2::core::ps2 {
namespace {
constexpr std::uint32_t kAddressMask=0x00FFFFFCU,kSif0CountMask=0x000FFFFFU,
 kSif1CountMask=0x000FFFFCU,kStopMask=0xC0000000U,kRegisterBytes=0x10U;
constexpr std::uint32_t kDma2BusErrorMask=1U<<15U;
constexpr std::uint32_t kDma2ChannelMaskBase=16U;
constexpr std::uint32_t kDma2ChannelFlagBase=24U;
constexpr std::uint32_t kDma2ChannelFlagWriteOneToClearMask=0x7FU<<24U;
constexpr std::uint32_t kDma2LowRegisterMask=0x00FFFFFFU;
constexpr std::uint32_t kDma2ChannelCount=6U;
}
void IopSifDma::reset() noexcept{channel9_={};channel10_={};dicr2_=0U;}
bool IopSifDma::validRamWord(std::uint32_t a) noexcept{
 return (a&3U)==0U&&a<=IopMemory::kRamSize-sizeof(std::uint32_t);
}
bool IopSifDma::validRamRange(std::uint32_t a,std::uint32_t n) noexcept{
 return (a&3U)==0U&&n!=0U&&static_cast<std::uint64_t>(a)+n<=IopMemory::kRamSize;
}
bool IopSifDma::readRegister(std::uint32_t a,std::uint8_t width,std::uint64_t& value) const noexcept{
 if(width!=4U||(a&3U)!=0U)return false;
 if(a==kDmaInterruptControl2){value=dicr2_;return true;}
 const Channel* c=nullptr;std::uint32_t b=0U;
 if(a>=kDma9Madr&&a<kDma9Madr+kRegisterBytes){c=&channel9_;b=kDma9Madr;}
 else if(a>=kDma10Madr&&a<kDma10Madr+kRegisterBytes){c=&channel10_;b=kDma10Madr;}
 else return false;
 switch(a-b){case 0:value=c->madr;return true;case 4:value=c->bcr;return true;
 case 8:value=c->chcr;return true;case 12:value=c->tadr;return true;default:return false;}
}
void IopSifDma::start(Channel& c) noexcept{
 c.active=true;c.tagLoaded=false;c.stopAfterPayload=false;c.wordsRemaining=0U;c.busError=false;
}
void IopSifDma::abort(Channel& c) noexcept{
 c.chcr&=~kStartMask;c.active=false;c.tagLoaded=false;c.stopAfterPayload=false;c.wordsRemaining=0U;
}
void IopSifDma::updateDma2MasterFlag() noexcept{
 const std::uint32_t flags=(dicr2_>>kDma2ChannelFlagBase)&0x3FU;
 const std::uint32_t masks=(dicr2_>>kDma2ChannelMaskBase)&0x3FU;
 const bool busError=(dicr2_&kDma2BusErrorMask)!=0U;
 const bool enabledChannel=(dicr2_&kDma2MasterEnableMask)!=0U&&(flags&masks)!=0U;
 if(busError||enabledChannel)dicr2_|=kDma2MasterFlagMask;
 else dicr2_&=~kDma2MasterFlagMask;
}
void IopSifDma::raiseDma2Interrupt(std::uint8_t sifChannelOffset) noexcept{
 if(sifChannelOffset>=kDma2ChannelCount)return;
 dicr2_|=1U<<(kDma2ChannelFlagBase+sifChannelOffset);
 updateDma2MasterFlag();
 // SIF0/SIF1 channel interrupts are special: their IOP IRQ3 is not
 // suppressed by the per-channel DICR2 masks.
 interruptController_.raise(kDmaInterruptSource);
}
void IopSifDma::fail(Channel& c,std::uint8_t sifChannelOffset) noexcept{
 c.busError=true;abort(c);dicr2_|=kDma2BusErrorMask;
 raiseDma2Interrupt(sifChannelOffset);
}
void IopSifDma::complete(Channel& c,std::uint8_t sifChannelOffset) noexcept{
 abort(c);raiseDma2Interrupt(sifChannelOffset);
}
bool IopSifDma::writeRegister(std::uint32_t a,std::uint8_t width,std::uint64_t value) noexcept{
 if(width!=4U||(a&3U)!=0U)return false;
 if(a==kDmaInterruptControl2){
  const auto word=static_cast<std::uint32_t>(value);
  dicr2_=(dicr2_&0xFF000000U)|(word&kDma2LowRegisterMask);
  dicr2_&=~(word&kDma2ChannelFlagWriteOneToClearMask);
  updateDma2MasterFlag();
  const std::uint32_t flags=(dicr2_>>kDma2ChannelFlagBase)&0x3FU;
  const std::uint32_t masks=(dicr2_>>kDma2ChannelMaskBase)&0x3FU;
  constexpr std::uint32_t kSifUnmaskableChannels=(1U<<2U)|(1U<<3U);
  if((dicr2_&kDma2BusErrorMask)!=0U||(flags&(masks|kSifUnmaskableChannels))!=0U)
   interruptController_.raise(kDmaInterruptSource);
  return true;
 }
 Channel* c=nullptr;std::uint32_t b=0U;
 if(a>=kDma9Madr&&a<kDma9Madr+kRegisterBytes){c=&channel9_;b=kDma9Madr;}
 else if(a>=kDma10Madr&&a<kDma10Madr+kRegisterBytes){c=&channel10_;b=kDma10Madr;}
 else return false;
 const auto offset=a-b;const auto word=static_cast<std::uint32_t>(value);
 if(c->active&&offset!=8U)return true;
 switch(offset){
 case 0:c->madr=word&kAddressMask;return true;
 case 4:c->bcr=word;return true;
 case 8:
   if(c->active){c->chcr=word;if((word&kStartMask)==0U)abort(*c);return true;}
   c->chcr=word;if((word&kStartMask)!=0U)start(*c);return true;
 case 12:c->tadr=word&kAddressMask;return true;
 default:return false;
 }
}
void IopSifDma::service(std::size_t budget) noexcept {
    if (budget == 0U) return;
    serviceSif0(budget);
    serviceSif1(budget);
}
void IopSifDma::serviceSif0(std::size_t budget) noexcept{
 while(channel9_.active&&budget!=0U){
  if(!channel9_.tagLoaded){
   if((channel9_.tadr&0x0FU)!=0U||!validRamRange(channel9_.tadr,24U)){fail(channel9_,2U);return;}
   if(sif_.sif0WordsFree()<4U)return;
   std::uint32_t data=0U,count=0U,tag[4]{};
   if(!memory_.read32(channel9_.tadr,data)||!memory_.read32(channel9_.tadr+4U,count)){fail(channel9_,2U);return;}
   for(std::uint32_t i=0;i<4U;++i)if(!memory_.read32(channel9_.tadr+8U+i*4U,tag[i])){fail(channel9_,2U);return;}
   if(sif_.pushSif0FromIop(tag,4U)!=4U)return;
   channel9_.madr=data&0x00FFFFFFU;
   channel9_.tadr=(channel9_.tadr+16U)&0x00FFFFFFU;
   channel9_.wordsRemaining=count&kSif0CountMask;
   channel9_.stopAfterPayload=(data&kStopMask)!=0U;
   channel9_.tagLoaded=true;budget=budget>4U?budget-4U:0U;
   if(budget==0U)return;
  }
  while(channel9_.wordsRemaining!=0U&&budget!=0U&&sif_.sif0WordsFree()!=0U){
   if(!validRamWord(channel9_.madr)){fail(channel9_,2U);return;}
   std::uint32_t word=0U;
   if(!memory_.read32(channel9_.madr,word)||sif_.pushSif0FromIop(&word,1U)!=1U){fail(channel9_,2U);return;}
   channel9_.madr=(channel9_.madr+4U)&0x00FFFFFFU;
   --channel9_.wordsRemaining;--budget;
  }
  if(channel9_.wordsRemaining!=0U)return;
  const std::size_t pad=sif_.sif0PaddingWordsNeeded();
  if(pad!=0U){
   if(sif_.sif0WordsFree()<pad)return;
   if(!sif_.appendSif0PaddingFromLastQuadword(pad)){fail(channel9_,2U);return;}
   budget=budget>pad?budget-pad:0U;
  }
  const bool stop=channel9_.stopAfterPayload;
  channel9_.tagLoaded=false;channel9_.stopAfterPayload=false;
  if(stop){complete(channel9_,2U);return;}if(budget==0U)return;
 }
}
void IopSifDma::serviceSif1(std::size_t budget) noexcept{
 while(channel10_.active&&budget!=0U){
  if(!channel10_.tagLoaded){
   if(sif_.sif1WordsAvailable()<4U)return;
   std::uint32_t tag[4]{};
   if(sif_.popSif1ForIop(tag,4U)!=4U)return;
   channel10_.madr=tag[0]&0x00FFFFFFU;
   channel10_.wordsRemaining=tag[1]&kSif1CountMask;
   channel10_.stopAfterPayload=(tag[0]&kStopMask)!=0U;
   channel10_.tagLoaded=true;budget=budget>4U?budget-4U:0U;
   if(budget==0U)return;
  }
  while(channel10_.wordsRemaining!=0U&&budget!=0U&&sif_.sif1WordsAvailable()!=0U){
   if(!validRamWord(channel10_.madr)){fail(channel10_,3U);return;}
   std::uint32_t word=0U;
   if(sif_.popSif1ForIop(&word,1U)!=1U||!memory_.write32(channel10_.madr,word)){fail(channel10_,3U);return;}
   channel10_.madr=(channel10_.madr+4U)&0x00FFFFFFU;
   --channel10_.wordsRemaining;--budget;
  }
  if(channel10_.wordsRemaining!=0U)return;
  const bool stop=channel10_.stopAfterPayload;
  channel10_.tagLoaded=false;channel10_.stopAfterPayload=false;
  if(stop){complete(channel10_,3U);return;}if(budget==0U)return;
 }
}
} // namespace droidsx2::core::ps2
