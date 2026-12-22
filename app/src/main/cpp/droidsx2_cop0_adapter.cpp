#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_dmac.hpp"
#include "droidsx2/core/ps2/ee_interpreter.hpp"
#include "droidsx2/core/ps2/ee_intc.hpp"
#include "droidsx2/core/ps2/ee_tlb.hpp"
#include "droidsx2/core/ps2/ee_tlb_fastmem_cache.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {
droidsx2::core::ps2::EeCop0 g_runtimeCop0;
}
extern "C" bool Droidsx2RuntimeResetTlbCacheTable(
    std::uint32_t* count,
    std::uint32_t* cacheEnabled0,
    std::uint32_t* cacheEnabled1,
    std::uint32_t* physicalBase0,
    std::uint32_t* physicalBase1,
    std::uint32_t* pageMaskBytes,
    std::uint32_t capacity) {
    const droidsx2::core::ps2::EeTlbFastmemTableView table{
        count, cacheEnabled0, cacheEnabled1, physicalBase0, physicalBase1,
        pageMaskBytes, static_cast<std::size_t>(capacity)
    };
    return droidsx2::core::ps2::EeTlbFastmemTable::reset(table);
}

extern "C" bool Droidsx2RuntimeAppendTlbCacheEntry(
    std::uint32_t* count,
    std::uint32_t* cacheEnabled0,
    std::uint32_t* cacheEnabled1,
    std::uint32_t* physicalBase0,
    std::uint32_t* physicalBase1,
    std::uint32_t* pageMaskBytes,
    std::uint32_t capacity,
    const std::uint32_t* cachePlanWords) {
    if (cachePlanWords == nullptr) {
        return false;
    }

    const droidsx2::core::ps2::EeTlbFastmemTableView table{
        count, cacheEnabled0, cacheEnabled1, physicalBase0, physicalBase1,
        pageMaskBytes, static_cast<std::size_t>(capacity)
    };
    const droidsx2::core::ps2::EeTlbCachePlan plan{
        cachePlanWords[0] != 0U,
        cachePlanWords[1],
        cachePlanWords[2],
        cachePlanWords[3],
        cachePlanWords[4],
        cachePlanWords[5]
    };
    return droidsx2::core::ps2::EeTlbFastmemTable::append(table, plan);
}

extern "C" bool Droidsx2RuntimeRemoveTlbCacheEntry(
    std::uint32_t* count,
    std::uint32_t* cacheEnabled0,
    std::uint32_t* cacheEnabled1,
    std::uint32_t* physicalBase0,
    std::uint32_t* physicalBase1,
    std::uint32_t* pageMaskBytes,
    std::uint32_t capacity,
    const std::uint32_t* cacheKeyWords) {
    if (cacheKeyWords == nullptr) {
        return false;
    }

    const droidsx2::core::ps2::EeTlbFastmemTableView table{
        count, cacheEnabled0, cacheEnabled1, physicalBase0, physicalBase1,
        pageMaskBytes, static_cast<std::size_t>(capacity)
    };
    const droidsx2::core::ps2::EeTlbCacheKey key{
        cacheKeyWords[0], cacheKeyWords[1], cacheKeyWords[2]
    };
    return droidsx2::core::ps2::EeTlbFastmemTable::remove(table, key);
}


extern "C" bool Droidsx2RuntimeShouldTakeCop0Branch(
    bool condition,
    bool branchOnTrue) {
    return droidsx2::core::ps2::EeInterpreter::shouldTakeCop0Branch(
        condition, branchOnTrue);
}

extern "C" bool Droidsx2RuntimeExternalInterruptsEnabled(
    std::uint32_t status,
    std::uint32_t interruptMask) {
    return droidsx2::core::ps2::EeCop0::externalInterruptsEnabledForStatus(
        status, interruptMask);
}

extern "C" bool Droidsx2RuntimeEvaluateDmacCondition0(
    std::uint32_t completionFlags,
    std::uint32_t channelSelection) {
    return droidsx2::core::ps2::EeDmac::evaluateCop0Condition0(
        completionFlags, channelSelection);
}

extern "C" bool Droidsx2RuntimeHasIntcInterruptCause(
    std::uint32_t status,
    std::uint32_t mask) {
    return droidsx2::core::ps2::EeIntc::hasPendingCpuInterruptCause(
        status, mask);
}

extern "C" bool Droidsx2RuntimeHasDmacInterruptCause(
    std::uint32_t status,
    std::uint32_t mask) {
    return droidsx2::core::ps2::EeDmac::hasPendingCpuInterruptCause(
        status, mask);
}

