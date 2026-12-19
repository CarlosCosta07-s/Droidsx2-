#include "droidsx2/core/ps2/iop_sif_dma.hpp"
namespace droidsx2::core::ps2 {
namespace {
constexpr std::uint32_t kAddressMask=0x00FFFFFCU,kSif0CountMask=0x000FFFFFU,
 kSif1CountMask=0x000FFFFCU,kTagIrqMask=1U<<30U,kTagEndMask=1U<<31U,
 kRegisterBytes=0x10U;
constexpr std::uint32_t kDmaChannelMaskBase=16U;
constexpr std::uint32_t kDma2ChannelFlagBase=24U;
constexpr std::uint32_t kDmaChannelFlagWriteOneToClearMask=0x7FU<<24U;
constexpr std::uint32_t kDmaWritableLowMask=0x00FF807FU;
constexpr std::uint32_t kDma2ChannelFlagWriteOneToClearMask=0x3FU<<24U;
constexpr std::uint32_t kDma2TagInterruptEnableMask=(1U<<4U)|(1U<<9U)|(1U<<10U);
constexpr std::uint32_t kDma2ChannelInterruptMask=0x3FU<<16U;
constexpr std::uint32_t kDma2WritableLowMask=kDma2TagInterruptEnableMask|kDma2ChannelInterruptMask;
constexpr std::uint32_t kDma2ChannelCount=6U;
}
void IopSifDma::reset() noexcept{
 channel9_={};channel10_={};dicr_=0U;dicr2_=0U;dmacInten_=0U;
 sif1FirstThisCycle_=false;
}
bool IopSifDma::validRamWord(std::uint32_t a) noexcept{
 return (a&3U)==0U&&a<=IopMemory::kRamSize-sizeof(std::uint32_t);
}
bool IopSifDma::validRamRange(std::uint32_t a,std::uint32_t n) noexcept{
 return (a&3U)==0U&&n!=0U&&static_cast<std::uint64_t>(a)+n<=IopMemory::kRamSize;
}
bool IopSifDma::readRegister(std::uint32_t a,std::uint8_t width,std::uint64_t& value) const noexcept{
 if(width!=4U||(a&3U)!=0U)return false;
 if(a==kDmaInterruptControl){value=dicr_;return true;}
 if(a==kDmaInterruptControl2){value=dicr2_;return true;}
 if(a==kDmaInterruptControlGlobal){value=dmacInten_;return true;}
 const Channel* c=nullptr;std::uint32_t b=0U;
 if(a>=kDma9Madr&&a<kDma9Madr+kRegisterBytes){c=&channel9_;b=kDma9Madr;}
 else if(a>=kDma10Madr&&a<kDma10Madr+kRegisterBytes){c=&channel10_;b=kDma10Madr;}
 else return false;
 switch(a-b){case 0:value=c->madr;return true;case 4:value=c->bcr;return true;
 case 8:value=c->chcr;return true;case 12:value=c->tadr;return true;default:return false;}
}
void IopSifDma::start(Channel& c) noexcept{
 c.active=true;c.tagLoaded=false;c.tagInterruptPending=false;
 c.stopAfterPayload=false;c.wordsRemaining=0U;c.busError=false;
}
void IopSifDma::abort(Channel& c) noexcept{
 c.chcr&=~kStartMask;c.active=false;c.tagLoaded=false;
 c.tagInterruptPending=false;c.stopAfterPayload=false;c.wordsRemaining=0U;
}
bool IopSifDma::updateDmaMasterFlag() noexcept{
 const bool wasSet=(dicr_&kDmaMasterFlagMask)!=0U;
 const std::uint32_t dicrFlags=(dicr_>>24U)&0x7FU;
 const std::uint32_t dicr2Flags=(dicr2_>>24U)&0x3FU;
 const bool busError=(dicr_&kDmaBusErrorMask)!=0U;
 const bool masterEnabled=(dicr_&kDmaMasterEnableMask)!=0U;
 const bool globalInterruptEnable=(dmacInten_&kDmaGlobalInterruptEnableMask)!=0U;
 if(busError||(globalInterruptEnable&&masterEnabled&&(dicrFlags|dicr2Flags)!=0U))
  dicr_|=kDmaMasterFlagMask;
 else
  dicr_&=~kDmaMasterFlagMask;
 return !wasSet&&(dicr_&kDmaMasterFlagMask)!=0U;
}
void IopSifDma::raiseIopDmaInterrupt() noexcept{
 if((dmacInten_&kDmaGlobalInterruptDisableMask)==0U)
  interruptController_.raise(kDmaInterruptSource);
}
void IopSifDma::raiseDmaTagInterrupt(std::uint32_t tagEnableMask) noexcept{
 // IRQ-tag enables are separate from channel-completion masks.
 if((dicr2_&tagEnableMask)!=0U)raiseIopDmaInterrupt();
}
void IopSifDma::fail(Channel& c) noexcept{
 c.busError=true;abort(c);dicr_|=kDmaBusErrorMask;
 if(updateDmaMasterFlag())raiseIopDmaInterrupt();
 // DICR.15 forces the master flag even if channel interrupts are disabled.
}
void IopSifDma::complete(Channel& c,std::uint8_t sifChannelOffset) noexcept{
 abort(c);
 if(sifChannelOffset<kDma2ChannelCount){
  const std::uint32_t mask=1U<<(kDmaChannelMaskBase+sifChannelOffset);
  const std::uint32_t flag=1U<<(kDma2ChannelFlagBase+sifChannelOffset);
  if((dicr_&kDmaMasterEnableMask)!=0U&&(dicr2_&mask)!=0U)dicr2_|=flag;
  if(updateDmaMasterFlag())raiseIopDmaInterrupt();
 }
 // Completion IRQ3 is asserted only by a newly raised DICR master flag.
}
bool IopSifDma::writeRegister(std::uint32_t a,std::uint8_t width,std::uint64_t value) noexcept{
 if(width!=4U||(a&3U)!=0U)return false;
 const auto word=static_cast<std::uint32_t>(value);
 if(a==kDmaInterruptControl){
  dicr_=(dicr_&kDmaChannelFlagWriteOneToClearMask)|(word&kDmaWritableLowMask);
  dicr_&=~(word&kDmaChannelFlagWriteOneToClearMask);
  if(updateDmaMasterFlag())raiseIopDmaInterrupt();
  return true;
 }
 if(a==kDmaInterruptControlGlobal){
  dmacInten_=word&0x3U;
  if(updateDmaMasterFlag())raiseIopDmaInterrupt();
  return true;
 }
 if(a==kDmaInterruptControl2){
  dicr2_=(dicr2_&kDma2ChannelFlagWriteOneToClearMask)|(word&kDma2WritableLowMask);
  dicr2_&=~(word&kDma2ChannelFlagWriteOneToClearMask);
  if(updateDmaMasterFlag())raiseIopDmaInterrupt();
  return true;
 }
 Channel* c=nullptr;std::uint32_t b=0U;
 if(a>=kDma9Madr&&a<kDma9Madr+kRegisterBytes){c=&channel9_;b=kDma9Madr;}
 else if(a>=kDma10Madr&&a<kDma10Madr+kRegisterBytes){c=&channel10_;b=kDma10Madr;}
 else return false;
 const auto offset=a-b;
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
    // Both engines share one word budget; alternate the first opportunity each tick.
    while (budget != 0U) {
        const std::size_t before = budget;
        if (sif1FirstThisCycle_) {
            const std::size_t used = serviceSif1(budget);
            budget -= used;
            if (budget != 0U) budget -= serviceSif0(budget);
        } else {
            const std::size_t used = serviceSif0(budget);
            budget -= used;
            if (budget != 0U) budget -= serviceSif1(budget);
        }
        if (budget == before) break;
        sif1FirstThisCycle_ = !sif1FirstThisCycle_;
    }
}
std::size_t IopSifDma::serviceSif0(std::size_t budget) noexcept {
    const std::size_t initial = budget;
    while (channel9_.active && budget != 0U) {
        if (!channel9_.tagLoaded) {
            if ((channel9_.tadr & 0x0FU) != 0U ||
                !validRamRange(channel9_.tadr, 24U)) {
                fail(channel9_);
                return initial - budget;
            }
            if (budget < 4U || sif_.sif0WordsFree() < 4U)
                return initial - budget;
            std::uint32_t data = 0U, count = 0U, tag[4]{};
            if (!memory_.read32(channel9_.tadr, data) ||
                !memory_.read32(channel9_.tadr + 4U, count)) {
                fail(channel9_);
                return initial - budget;
            }
            for (std::uint32_t i = 0U; i < 4U; ++i) {
                if (!memory_.read32(channel9_.tadr + 8U + i * 4U, tag[i])) {
                    fail(channel9_);
                    return initial - budget;
                }
            }
            if (sif_.pushSif0FromIop(tag, 4U) != 4U)
                return initial - budget;
            channel9_.madr = data & 0x00FFFFFFU;
            channel9_.tadr = (channel9_.tadr + 16U) & 0x00FFFFFFU;
            channel9_.wordsRemaining = count & kSif0CountMask;
            channel9_.tagInterruptPending = (data & kTagIrqMask) != 0U;
            channel9_.stopAfterPayload = (data & kTagEndMask) != 0U;
            channel9_.tagLoaded = true;
            budget -= 4U;
            if (budget == 0U) return initial - budget;
        }
        while (channel9_.wordsRemaining != 0U && budget != 0U &&
               sif_.sif0WordsFree() != 0U) {
            if (!validRamWord(channel9_.madr)) {
                fail(channel9_);
                return initial - budget;
            }
            std::uint32_t word = 0U;
            if (!memory_.read32(channel9_.madr, word) ||
                sif_.pushSif0FromIop(&word, 1U) != 1U) {
                fail(channel9_);
                return initial - budget;
            }
            channel9_.madr = (channel9_.madr + 4U) & 0x00FFFFFFU;
            --channel9_.wordsRemaining;
            --budget;
        }
        if (channel9_.wordsRemaining != 0U) return initial - budget;
        const std::size_t padding = sif_.sif0PaddingWordsNeeded();
        if (padding != 0U) {
            if (budget < padding || sif_.sif0WordsFree() < padding)
                return initial - budget;
            if (!sif_.appendSif0PaddingFromLastQuadword(padding)) {
                fail(channel9_);
                return initial - budget;
            }
            budget -= padding;
        }
        if (channel9_.tagInterruptPending) {
            raiseDmaTagInterrupt(kDma2TagInterruptDma9Mask);
            channel9_.tagInterruptPending = false;
        }
        const bool stop = channel9_.stopAfterPayload;
        channel9_.tagLoaded = false;
        channel9_.stopAfterPayload = false;
        if (stop) {
            complete(channel9_, 2U);
            return initial - budget;
        }
    }
    return initial - budget;
}
std::size_t IopSifDma::serviceSif1(std::size_t budget) noexcept {
    const std::size_t initial = budget;
    while (channel10_.active && budget != 0U) {
        if (!channel10_.tagLoaded) {
            if (budget < 4U || sif_.sif1WordsAvailable() < 4U)
                return initial - budget;
            std::uint32_t tag[4]{};
            if (sif_.popSif1ForIop(tag, 4U) != 4U)
                return initial - budget;
            channel10_.madr = tag[0] & 0x00FFFFFFU;
            channel10_.wordsRemaining = tag[1] & kSif1CountMask;
            channel10_.tagInterruptPending = (tag[0] & kTagIrqMask) != 0U;
            channel10_.stopAfterPayload = (tag[0] & kTagEndMask) != 0U;
            channel10_.tagLoaded = true;
            budget -= 4U;
            if (budget == 0U) return initial - budget;
        }
        while (channel10_.wordsRemaining != 0U && budget != 0U &&
               sif_.sif1WordsAvailable() != 0U) {
            if (!validRamWord(channel10_.madr)) {
                fail(channel10_);
                return initial - budget;
            }
            std::uint32_t word = 0U;
            if (sif_.popSif1ForIop(&word, 1U) != 1U ||
                !memory_.write32(channel10_.madr, word)) {
                fail(channel10_);
                return initial - budget;
            }
            channel10_.madr = (channel10_.madr + 4U) & 0x00FFFFFFU;
            --channel10_.wordsRemaining;
            --budget;
        }
        if (channel10_.wordsRemaining != 0U) return initial - budget;
        if (channel10_.tagInterruptPending) {
            raiseDmaTagInterrupt(kDma2TagInterruptDma10Mask);
            channel10_.tagInterruptPending = false;
        }
        const bool stop = channel10_.stopAfterPayload;
        channel10_.tagLoaded = false;
        channel10_.stopAfterPayload = false;
        if (stop) {
            complete(channel10_, 3U);
            return initial - budget;
        }
    }
    return initial - budget;
}
} // namespace droidsx2::core::ps2
