#pragma once
#include "droidsx2/core/ps2/iop_intc.hpp"
#include "droidsx2/core/ps2/iop_memory.hpp"
#include "droidsx2/core/ps2/iop_sif.hpp"
#include <cstddef>
#include <cstdint>
namespace droidsx2::core::ps2 {
class IopSifDma final {
public:
    static constexpr std::uint32_t kDma9Madr=hardware_data::iop::kIopDmaChannels[9].madr;
    static constexpr std::uint32_t kDma9Bcr=hardware_data::iop::kIopDmaChannels[9].bcr;
    static constexpr std::uint32_t kDma9Chcr=hardware_data::iop::kIopDmaChannels[9].chcr;
    static constexpr std::uint32_t kDma9Tadr=hardware_data::iop::kIopDmaChannels[9].tadr;
    static constexpr std::uint32_t kDma10Madr=hardware_data::iop::kIopDmaChannels[10].madr;
    static constexpr std::uint32_t kDma10Bcr=hardware_data::iop::kIopDmaChannels[10].bcr;
    static constexpr std::uint32_t kDma10Chcr=hardware_data::iop::kIopDmaChannels[10].chcr;
    static constexpr std::uint32_t kDma10Tadr=hardware_data::iop::kIopDmaChannels[10].tadr;
    static constexpr std::uint32_t kDmaInterruptControl=0x1F8010F4U;
    static constexpr std::uint32_t kDmaInterruptControl2=0x1F801574U;
    static constexpr std::uint32_t kDmaInterruptControlGlobal=0x1F80157CU;
    static constexpr std::uint32_t kDmaMasterEnableMask=1U<<23U;
    static constexpr std::uint32_t kDmaGlobalInterruptEnableMask=1U<<0U;
    static constexpr std::uint32_t kDmaGlobalInterruptDisableMask=1U<<1U;
    static constexpr std::uint32_t kDmaMasterFlagMask=1U<<31U;
    static constexpr std::uint32_t kDmaBusErrorMask=1U<<15U;
    static constexpr std::uint32_t kDma2TagInterruptDma9Mask=1U<<9U;
    static constexpr std::uint32_t kDma2TagInterruptDma10Mask=1U<<10U;
    static constexpr std::uint32_t kDma2Channel9Mask=1U<<18U;
    static constexpr std::uint32_t kDma2Channel10Mask=1U<<19U;
    static constexpr std::uint32_t kDma2Channel9FlagMask=1U<<26U;
    static constexpr std::uint32_t kDma2Channel10FlagMask=1U<<27U;
    static constexpr std::uint32_t kStartMask=0x01000000U;
    static constexpr std::uint8_t kDmaInterruptSource=3U;
    IopSifDma(IopMemory& memory,IopSif& sif,IopInterruptController& intc) noexcept
        : memory_(memory),sif_(sif),interruptController_(intc) {}
    void reset() noexcept;
    bool readRegister(std::uint32_t address,std::uint8_t width,std::uint64_t& value) const noexcept;
    bool writeRegister(std::uint32_t address,std::uint8_t width,std::uint64_t value) noexcept;
    void service(std::size_t wordBudget=128U) noexcept;
    bool channel9Active() const noexcept{return channel9_.active;}
    bool channel10Active() const noexcept{return channel10_.active;}
    bool channel9BusError() const noexcept{return channel9_.busError;}
    bool channel10BusError() const noexcept{return channel10_.busError;}
    std::uint32_t channel9Madr() const noexcept{return channel9_.madr;}
    std::uint32_t channel9Tadr() const noexcept{return channel9_.tadr;}
    std::uint32_t channel10Madr() const noexcept{return channel10_.madr;}
private:
    struct Channel {
        std::uint32_t madr=0U,bcr=0U,chcr=0U,tadr=0U,wordsRemaining=0U;
        bool active=false,tagLoaded=false,tagInterruptPending=false,
             stopAfterPayload=false,busError=false;
    };
    static bool validRamWord(std::uint32_t address) noexcept;
    static bool validRamRange(std::uint32_t address,std::uint32_t bytes) noexcept;
    void start(Channel& channel) noexcept;
    void abort(Channel& channel) noexcept;
    void fail(Channel& channel) noexcept;
    void complete(Channel& channel,std::uint8_t sifChannelOffset) noexcept;
    void raiseDmaTagInterrupt(std::uint32_t tagEnableMask) noexcept;
    bool updateDmaMasterFlag() noexcept;
    void raiseIopDmaInterrupt() noexcept;
    std::size_t serviceSif0(std::size_t budget) noexcept;
    std::size_t serviceSif1(std::size_t budget) noexcept;
    IopMemory& memory_;
    IopSif& sif_;
    IopInterruptController& interruptController_;
    std::uint32_t dicr_=0U,dicr2_=0U,dmacInten_=0U;
    Channel channel9_{},channel10_{};
    bool sif1FirstThisCycle_ = false;
};
} // namespace droidsx2::core::ps2