extern "C" bool Droidsx2RuntimeBindCop0(
    std::uint32_t* registers,
    std::uint32_t* performanceRegisters,
    std::uint64_t* eeCycles,
    std::uint64_t* lastCop0Cycle,
    std::uint64_t* lastPerformanceCycles) {
    return g_runtimeCop0.bindExternalState(
        registers,
        droidsx2::core::ps2::EeCop0::kRegisterCount,
        performanceRegisters,
        4U,
        eeCycles,
        lastCop0Cycle,
        lastPerformanceCycles);
}

extern "C" std::uint32_t Droidsx2RuntimeReturnFromException() {
    return g_runtimeCop0.returnFromException().targetAddress;
}

extern "C" bool Droidsx2RuntimeSetExtendedInterruptEnable(bool enable) {
    return g_runtimeCop0.setExtendedInterruptEnable(enable);
}

extern "C" std::uint32_t Droidsx2RuntimeReadCop0(std::uint32_t index) {
    if (index >= droidsx2::core::ps2::EeCop0::kRegisterCount) {
        return 0U;
    }
    return g_runtimeCop0.readRegisterForCpu(static_cast<std::uint8_t>(index));
}

extern "C" std::uint32_t Droidsx2RuntimeReadPerformanceRegister(
    std::uint32_t selector) {
    return g_runtimeCop0.readPerformanceRegister(
        static_cast<std::uint8_t>(selector));
}

extern "C" bool Droidsx2RuntimeWriteCop0(
    std::uint32_t index, std::uint32_t value) {
    if (index >= droidsx2::core::ps2::EeCop0::kRegisterCount) {
        return false;
    }
    return g_runtimeCop0.writeRegister(
        static_cast<std::uint8_t>(index), value);
}

extern "C" bool Droidsx2RuntimeWritePerformanceRegister(
    std::uint32_t selector, std::uint32_t value) {
    return g_runtimeCop0.writePerformanceRegister(
        static_cast<std::uint8_t>(selector), value);
}

extern "C" void Droidsx2RuntimeUpdatePerformanceCounters() {
    g_runtimeCop0.updatePerformanceCountersForScheduler();
}

extern "C" bool Droidsx2RuntimeUpdateTimerAndShouldInterrupt(
    std::uint32_t* registers,
    std::uint32_t* performanceRegisters,
    std::uint64_t* eeCycles,
    std::uint64_t* lastCop0Cycle,
    std::uint64_t* lastPerformanceCycles) {
    if (!g_runtimeCop0.bindExternalState(
            registers,
            droidsx2::core::ps2::EeCop0::kRegisterCount,
            performanceRegisters,
            4U,
            eeCycles,
            lastCop0Cycle,
            lastPerformanceCycles)) {
        return false;
    }
    return g_runtimeCop0.updateTimerAndShouldInterrupt();
}

extern "C" bool Droidsx2RuntimeReadTlbEntry(
    std::uint32_t index,
    std::uint32_t pageMask,
    std::uint32_t entryHi,
    std::uint32_t entryLo0,
    std::uint32_t entryLo1) {
    if (index >= droidsx2::core::ps2::EeTlb::kEntryCount) {
        return false;
    }
    return g_runtimeCop0.tlbRead(
        droidsx2::core::ps2::EeTlbEntry{pageMask, entryHi, entryLo0, entryLo1});
}

extern "C" bool Droidsx2RuntimeBuildTlbMappingPlan(
    std::uint32_t pageMask,
    std::uint32_t entryHi,
    std::uint32_t entryLo0,
    std::uint32_t entryLo1,
    std::uint32_t* outputWords) {
    constexpr std::uint32_t kOutputWordCount = 10U;
    if (outputWords == nullptr) {
        return false;
    }
    for (std::uint32_t index = 0; index < kOutputWordCount; ++index) {
        outputWords[index] = 0U;
    }

    droidsx2::core::ps2::EeTlbMappingPlan plan{};
    const droidsx2::core::ps2::EeTlbEntry entry{
        pageMask, entryHi, entryLo0, entryLo1
    };
    if (!droidsx2::core::ps2::EeTlb::buildMappingPlan(entry, plan)) {
        return false;
    }

    // Stable C ABI layout consumed by the patched host COP0.cpp:
    // [0]=scratchpad flag, [1]=virtual base, [2]=SPR bytes, [3]=range count,
    // followed by two groups of [virtual start, physical start, page count].
    outputWords[0] = plan.scratchpad ? 1U : 0U;
    outputWords[1] = plan.virtualAddress;
    outputWords[2] = plan.scratchpadSizeBytes;
    outputWords[3] = plan.rangeCount;
    for (std::uint32_t index = 0; index < plan.rangeCount; ++index) {
        const std::uint32_t outputOffset = 4U + index * 3U;
        outputWords[outputOffset] = plan.ranges[index].virtualAddress;
        outputWords[outputOffset + 1U] = plan.ranges[index].physicalAddress;
        outputWords[outputOffset + 2U] = plan.ranges[index].pageCount;
    }
    return true;
}

