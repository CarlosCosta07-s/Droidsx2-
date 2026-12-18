#include "droidsx2/core/ps2/ee_cop0.hpp"

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kEntryLoGlobal = 1U;
constexpr std::uint32_t kEntryHiAsidMask = 0xFFU;
constexpr std::uint32_t kEntryHiReadMask = 0xFFFFE0FFU;
constexpr std::uint32_t kEntryLo0ReadMask = ~0xFC000001U;
constexpr std::uint32_t kEntryLo1ReadMask = ~0x7C000001U;
constexpr std::uint32_t kWiredMask = 0x3FU;
constexpr std::uint32_t kLastTlbIndex = EeTlb::kEntryCount - 1U;
}

void EeCop0::reset() noexcept {
    registers_.fill(0U);
    registers_[Random] = kLastTlbIndex;
    registers_[Wired] = 0U;
    registers_[Status] = 0x70400004U;
    registers_[Config] = 0x00000440U;
    tlb_.reset();
}

std::uint32_t EeCop0::readRegister(std::uint8_t index) const noexcept {
    if (index >= kRegisterCount) {
        return 0U;
    }
    return registers_[index];
}

bool EeCop0::writeRegister(std::uint8_t index, std::uint32_t value) noexcept {
    if (index >= kRegisterCount || index == Random) {
        return false;
    }

    switch (index) {
    case Index:
        registers_[Index] = (value & kTlbIndexMask) | (value & kIndexProbeFailure);
        return true;
    case Wired: {
        const std::uint32_t wired = value & kWiredMask;
        registers_[Wired] = wired > kLastTlbIndex ? kLastTlbIndex : wired;
        registers_[Random] = kLastTlbIndex;
        return true;
    }
    case PageMask:
        registers_[PageMask] = value & kPageMaskRegisterMask;
        return true;
    default:
        registers_[index] = value;
        return true;
    }
}

bool EeCop0::tlbRead() noexcept {
    const std::uint32_t index = registers_[Index] & kTlbIndexMask;
    if (index >= EeTlb::kEntryCount) {
        return false;
    }

    EeTlbEntry entry{};
    if (!tlb_.readIndexed(index, entry)) {
        return false;
    }

    const std::uint32_t pageMask = entry.pageMask & kPageMaskRegisterMask;
    const std::uint32_t global =
        ((entry.entryLo0 & kEntryLoGlobal) != 0U &&
         (entry.entryLo1 & kEntryLoGlobal) != 0U) ? kEntryLoGlobal : 0U;

    registers_[PageMask] = pageMask;
    registers_[EntryHi] = entry.entryHi & kEntryHiReadMask & ~pageMask;
    registers_[EntryLo0] = (entry.entryLo0 & kEntryLo0ReadMask) | global;
    registers_[EntryLo1] = (entry.entryLo1 & kEntryLo1ReadMask) | global;
    return true;
}

bool EeCop0::tlbWriteIndexed() noexcept {
    const std::uint32_t index = registers_[Index] & kTlbIndexMask;
    if (index >= EeTlb::kEntryCount) {
        return false;
    }

    EeTlbEntry entry{};
    entry.pageMask = registers_[PageMask] & kPageMaskRegisterMask;
    entry.entryHi = registers_[EntryHi];
    entry.entryLo0 = registers_[EntryLo0];
    entry.entryLo1 = registers_[EntryLo1];
    return tlb_.writeIndexed(index, entry);
}

bool EeCop0::tlbWriteRandom() noexcept {
    const std::uint32_t index = registers_[Random] & kTlbIndexMask;
    if (index >= EeTlb::kEntryCount) {
        return false;
    }

    EeTlbEntry entry{};
    entry.pageMask = registers_[PageMask] & kPageMaskRegisterMask;
    entry.entryHi = registers_[EntryHi];
    entry.entryLo0 = registers_[EntryLo0];
    entry.entryLo1 = registers_[EntryLo1];
    return tlb_.writeIndexed(index, entry);
}

void EeCop0::tlbProbe() noexcept {
    const std::uint32_t entryHi = registers_[EntryHi];
    const std::uint32_t virtualAddress = entryHi & 0xFFFFE000U;
    const auto asid = static_cast<std::uint8_t>(entryHi & kEntryHiAsidMask);
    const std::uint32_t index = tlb_.probe(virtualAddress, asid);
    registers_[Index] = index == EeTlb::kProbeFailure ?
        kIndexProbeFailure : index;
}

void EeCop0::advanceRandom() noexcept {
    const std::uint32_t wired = registers_[Wired] & kWiredMask;
    const std::uint32_t random = registers_[Random] & kTlbIndexMask;
    registers_[Random] = (random <= wired || random > kLastTlbIndex) ?
        kLastTlbIndex : random - 1U;
}

EeTlbResult EeCop0::translate(std::uint32_t virtualAddress, EeTlbAccess access) const noexcept {
    const auto asid = static_cast<std::uint8_t>(registers_[EntryHi] & kEntryHiAsidMask);
    return tlb_.translate(virtualAddress, asid, access);
}

} // namespace droidsx2::core::ps2