extern "C" bool Droidsx2RuntimeReadTlbWriteEntry(
    std::uint32_t* outputWords) {
    if (outputWords == nullptr) {
        return false;
    }

    const droidsx2::core::ps2::EeTlbEntry entry =
        g_runtimeCop0.prepareTlbWriteEntry();
    outputWords[0] = entry.pageMask;
    outputWords[1] = entry.entryHi;
    outputWords[2] = entry.entryLo0;
    outputWords[3] = entry.entryLo1;
    return true;
}

extern "C" bool Droidsx2RuntimePrepareTlbWrite(
    bool useRandom,
    std::uint32_t* outputWords) {
    constexpr std::uint32_t kOutputWordCount = 5U;
    if (outputWords == nullptr) {
        return false;
    }
    for (std::uint32_t word = 0U; word < kOutputWordCount; ++word) {
        outputWords[word] = 0U;
    }

    std::uint32_t index = 0U;
    droidsx2::core::ps2::EeTlbEntry entry{};
    if (!g_runtimeCop0.prepareTlbWrite(useRandom, index, entry)) {
        outputWords[0] = index;
        return false;
    }

    outputWords[0] = index;
    outputWords[1] = entry.pageMask;
    outputWords[2] = entry.entryHi;
    outputWords[3] = entry.entryLo0;
    outputWords[4] = entry.entryLo1;
    return true;
}

extern "C" bool Droidsx2RuntimeSelectTlbWriteIndex(
    bool useRandom,
    std::uint32_t* outputIndex) {
    if (outputIndex == nullptr) {
        return false;
    }
    *outputIndex = 0U;
    return g_runtimeCop0.selectTlbWriteIndex(useRandom, *outputIndex);
}

extern "C" bool Droidsx2RuntimeBuildTlbCacheKey(
    std::uint32_t pageMask,
    std::uint32_t entryHi,
    std::uint32_t entryLo0,
    std::uint32_t entryLo1,
    std::uint32_t* outputWords) {
    (void)entryHi; // The cache removal key uses physical pages and PageMask only.
    constexpr std::uint32_t kOutputWordCount = 3U;
    if (outputWords == nullptr) {
        return false;
    }
    for (std::uint32_t index = 0; index < kOutputWordCount; ++index) {
        outputWords[index] = 0U;
    }

    droidsx2::core::ps2::EeTlbCacheKey key{};
    const droidsx2::core::ps2::EeTlbEntry entry{
        pageMask, entryHi, entryLo0, entryLo1
    };
    if (!droidsx2::core::ps2::EeTlb::buildCacheKey(entry, key)) {
        return false;
    }

    outputWords[0] = key.physicalBase0;
    outputWords[1] = key.physicalBase1;
    outputWords[2] = key.pageMaskBytes;
    return true;
}

extern "C" bool Droidsx2RuntimeVisitTlbMappingPlan(
    std::uint32_t pageMask,
    std::uint32_t entryHi,
    std::uint32_t entryLo0,
    std::uint32_t entryLo1,
    void* context,
    droidsx2::core::ps2::EeTlbMappingVisitor visitor) {
    if (visitor == nullptr) {
        return false;
    }

    const droidsx2::core::ps2::EeTlbEntry entry{
        pageMask, entryHi, entryLo0, entryLo1
    };
    droidsx2::core::ps2::EeTlbMappingPlan plan{};
    if (!droidsx2::core::ps2::EeTlb::buildMappingPlan(entry, plan)) {
        return false;
    }
    return droidsx2::core::ps2::EeTlb::visitMappingOperations(
        plan, context, visitor);
}


namespace {
using TlbRestoreHostVisitor = void (*)(void*,
                                       std::uint32_t,
                                       std::uint32_t,
                                       std::uint32_t,
                                       std::uint32_t,
                                       std::uint32_t,
                                       std::uint32_t);

struct TlbRestoreVisitorBridge final {
    void* context = nullptr;
    TlbRestoreHostVisitor visitor = nullptr;
};

void relayTlbRestoreOperation(void* opaque,
                              std::uint32_t operationKind,
                              std::uint32_t entryIndex,
                              const droidsx2::core::ps2::EeTlbEntry& entry) {
    auto& bridge = *static_cast<TlbRestoreVisitorBridge*>(opaque);
    bridge.visitor(bridge.context,
                   operationKind,
                   entryIndex,
                   entry.pageMask,
                   entry.entryHi,
                   entry.entryLo0,
                   entry.entryLo1);
}
} // namespace

extern "C" bool Droidsx2RuntimeVisitTlbRestorePlan(
    const std::uint32_t* previousWords,
    const std::uint32_t* currentWords,
    const std::uint32_t* changedSlots,
    std::uint32_t entryCount,
    void* context,
    TlbRestoreHostVisitor visitor) {
    constexpr std::size_t kWordsPerEntry = 4U;
    constexpr std::size_t kEntryCount =
        droidsx2::core::ps2::EeTlb::kEntryCount;
    if (previousWords == nullptr || currentWords == nullptr ||
        changedSlots == nullptr || visitor == nullptr ||
        entryCount != kEntryCount) {
        return false;
    }

    std::array<droidsx2::core::ps2::EeTlbEntry, kEntryCount> previous{};
    std::array<droidsx2::core::ps2::EeTlbEntry, kEntryCount> current{};
    std::array<bool, kEntryCount> changed{};
    for (std::size_t index = 0; index < kEntryCount; ++index) {
        const std::size_t offset = index * kWordsPerEntry;
        previous[index] = {
            previousWords[offset],
            previousWords[offset + 1U],
            previousWords[offset + 2U],
            previousWords[offset + 3U]
        };
        current[index] = {
            currentWords[offset],
            currentWords[offset + 1U],
            currentWords[offset + 2U],
            currentWords[offset + 3U]
        };
        changed[index] = changedSlots[index] != 0U;
    }

    TlbRestoreVisitorBridge bridge{context, visitor};
    return droidsx2::core::ps2::EeTlb::visitRestoreOperations(
        previous.data(),
        current.data(),
        changed.data(),
        kEntryCount,
        &bridge,
        relayTlbRestoreOperation);
}

extern "C" bool Droidsx2RuntimeBuildTlbCachePlan(
    std::uint32_t pageMask,
    std::uint32_t entryHi,
    std::uint32_t entryLo0,
    std::uint32_t entryLo1,
    std::uint32_t* outputWords) {
    constexpr std::uint32_t kOutputWordCount = 6U;
    if (outputWords == nullptr) {
        return false;
    }
    for (std::uint32_t index = 0; index < kOutputWordCount; ++index) {
        outputWords[index] = 0U;
    }

    droidsx2::core::ps2::EeTlbCachePlan plan{};
    const droidsx2::core::ps2::EeTlbEntry entry{
        pageMask, entryHi, entryLo0, entryLo1
    };
    if (!droidsx2::core::ps2::EeTlb::buildCachePlan(entry, plan)) {
        return false;
    }

    // [enabled, cacheMask0, cacheMask1, PFN0, PFN1, PageMask-in-bytes].
    outputWords[0] = plan.enabled ? 1U : 0U;
    outputWords[1] = plan.cacheEnabled0;
    outputWords[2] = plan.cacheEnabled1;
    outputWords[3] = plan.physicalBase0;
    outputWords[4] = plan.physicalBase1;
    outputWords[5] = plan.pageMaskBytes;
    return true;
}

extern "C" void Droidsx2RuntimeProbeTlb(
    const std::uint32_t* entryWords,
    std::uint32_t entryCount) {
    constexpr std::size_t kEntryWords = 4U;
    constexpr std::size_t kEntryCount = droidsx2::core::ps2::EeTlb::kEntryCount;
    if (entryWords == nullptr || entryCount != kEntryCount) {
        return;
    }

    std::array<droidsx2::core::ps2::EeTlbEntry, kEntryCount> entries{};
    for (std::size_t index = 0; index < kEntryCount; ++index) {
        const std::size_t offset = index * kEntryWords;
        entries[index] = {
            entryWords[offset],
            entryWords[offset + 1U],
            entryWords[offset + 2U],
            entryWords[offset + 3U]
        };
    }
    g_runtimeCop0.tlbProbe(entries.data(), entries.size());
}

extern "C" void Droidsx2RuntimeNormalizeTlbEntry(
    std::uint32_t* entryLo0,
    std::uint32_t* entryLo1) {
    if (entryLo0 == nullptr || entryLo1 == nullptr) {
        return;
    }

    droidsx2::core::ps2::EeTlbEntry entry{};
    entry.entryLo0 = *entryLo0;
    entry.entryLo1 = *entryLo1;
    const auto normalized =
        droidsx2::core::ps2::EeTlb::normalizeCacheModes(entry);
    *entryLo0 = normalized.entryLo0;
    *entryLo1 = normalized.entryLo1;
}
