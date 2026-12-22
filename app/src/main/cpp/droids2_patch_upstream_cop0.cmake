# Applies a narrow, version-checked migration patch to the pinned Android
# ARMSX2 submodule before pcsx2/COP0.cpp is compiled.
#
# The patch does not introduce another CPU/register bank: every call binds
# EeCop0 to cpuRegs.CP0, cpuRegs.PERF and the host cycle baselines.

set(_droids2_upstream_cop0 "${DROIDS2_ARMSX2_ROOT}/pcsx2/COP0.cpp")
if(NOT EXISTS "${_droids2_upstream_cop0}")
    message(FATAL_ERROR "Droidsx2 COP0 migration: upstream pcsx2/COP0.cpp was not found.")
endif()

file(READ "${_droids2_upstream_cop0}" _droids2_cop0_source)
string(FIND "${_droids2_cop0_source}" "DROIDSX2_COP0_MIGRATION_V19" _droids2_patch_marker)
if(NOT _droids2_patch_marker EQUAL -1)
    message(STATUS "Droidsx2 COP0 migration patch already applied.")
    return()
endif()

set(_droids2_previous_patch_marker -1)
set(_droids2_previous_marker_version "")
foreach(_droids2_candidate_version RANGE 18 1 -1)
    string(FIND "${_droids2_cop0_source}"
        "DROIDSX2_COP0_MIGRATION_V${_droids2_candidate_version}"
        _droids2_candidate_marker)
    if(NOT _droids2_candidate_marker EQUAL -1)
        set(_droids2_previous_patch_marker 0)
        set(_droids2_previous_marker_version "${_droids2_candidate_version}")
        break()
    endif()
endforeach()

function(_droids2_replace_between SOURCE_VARIABLE START_MARKER END_MARKER REPLACEMENT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_MARKER}" _start_position)
    if(_start_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 COP0 migration: could not find start marker for ${LABEL}. The pinned upstream source changed.")
    endif()

    string(SUBSTRING "${_source}" ${_start_position} -1 _tail)
    string(FIND "${_tail}" "${END_MARKER}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 COP0 migration: could not find end marker for ${LABEL}. The pinned upstream source changed.")
    endif()

    string(SUBSTRING "${_source}" 0 ${_start_position} _before)
    math(EXPR _after_position "${_start_position} + ${_relative_end}")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${REPLACEMENT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

set(_droids2_old_includes [=[
#include "Common.h"
#include "COP0.h"
]=])
set(_droids2_new_includes [=[
#include "Common.h"
#include "COP0.h"

// DROIDSX2_COP0_MIGRATION_V18
extern "C" bool Droidsx2RuntimeBindCop0(
    u32* registers, u32* performanceRegisters,
    u64* eeCycles, u64* lastCop0Cycle, u64* lastPerformanceCycles);
extern "C" u32 Droidsx2RuntimeReadCop0(u32 index);
extern "C" u32 Droidsx2RuntimeReadPerformanceRegister(u32 selector);
extern "C" bool Droidsx2RuntimeWriteCop0(u32 index, u32 value);
extern "C" bool Droidsx2RuntimeWritePerformanceRegister(u32 selector, u32 value);
extern "C" void Droidsx2RuntimeUpdatePerformanceCounters();
extern "C" bool Droidsx2RuntimeReadTlbEntry(
    u32 index, u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1);
extern "C" void Droidsx2RuntimeProbeTlb(const u32* entryWords, u32 entryCount);
extern "C" void Droidsx2RuntimeNormalizeTlbEntry(u32* entryLo0, u32* entryLo1);
extern "C" bool Droidsx2RuntimeBuildTlbMappingPlan(
    u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);
extern "C" bool Droidsx2RuntimeVisitTlbMappingPlan(
    u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1,
    void* context, void (*visitor)(void*, u32, u32, u32, u32));
extern "C" bool Droidsx2RuntimeBuildTlbCachePlan(
    u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);
extern "C" bool Droidsx2RuntimeBuildTlbCacheKey(
    u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);
extern "C" bool Droidsx2RuntimeSelectTlbWriteIndex(bool useRandom, u32* outputIndex);
extern "C" bool Droidsx2RuntimeReadTlbWriteEntry(u32* outputWords);
extern "C" bool Droidsx2RuntimePrepareTlbWrite(bool useRandom, u32* outputWords);
extern "C" u32 Droidsx2RuntimeReturnFromException();
extern "C" bool Droidsx2RuntimeSetExtendedInterruptEnable(bool enable);
extern "C" bool Droidsx2RuntimeEvaluateDmacCondition0(u32 completionFlags, u32 channelSelection);
extern "C" bool Droidsx2RuntimeShouldTakeCop0Branch(bool condition, bool branchOnTrue);
extern "C" bool Droidsx2RuntimeAppendTlbCacheEntry(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity, const u32* cachePlanWords);
extern "C" bool Droidsx2RuntimeRemoveTlbCacheEntry(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity, const u32* cacheKeyWords);
extern "C" bool Droidsx2RuntimeResetTlbCacheTable(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity);
extern "C" bool Droidsx2RuntimeVisitTlbRestorePlan(
    const u32* previousWords, const u32* currentWords, const u32* changedSlots,
    u32 entryCount, void* context,
    void (*visitor)(void*, u32, u32, u32, u32, u32, u32));

static bool Droidsx2BindRuntimeCop0()
{
    return Droidsx2RuntimeBindCop0(
        cpuRegs.CP0.r, cpuRegs.PERF.r, &cpuRegs.cycle,
        &cpuRegs.lastCOP0Cycle, cpuRegs.lastPERFCycle);
}
]=])
if(_droids2_previous_patch_marker EQUAL -1)
    string(FIND "${_droids2_cop0_source}" "${_droids2_old_includes}" _include_position)
    if(_include_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 COP0 migration: unexpected COP0.cpp include block.")
    endif()
    string(REPLACE "${_droids2_old_includes}" "${_droids2_new_includes}"
        _droids2_cop0_source "${_droids2_cop0_source}")
else()
    # Upgrade persistent build trees patched by V1 or V2 without duplicate declarations.
    set(_droids2_previous_declaration "extern \"C\" void Droidsx2RuntimeUpdatePerformanceCounters();")
    string(FIND "${_droids2_cop0_source}" "${_droids2_previous_declaration}" _previous_declaration_position)
    if(_previous_declaration_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 COP0 migration: incomplete previous declarations.")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeReadTlbEntry" _tlb_read_declaration)
    if(_tlb_read_declaration EQUAL -1)
        string(REPLACE "${_droids2_previous_declaration}"
            "${_droids2_previous_declaration}\nextern \"C\" bool Droidsx2RuntimeReadTlbEntry(u32 index, u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1);\nextern \"C\" void Droidsx2RuntimeProbeTlb(const u32* entryWords, u32 entryCount);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeNormalizeTlbEntry" _tlb_normalize_declaration)
    if(_tlb_normalize_declaration EQUAL -1)
        string(REPLACE "${_droids2_previous_declaration}"
            "${_droids2_previous_declaration}\nextern \"C\" void Droidsx2RuntimeNormalizeTlbEntry(u32* entryLo0, u32* entryLo1);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeReturnFromException" _eret_declaration)
    if(_eret_declaration EQUAL -1)
        string(REPLACE "${_droids2_previous_declaration}"
            "${_droids2_previous_declaration}\nextern \"C\" u32 Droidsx2RuntimeReturnFromException();"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeSetExtendedInterruptEnable" _ei_di_declaration)
    if(_ei_di_declaration EQUAL -1)
        string(REPLACE "extern \"C\" u32 Droidsx2RuntimeReturnFromException();"
            "extern \"C\" u32 Droidsx2RuntimeReturnFromException();\nextern \"C\" bool Droidsx2RuntimeSetExtendedInterruptEnable(bool enable);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeBuildTlbMappingPlan" _tlb_mapping_plan_declaration)
    if(_tlb_mapping_plan_declaration EQUAL -1)
        set(_droids2_normalize_declaration "extern \"C\" void Droidsx2RuntimeNormalizeTlbEntry(u32* entryLo0, u32* entryLo1);")
        string(REPLACE "${_droids2_normalize_declaration}"
            "${_droids2_normalize_declaration}\nextern \"C\" bool Droidsx2RuntimeBuildTlbMappingPlan(u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeVisitTlbMappingPlan" _tlb_mapping_visitor_declaration)
    if(_tlb_mapping_visitor_declaration EQUAL -1)
        set(_droids2_mapping_plan_multiline_declaration [=[extern "C" bool Droidsx2RuntimeBuildTlbMappingPlan(
    u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);]=])
        set(_droids2_mapping_plan_oneline_declaration [=[extern "C" bool Droidsx2RuntimeBuildTlbMappingPlan(u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);]=])
        string(FIND "${_droids2_cop0_source}" "${_droids2_mapping_plan_multiline_declaration}" _droids2_mapping_plan_declaration_position)
        if(_droids2_mapping_plan_declaration_position EQUAL -1)
            string(FIND "${_droids2_cop0_source}" "${_droids2_mapping_plan_oneline_declaration}" _droids2_mapping_plan_declaration_position)
            set(_droids2_mapping_plan_declaration "${_droids2_mapping_plan_oneline_declaration}")
        else()
            set(_droids2_mapping_plan_declaration "${_droids2_mapping_plan_multiline_declaration}")
        endif()
        if(_droids2_mapping_plan_declaration_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: mapping plan declaration was not found for visitor upgrade.")
        endif()
        string(REPLACE "${_droids2_mapping_plan_declaration}"
            "${_droids2_mapping_plan_declaration}\nextern \"C\" bool Droidsx2RuntimeVisitTlbMappingPlan(u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, void* context, void (*visitor)(void*, u32, u32, u32, u32));"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeBuildTlbCachePlan" _tlb_cache_plan_declaration)
    if(_tlb_cache_plan_declaration EQUAL -1)
        set(_droids2_normalize_declaration "extern \"C\" void Droidsx2RuntimeNormalizeTlbEntry(u32* entryLo0, u32* entryLo1);")
        string(REPLACE "${_droids2_normalize_declaration}"
            "${_droids2_normalize_declaration}\nextern \"C\" bool Droidsx2RuntimeBuildTlbCachePlan(u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeBuildTlbCacheKey" _tlb_cache_key_declaration)
    if(_tlb_cache_key_declaration EQUAL -1)
        set(_droids2_cache_plan_declaration "extern \"C\" bool Droidsx2RuntimeBuildTlbCachePlan(u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);")
        string(FIND "${_droids2_cop0_source}" "${_droids2_cache_plan_declaration}" _droids2_cache_plan_declaration_position)
        if(_droids2_cache_plan_declaration_position EQUAL -1)
            set(_droids2_cache_plan_declaration "extern \"C\" bool Droidsx2RuntimeBuildTlbCachePlan(\n    u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);")
            string(FIND "${_droids2_cop0_source}" "${_droids2_cache_plan_declaration}" _droids2_cache_plan_declaration_position)
        endif()
        if(_droids2_cache_plan_declaration_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: cache plan declaration was not found.")
        endif()
        string(REPLACE "${_droids2_cache_plan_declaration}"
            "${_droids2_cache_plan_declaration}\nextern \"C\" bool Droidsx2RuntimeBuildTlbCacheKey(u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeSelectTlbWriteIndex" _tlb_index_select_declaration)
    if(_tlb_index_select_declaration EQUAL -1)
        set(_droids2_cache_key_declaration "extern \"C\" bool Droidsx2RuntimeBuildTlbCacheKey(u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);")
        string(FIND "${_droids2_cop0_source}" "${_droids2_cache_key_declaration}" _droids2_cache_key_declaration_position)
        if(_droids2_cache_key_declaration_position EQUAL -1)
            set(_droids2_cache_key_declaration "extern \"C\" bool Droidsx2RuntimeBuildTlbCacheKey(\n    u32 pageMask, u32 entryHi, u32 entryLo0, u32 entryLo1, u32* outputWords);")
            string(FIND "${_droids2_cop0_source}" "${_droids2_cache_key_declaration}" _droids2_cache_key_declaration_position)
        endif()
        if(_droids2_cache_key_declaration_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: cache key declaration was not found.")
        endif()
        string(REPLACE "${_droids2_cache_key_declaration}"
            "${_droids2_cache_key_declaration}\nextern \"C\" bool Droidsx2RuntimeSelectTlbWriteIndex(bool useRandom, u32* outputIndex);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimePrepareTlbWrite" _tlb_prepare_write_declaration)
    if(_tlb_prepare_write_declaration EQUAL -1)
        set(_droids2_read_entry_declaration [=[extern "C" bool Droidsx2RuntimeReadTlbWriteEntry(u32* outputWords);]=])
        string(FIND "${_droids2_cop0_source}" "${_droids2_read_entry_declaration}" _droids2_read_entry_declaration_position)
        if(_droids2_read_entry_declaration_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: TLB write snapshot declaration was not found.")
        endif()
        string(REPLACE "${_droids2_read_entry_declaration}"
            "${_droids2_read_entry_declaration}\nextern \"C\" bool Droidsx2RuntimePrepareTlbWrite(bool useRandom, u32* outputWords);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeReadTlbWriteEntry" _tlb_write_entry_declaration)
    if(_tlb_write_entry_declaration EQUAL -1)
        set(_droids2_tlb_index_declaration "extern \"C\" bool Droidsx2RuntimeSelectTlbWriteIndex(bool useRandom, u32* outputIndex);")
        string(REPLACE "${_droids2_tlb_index_declaration}"
            "${_droids2_tlb_index_declaration}\nextern \"C\" bool Droidsx2RuntimeReadTlbWriteEntry(u32* outputWords);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

endif()

set(_droids2_set_ei_declaration [=[extern "C" bool Droidsx2RuntimeSetExtendedInterruptEnable(bool enable);]=])
set(_droids2_fastmem_declarations [=[
extern "C" bool Droidsx2RuntimeSetExtendedInterruptEnable(bool enable);
extern "C" bool Droidsx2RuntimeAppendTlbCacheEntry(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity, const u32* cachePlanWords);
extern "C" bool Droidsx2RuntimeRemoveTlbCacheEntry(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity, const u32* cacheKeyWords);
]=])

if(NOT _droids2_previous_patch_marker EQUAL -1)
    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeEvaluateDmacCondition0"
        _droids2_dmac_condition_declaration)
    if(_droids2_dmac_condition_declaration EQUAL -1)
        set(_droids2_set_ei_declaration [=[extern "C" bool Droidsx2RuntimeSetExtendedInterruptEnable(bool enable);]=])
        string(REPLACE "${_droids2_set_ei_declaration}"
            "${_droids2_set_ei_declaration}
extern \"C\" bool Droidsx2RuntimeEvaluateDmacCondition0(u32 completionFlags, u32 channelSelection);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeShouldTakeCop0Branch"
        _droids2_cop0_branch_declaration)
    if(_droids2_cop0_branch_declaration EQUAL -1)
        set(_droids2_dmac_condition_declaration [=[extern "C" bool Droidsx2RuntimeEvaluateDmacCondition0(u32 completionFlags, u32 channelSelection);]=])
        string(FIND "${_droids2_cop0_source}" "${_droids2_dmac_condition_declaration}"
            _droids2_dmac_condition_anchor)
        if(_droids2_dmac_condition_anchor EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: DMAC condition declaration was not found for BC0 upgrade.")
        endif()
        string(REPLACE "${_droids2_dmac_condition_declaration}"
            "${_droids2_dmac_condition_declaration}
extern \"C\" bool Droidsx2RuntimeShouldTakeCop0Branch(bool condition, bool branchOnTrue);"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeAppendTlbCacheEntry"
        _droids2_append_cache_declaration)
    if(_droids2_append_cache_declaration EQUAL -1)
        string(FIND "${_droids2_cop0_source}" "${_droids2_set_ei_declaration}"
            _droids2_cache_declaration_anchor)
        if(_droids2_cache_declaration_anchor EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: interrupt-enable declaration was not found for fastmem table upgrade.")
        endif()
        string(REPLACE "${_droids2_set_ei_declaration}" "${_droids2_fastmem_declarations}"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeResetTlbCacheTable"
        _droids2_reset_cache_declaration)
    if(_droids2_reset_cache_declaration EQUAL -1)
        set(_droids2_remove_cache_declaration [=[
extern "C" bool Droidsx2RuntimeRemoveTlbCacheEntry(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity, const u32* cacheKeyWords);]=])
        set(_droids2_reset_cache_declaration [=[
extern "C" bool Droidsx2RuntimeResetTlbCacheTable(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity);]=])
        string(FIND "${_droids2_cop0_source}" "${_droids2_remove_cache_declaration}"
            _droids2_remove_cache_declaration_position)
        if(_droids2_remove_cache_declaration_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: fastmem removal declaration was not found for reset upgrade.")
        endif()
        string(REPLACE "${_droids2_remove_cache_declaration}"
            "${_droids2_remove_cache_declaration}\n${_droids2_reset_cache_declaration}"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    string(FIND "${_droids2_cop0_source}" "Droidsx2RuntimeVisitTlbRestorePlan"
        _droids2_restore_plan_declaration)
    if(_droids2_restore_plan_declaration EQUAL -1)
        set(_droids2_reset_cache_declaration [=[
extern "C" bool Droidsx2RuntimeResetTlbCacheTable(
    u32* count, u32* cacheEnabled0, u32* cacheEnabled1,
    u32* physicalBase0, u32* physicalBase1, u32* pageMaskBytes,
    u32 capacity);]=])
        set(_droids2_restore_plan_declaration [=[
extern "C" bool Droidsx2RuntimeVisitTlbRestorePlan(
    const u32* previousWords, const u32* currentWords, const u32* changedSlots,
    u32 entryCount, void* context,
    void (*visitor)(void*, u32, u32, u32, u32, u32, u32));]=])
        string(FIND "${_droids2_cop0_source}" "${_droids2_reset_cache_declaration}"
            _droids2_reset_cache_declaration_position)
        if(_droids2_reset_cache_declaration_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: fastmem reset declaration was not found for restore-plan upgrade.")
        endif()
        string(REPLACE "${_droids2_reset_cache_declaration}"
            "${_droids2_reset_cache_declaration}
${_droids2_restore_plan_declaration}"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endif()

    if(_droids2_previous_marker_version STREQUAL "11")
        set(_droids2_old_cache_append [=[
        if (cachePlan[0] == 0U)
            return;

        const size_t idx = cachedTlbs.count++;
        cachedTlbs.CacheEnabled0[idx] = cachePlan[1];
        cachedTlbs.CacheEnabled1[idx] = cachePlan[2];
        cachedTlbs.PFN0s[idx] = cachePlan[3];
        cachedTlbs.PFN1s[idx] = cachePlan[4];
        cachedTlbs.PageMasks[idx] = cachePlan[5];
        return;
]=])
        set(_droids2_new_cache_append [=[
        if (cachePlan[0] == 0U)
            return;

        if (Droidsx2RuntimeAppendTlbCacheEntry(
                &cachedTlbs.count,
                cachedTlbs.CacheEnabled0.data(),
                cachedTlbs.CacheEnabled1.data(),
                cachedTlbs.PFN0s.data(),
                cachedTlbs.PFN1s.data(),
                cachedTlbs.PageMasks.data(),
                static_cast<u32>(cachedTlbs.PageMasks.size()),
                cachePlan))
            return;

        const size_t idx = cachedTlbs.count++;
        cachedTlbs.CacheEnabled0[idx] = cachePlan[1];
        cachedTlbs.CacheEnabled1[idx] = cachePlan[2];
        cachedTlbs.PFN0s[idx] = cachePlan[3];
        cachedTlbs.PFN1s[idx] = cachePlan[4];
        cachedTlbs.PageMasks[idx] = cachePlan[5];
        return;
]=])
        string(FIND "${_droids2_cop0_source}" "${_droids2_old_cache_append}"
            _droids2_old_cache_append_position)
        if(_droids2_old_cache_append_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: V11 fastmem insertion block was not found.")
        endif()
        string(REPLACE "${_droids2_old_cache_append}" "${_droids2_new_cache_append}"
            _droids2_cop0_source "${_droids2_cop0_source}")

        set(_droids2_old_cache_key_call [=[
    const bool cacheKeyValid = Droidsx2RuntimeBuildTlbCacheKey(
        t.PageMask.UL, t.EntryHi.UL, t.EntryLo0.UL, t.EntryLo1.UL,
        cacheKey);
]=])
        set(_droids2_new_cache_key_call [=[
    const bool cacheKeyValid = Droidsx2RuntimeBuildTlbCacheKey(
        t.PageMask.UL, t.EntryHi.UL, t.EntryLo0.UL, t.EntryLo1.UL,
        cacheKey);
    if (cacheKeyValid && Droidsx2RuntimeRemoveTlbCacheEntry(
            &cachedTlbs.count,
            cachedTlbs.CacheEnabled0.data(),
            cachedTlbs.CacheEnabled1.data(),
            cachedTlbs.PFN0s.data(),
            cachedTlbs.PFN1s.data(),
            cachedTlbs.PageMasks.data(),
            static_cast<u32>(cachedTlbs.PageMasks.size()),
            cacheKey))
        return;
]=])
        string(FIND "${_droids2_cop0_source}" "${_droids2_old_cache_key_call}"
            _droids2_old_cache_key_position)
        if(_droids2_old_cache_key_position EQUAL -1)
            message(FATAL_ERROR "Droidsx2 COP0 migration: V11 fastmem removal block was not found.")
        endif()
        string(REPLACE "${_droids2_old_cache_key_call}" "${_droids2_new_cache_key_call}"
            _droids2_cop0_source "${_droids2_cop0_source}")

    endif()

    foreach(_droids2_old_version RANGE 17 1 -1)
        string(REPLACE
            "DROIDSX2_COP0_MIGRATION_V${_droids2_old_version}"
            "DROIDSX2_COP0_MIGRATION_V18"
            _droids2_cop0_source "${_droids2_cop0_source}")
    endforeach()
endif()

set(_droids2_new_write_status [=[
void WriteCP0Status(u32 value)
{
    if (Droidsx2BindRuntimeCop0())
        Droidsx2RuntimeWriteCop0(12U, value);
    cpuTestIntsAfterStatusChange();
}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "void WriteCP0Status(u32 value)\n{"
    "\n\nvoid WriteCP0Config"
    "${_droids2_new_write_status}"
    "WriteCP0Status")

set(_droids2_new_write_config [=[
void WriteCP0Config(u32 value)
{
    if (Droidsx2BindRuntimeCop0())
        Droidsx2RuntimeWriteCop0(16U, value);
}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "void WriteCP0Config(u32 value)\n{"
    "\n\n//////////////////////////////////////////////////////////////////////////////////////////"
    "${_droids2_new_write_config}"
    "WriteCP0Config")

set(_droids2_new_update_perf [=[
__fi void COP0_UpdatePCCR()
{
    if (Droidsx2BindRuntimeCop0())
        Droidsx2RuntimeUpdatePerformanceCounters();
}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "__fi void COP0_UpdatePCCR()\n{"
    "\n\n//////////////////////////////////////////////////////////////////////////////////////////"
    "${_droids2_new_update_perf}"
    "COP0_UpdatePCCR")

set(_droids2_new_write_tlb [=[
void WriteTLB(int i, const u32* preparedEntryWords)
{
    if (preparedEntryWords != nullptr)
    {
        tlb[i].PageMask.UL = preparedEntryWords[0];
        tlb[i].EntryHi.UL = preparedEntryWords[1];
        tlb[i].EntryLo0.UL = preparedEntryWords[2];
        tlb[i].EntryLo1.UL = preparedEntryWords[3];
    }
    else
    {
        // Preserve the original fallback if the runtime adapter is unavailable.
        tlb[i].PageMask.UL = cpuRegs.CP0.n.PageMask;
        tlb[i].EntryHi.UL = cpuRegs.CP0.n.EntryHi;
        tlb[i].EntryLo0.UL = cpuRegs.CP0.n.EntryLo0;
        tlb[i].EntryLo1.UL = cpuRegs.CP0.n.EntryLo1;
        Droidsx2RuntimeNormalizeTlbEntry(
            &tlb[i].EntryLo0.UL, &tlb[i].EntryLo1.UL);
    }

    // The host still publishes VTLB mappings and invalidates translated code.
    CacheTLBEntry(tlb[i]);
    MapTLB(tlb[i], i);
}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "void WriteTLB(int i)\n{"
    "\n\nnamespace R5900"
    "${_droids2_new_write_tlb}"
    "WriteTLB")

set(_droids2_new_cache_tlb_entry [=[
static void CacheTLBEntry(const tlbs& t)
{
    u32 cachePlan[6] = {};
    if (Droidsx2RuntimeBuildTlbCachePlan(
            t.PageMask.UL, t.EntryHi.UL, t.EntryLo0.UL, t.EntryLo1.UL,
            cachePlan))
    {
        if (cachePlan[0] == 0U)
            return;

        if (Droidsx2RuntimeAppendTlbCacheEntry(
                &cachedTlbs.count,
                cachedTlbs.CacheEnabled0.data(),
                cachedTlbs.CacheEnabled1.data(),
                cachedTlbs.PFN0s.data(),
                cachedTlbs.PFN1s.data(),
                cachedTlbs.PageMasks.data(),
                static_cast<u32>(cachedTlbs.PageMasks.size()),
                cachePlan))
            return;

        const size_t idx = cachedTlbs.count++;
        cachedTlbs.CacheEnabled0[idx] = cachePlan[1];
        cachedTlbs.CacheEnabled1[idx] = cachePlan[2];
        cachedTlbs.PFN0s[idx] = cachePlan[3];
        cachedTlbs.PFN1s[idx] = cachePlan[4];
        cachedTlbs.PageMasks[idx] = cachePlan[5];
        return;
    }

    // Unsupported cached PageMask encodings retain the original fallback.
    if (t.isSPR() || !((t.EntryLo0.V && t.EntryLo0.isCached()) || (t.EntryLo1.V && t.EntryLo1.isCached())))
        return;

    const size_t idx = cachedTlbs.count++;
    cachedTlbs.CacheEnabled0[idx] = t.EntryLo0.isCached() ? ~0u : 0;
    cachedTlbs.CacheEnabled1[idx] = t.EntryLo1.isCached() ? ~0u : 0;
    cachedTlbs.PFN0s[idx] = t.PFN0();
    cachedTlbs.PFN1s[idx] = t.PFN1();
    cachedTlbs.PageMasks[idx] = ConvertPageMask(t.PageMask.UL);
}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "static void CacheTLBEntry(const tlbs& t)\n{"
    "\n\nvoid RestoreTLBMappings"
    "${_droids2_new_cache_tlb_entry}"
    "CacheTLBEntry")

set(_droids2_new_map_tlb [=[
static void Droidsx2ApplyTlbMapOperation(void* context,
                                          u32 operationKind,
                                          u32 virtualAddress,
                                          u32 physicalAddress,
                                          u32 sizeBytes)
{
    (void)context;
    if (operationKind == 1U)
    {
        if (virtualAddress != 0x70000000U)
            Console.Warning("COP0: Mapping Scratchpad to non-default address 0x%08X", virtualAddress);
        vtlb_VMapBuffer(virtualAddress, eeMem->Scratch, sizeBytes);
        return;
    }

    // The core already expanded this operation to one 4 KiB page.
    (void)sizeBytes;
    memSetPageAddr(virtualAddress, physicalAddress);
    Cpu->Clear(virtualAddress, 0x400);
}

void MapTLB(const tlbs& t, int i)
{
    u32 mask, addr;
    u32 saddr, eaddr;

    COP0_LOG("MAP TLB %d: 0x%08X-> [0x%08X 0x%08X] S=%d G=%d ASID=%d Mask=0x%03X EntryLo0 PFN=%x EntryLo0 Cache=%x EntryLo1 PFN=%x EntryLo1 Cache=%x VPN2=%x",
        i, t.VPN2(), t.PFN0(), t.PFN1(), t.isSPR() >> 31, t.isGlobal(), t.EntryHi.ASID,
        t.Mask(), t.EntryLo0.PFN, t.EntryLo0.C, t.EntryLo1.PFN, t.EntryLo1.C, t.VPN2());

    if (Droidsx2RuntimeVisitTlbMappingPlan(
            t.PageMask.UL, t.EntryHi.UL, t.EntryLo0.UL, t.EntryLo1.UL,
            nullptr, Droidsx2ApplyTlbMapOperation))
        return;

    // Unsupported PageMask encodings retain the exact reference fallback.
    if (t.isSPR())
    {
        if (t.VPN2() != 0x70000000)
            Console.Warning("COP0: Mapping Scratchpad to non-default address 0x%08X", t.VPN2());
        vtlb_VMapBuffer(t.VPN2(), eeMem->Scratch, Ps2MemSize::Scratch);
    }
    else
    {
        if (t.EntryLo0.V)
        {
            mask = ((~t.Mask()) << 1) & 0xfffff;
            saddr = t.VPN2() >> 12;
            eaddr = saddr + t.Mask() + 1;
            for (addr = saddr; addr < eaddr; addr++)
            {
                if ((addr & mask) == ((t.VPN2() >> 12) & mask))
                {
                    memSetPageAddr(addr << 12, t.PFN0() + ((addr - saddr) << 12));
                    Cpu->Clear(addr << 12, 0x400);
                }
            }
        }

        if (t.EntryLo1.V)
        {
            mask = ((~t.Mask()) << 1) & 0xfffff;
            saddr = (t.VPN2() >> 12) + t.Mask() + 1;
            eaddr = saddr + t.Mask() + 1;
            for (addr = saddr; addr < eaddr; addr++)
            {
                if ((addr & mask) == ((t.VPN2() >> 12) & mask))
                {
                    memSetPageAddr(addr << 12, t.PFN1() + ((addr - saddr) << 12));
                    Cpu->Clear(addr << 12, 0x400);
                }
            }
        }
    }
}]=])
_droids2_replace_between(
    _droids2_cop0_source
    "void MapTLB(const tlbs& t, int i)\n{"
    "\n\n__inline u32 ConvertPageMask"
    "${_droids2_new_map_tlb}"
    "MapTLB")

set(_droids2_new_unmap_tlb [=[
struct Droidsx2TlbUnmapContext
{
    bool scratchpad = false;
};

static void Droidsx2ApplyTlbUnmapOperation(void* context,
                                            u32 operationKind,
                                            u32 virtualAddress,
                                            u32 physicalAddress,
                                            u32 sizeBytes)
{
    (void)physicalAddress;
    auto* unmapContext = static_cast<Droidsx2TlbUnmapContext*>(context);
    if (operationKind == 1U)
    {
        unmapContext->scratchpad = true;
        vtlb_VMapUnmap(virtualAddress, sizeBytes);
        return;
    }

    // The core already expanded this operation to one 4 KiB page.
    (void)sizeBytes;
    memClearPageAddr(virtualAddress);
    Cpu->Clear(virtualAddress, 0x400);
}

void UnmapTLB(const tlbs& t, int i)
{
    (void)i;

    Droidsx2TlbUnmapContext unmapContext{};
    if (Droidsx2RuntimeVisitTlbMappingPlan(
            t.PageMask.UL, t.EntryHi.UL, t.EntryLo0.UL, t.EntryLo1.UL,
            &unmapContext, Droidsx2ApplyTlbUnmapOperation))
    {
        if (unmapContext.scratchpad)
            return;
    }
    else
    {
        // Unsupported PageMask encodings retain the exact reference fallback.
        u32 mask, addr;
        u32 saddr, eaddr;

        if (t.isSPR())
        {
            vtlb_VMapUnmap(t.VPN2(), 0x4000);
            return;
        }

        if (t.EntryLo0.V)
        {
            mask = ((~t.Mask()) << 1) & 0xfffff;
            saddr = t.VPN2() >> 12;
            eaddr = saddr + t.Mask() + 1;
            for (addr = saddr; addr < eaddr; addr++)
            {
                if ((addr & mask) == ((t.VPN2() >> 12) & mask))
                {
                    memClearPageAddr(addr << 12);
                    Cpu->Clear(addr << 12, 0x400);
                }
            }
        }

        if (t.EntryLo1.V)
        {
            mask = ((~t.Mask()) << 1) & 0xfffff;
            saddr = (t.VPN2() >> 12) + t.Mask() + 1;
            eaddr = saddr + t.Mask() + 1;
            for (addr = saddr; addr < eaddr; addr++)
            {
                if ((addr & mask) == ((t.VPN2() >> 12) & mask))
                {
                    memClearPageAddr(addr << 12);
                    Cpu->Clear(addr << 12, 0x400);
                }
            }
        }
    }

    u32 cacheKey[3] = {};
    const bool cacheKeyValid = Droidsx2RuntimeBuildTlbCacheKey(
        t.PageMask.UL, t.EntryHi.UL, t.EntryLo0.UL, t.EntryLo1.UL,
        cacheKey);
    if (cacheKeyValid && Droidsx2RuntimeRemoveTlbCacheEntry(
            &cachedTlbs.count,
            cachedTlbs.CacheEnabled0.data(),
            cachedTlbs.CacheEnabled1.data(),
            cachedTlbs.PFN0s.data(),
            cachedTlbs.PFN1s.data(),
            cachedTlbs.PageMasks.data(),
            static_cast<u32>(cachedTlbs.PageMasks.size()),
            cacheKey))
        return;]=])
_droids2_replace_between(
    _droids2_cop0_source
    "void UnmapTLB(const tlbs& t, int i)\n{"
    "\n\tfor (size_t i = 0; i < cachedTlbs.count; i++)"
    "${_droids2_new_unmap_tlb}"
    "UnmapTLB")

set(_droids2_old_cache_match [=[if (cachedTlbs.PFN0s[i] == t.PFN0() && cachedTlbs.PFN1s[i] == t.PFN1() && cachedTlbs.PageMasks[i] == ConvertPageMask(t.PageMask.UL))]=])
set(_droids2_new_cache_match [=[if (cacheKeyValid
            ? (cachedTlbs.PFN0s[i] == cacheKey[0] &&
               cachedTlbs.PFN1s[i] == cacheKey[1] &&
               cachedTlbs.PageMasks[i] == cacheKey[2])
            : (cachedTlbs.PFN0s[i] == t.PFN0() &&
               cachedTlbs.PFN1s[i] == t.PFN1() &&
               cachedTlbs.PageMasks[i] == ConvertPageMask(t.PageMask.UL)))]=])
string(FIND "${_droids2_cop0_source}" "${_droids2_old_cache_match}" _droids2_cache_match_position)
if(_droids2_cache_match_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 COP0 migration: cached TLB removal key was not found.")
endif()
string(REPLACE "${_droids2_old_cache_match}" "${_droids2_new_cache_match}"
    _droids2_cop0_source "${_droids2_cop0_source}")

set(_droids2_new_restore_tlb_mappings [=[
static void Droidsx2ApplyTlbRestoreOperation(
    void* context,
    u32 operationKind,
    u32 entryIndex,
    u32 pageMask,
    u32 entryHi,
    u32 entryLo0,
    u32 entryLo1)
{
    (void)context;
    tlbs entry;
    entry.PageMask.UL = pageMask;
    entry.EntryHi.UL = entryHi;
    entry.EntryLo0.UL = entryLo0;
    entry.EntryLo1.UL = entryLo1;

    // The Droidsx2 visitor emits Unmap=0, Cache=1 and Map=2.
    switch (operationKind)
    {
    case 0U:
        UnmapTLB(entry, static_cast<int>(entryIndex));
        break;
    case 1U:
        CacheTLBEntry(entry);
        break;
    case 2U:
        MapTLB(entry, static_cast<int>(entryIndex));
        break;
    default:
        break;
    }
}

void RestoreTLBMappings(const tlbs (&previous)[48])
{
    if (!Droidsx2RuntimeResetTlbCacheTable(
            &cachedTlbs.count,
            cachedTlbs.CacheEnabled0.data(),
            cachedTlbs.CacheEnabled1.data(),
            cachedTlbs.PFN0s.data(),
            cachedTlbs.PFN1s.data(),
            cachedTlbs.PageMasks.data(),
            static_cast<u32>(cachedTlbs.PageMasks.size())))
        cachedTlbs.count = 0;

    u32 previousWords[48U * 4U] = {};
    u32 currentWords[48U * 4U] = {};
    u32 changedSlots[48U] = {};
    for (u32 i = 0U; i < 48U; ++i)
    {
        const u32 offset = i * 4U;
        previousWords[offset] = previous[i].PageMask.UL;
        previousWords[offset + 1U] = previous[i].EntryHi.UL;
        previousWords[offset + 2U] = previous[i].EntryLo0.UL;
        previousWords[offset + 3U] = previous[i].EntryLo1.UL;
        currentWords[offset] = tlb[i].PageMask.UL;
        currentWords[offset + 1U] = tlb[i].EntryHi.UL;
        currentWords[offset + 2U] = tlb[i].EntryLo0.UL;
        currentWords[offset + 3U] = tlb[i].EntryLo1.UL;
        // Keep the host entry's own equality semantics as the source of truth.
        changedSlots[i] = previous[i] != tlb[i] ? 1U : 0U;
    }

    if (Droidsx2RuntimeVisitTlbRestorePlan(
            previousWords, currentWords, changedSlots, 48U,
            nullptr, Droidsx2ApplyTlbRestoreOperation))
        return;

    // Defensive fallback preserves the exact legacy order if the adapter is unavailable.
    for (int i = 0; i < std::ssize(tlb); i++)
    {
        if (previous[i] != tlb[i])
            UnmapTLB(previous[i], i);
    }
    for (int i = 0; i < std::ssize(tlb); i++)
    {
        CacheTLBEntry(tlb[i]);
        if (previous[i] != tlb[i])
            MapTLB(tlb[i], i);
    }
}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "void RestoreTLBMappings(const tlbs (&previous)[48])\n{"
    "\n\nvoid WriteTLB(int i, const u32* preparedEntryWords)"
    "${_droids2_new_restore_tlb_mappings}"
    "RestoreTLBMappings")

set(_droids2_new_tlbwi [=[
	void TLBWI()
	{
		u32 j = 0U;
		u32 writeWords[5] = {};
		const bool runtimeCop0 = Droidsx2BindRuntimeCop0();
		if (runtimeCop0)
		{
			if (!Droidsx2RuntimePrepareTlbWrite(false, writeWords))
			{
				Console.Warning("TLBWI with index > 47! (%d)", static_cast<int>(writeWords[0]));
				return;
			}
			j = writeWords[0];
		}
		else
		{
			j = cpuRegs.CP0.n.Index & 0x3f;
			if (j > 47)
			{
				Console.Warning("TLBWI with index > 47! (%d)", static_cast<int>(j));
				return;
			}
		}

		COP0_LOG("COP0_TLBWI %d:%x,%x,%x,%x",
			cpuRegs.CP0.n.Index, cpuRegs.CP0.n.PageMask, cpuRegs.CP0.n.EntryHi,
			cpuRegs.CP0.n.EntryLo0, cpuRegs.CP0.n.EntryLo1);

		UnmapTLB(tlb[j], j);
		WriteTLB(j, runtimeCop0 ? &writeWords[1] : nullptr);
	}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid TLBWI()\n\t{"
    "\n\tvoid TLBWR()"
    "${_droids2_new_tlbwi}"
    "TLBWI")

set(_droids2_new_tlbwr [=[
	void TLBWR()
	{
		u32 j = 0U;
		u32 writeWords[5] = {};
		const bool runtimeCop0 = Droidsx2BindRuntimeCop0();
		if (runtimeCop0)
		{
			if (!Droidsx2RuntimePrepareTlbWrite(true, writeWords))
			{
				Console.Warning("TLBWR with random > 47! (%d)", static_cast<int>(writeWords[0]));
				return;
			}
			j = writeWords[0];
		}
		else
		{
			j = cpuRegs.CP0.n.Random & 0x3f;
			if (j > 47)
			{
				Console.Warning("TLBWR with random > 47! (%d)", static_cast<int>(j));
				return;
			}
		}

		DevCon.Warning("COP0_TLBWR %d:%x,%x,%x,%x\n",
			cpuRegs.CP0.n.Random, cpuRegs.CP0.n.PageMask, cpuRegs.CP0.n.EntryHi,
			cpuRegs.CP0.n.EntryLo0, cpuRegs.CP0.n.EntryLo1);

		UnmapTLB(tlb[j], j);
		WriteTLB(j, runtimeCop0 ? &writeWords[1] : nullptr);
	}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid TLBWR()\n\t{"
    "\n\tvoid TLBP()"
    "${_droids2_new_tlbwr}"
    "TLBWR")

set(_droids2_new_tlbr [=[
	void TLBR()
	{
		COP0_LOG("COP0_TLBR %d:%x,%x,%x,%x",
			cpuRegs.CP0.n.Index, cpuRegs.CP0.n.PageMask, cpuRegs.CP0.n.EntryHi,
			cpuRegs.CP0.n.EntryLo0, cpuRegs.CP0.n.EntryLo1);

		const u32 index = cpuRegs.CP0.n.Index & 0x3f;
		if (index >= 48)
		{
			Console.Warning("TLBR with index > 47! (%d)", index);
			return;
		}
		if (!Droidsx2BindRuntimeCop0())
			return;

		Droidsx2RuntimeReadTlbEntry(index,
			tlb[index].PageMask.UL, tlb[index].EntryHi.UL,
			tlb[index].EntryLo0.UL, tlb[index].EntryLo1.UL);
	}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid TLBR()\n\t{"
    "\n\tvoid TLBWI()"
    "${_droids2_new_tlbr}"
    "TLBR")

set(_droids2_new_tlbp [=[
	void TLBP()
	{
		if (!Droidsx2BindRuntimeCop0())
			return;

		u32 entryWords[48 * 4];
		for (u32 index = 0; index < 48; ++index)
		{
			const u32 offset = index * 4;
			entryWords[offset] = tlb[index].PageMask.UL;
			entryWords[offset + 1] = tlb[index].EntryHi.UL;
			entryWords[offset + 2] = tlb[index].EntryLo0.UL;
			entryWords[offset + 3] = tlb[index].EntryLo1.UL;
		}
		Droidsx2RuntimeProbeTlb(entryWords, 48);
	}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid TLBP()\n\t{"
    "\n\tvoid MFC0()"
    "${_droids2_new_tlbp}"
    "TLBP")

set(_droids2_new_eret [=[
		if (Droidsx2BindRuntimeCop0())
		{
			cpuRegs.pc = Droidsx2RuntimeReturnFromException();
		}
		else if (cpuRegs.CP0.n.Status.b.ERL)
		{
			cpuRegs.pc = cpuRegs.CP0.n.ErrorEPC;
			cpuRegs.CP0.n.Status.b.ERL = 0;
		}
		else
		{
			cpuRegs.pc = cpuRegs.CP0.n.EPC;
			cpuRegs.CP0.n.Status.b.EXL = 0;
		}
]=])
string(FIND "${_droids2_cop0_source}" "cpuRegs.pc = Droidsx2RuntimeReturnFromException();" _droids2_eret_already_migrated)
if(_droids2_eret_already_migrated EQUAL -1)
    _droids2_replace_between(
        _droids2_cop0_source
        "\t\tif (cpuRegs.CP0.n.Status.b.ERL)\n\t\t{"
        "\n\t\tcpuUpdateOperationMode();"
        "${_droids2_new_eret}"
        "ERET")
endif()

set(_droids2_new_di [=[
	void DI()
	{
		if (Droidsx2BindRuntimeCop0())
		{
			Droidsx2RuntimeSetExtendedInterruptEnable(false);
			return;
		}

		if (cpuRegs.CP0.n.Status.b._EDI || cpuRegs.CP0.n.Status.b.EXL ||
			cpuRegs.CP0.n.Status.b.ERL || (cpuRegs.CP0.n.Status.b.KSU == 0))
		{
			cpuRegs.CP0.n.Status.b.EIE = 0;
			// IRQs are disabled so no need to do a cpu exception/event test...
			//cpuSetNextEventDelta();
		}
	}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid DI()\n\t{"
    "\n\tvoid EI()"
    "${_droids2_new_di}"
    "DI")

set(_droids2_new_ei [=[
	void EI()
	{
		if (Droidsx2BindRuntimeCop0())
		{
			if (Droidsx2RuntimeSetExtendedInterruptEnable(true))
				cpuTestIntsAfterStatusChange();
			return;
		}

		if (cpuRegs.CP0.n.Status.b._EDI || cpuRegs.CP0.n.Status.b.EXL ||
			cpuRegs.CP0.n.Status.b.ERL || (cpuRegs.CP0.n.Status.b.KSU == 0))
		{
			cpuRegs.CP0.n.Status.b.EIE = 1;
			// schedule an event test if there is an IRQ it could raise.
			cpuTestIntsAfterStatusChange();
		}
	}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid EI()\n\t{"
    "\n} // namespace COP0"
    "${_droids2_new_ei}"
    "EI")

set(_droids2_new_mfc0 [=[
    void MFC0()
    {
        // Count must be materialized even when Rt is $zero; all other reads
        // with Rt=$zero are ignored before touching the shared COP0 state.
        if ((_Rd_ != 9) && !_Rt_)
            return;
        if (!Droidsx2BindRuntimeCop0())
            return;
        if (_Rd_ == 24)
        {
            COP0_LOG("MFC0 Breakpoint debug Registers code = %x", cpuRegs.code & 0x3FF);
            return;
        }

        const u32 value = (_Rd_ == 25)
            ? Droidsx2RuntimeReadPerformanceRegister(_Imm_)
            : Droidsx2RuntimeReadCop0(_Rd_);
        if (_Rt_)
            cpuRegs.GPR.r[_Rt_].SD[0] = (s32)value;
    }
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid MFC0()\n\t{"
    "\n\tvoid MTC0()"
    "${_droids2_new_mfc0}"
    "MFC0")

set(_droids2_new_mtc0 [=[
    void MTC0()
    {
        if (!Droidsx2BindRuntimeCop0())
            return;

        const u32 value = cpuRegs.GPR.r[_Rt_].UL[0];
        switch (_Rd_)
        {
            case 12:
                // EeCop0 closes the previous performance-counter interval and
                // writes the shared Status bank. The host retains interrupt
                // re-evaluation after the register transition.
                if (!Droidsx2RuntimeWriteCop0(12U, value))
                    return;
                cpuTestIntsAfterStatusChange();
                break;

            case 16:
                // Config normalization is owned by EeCop0; this register has
                // no additional host scheduler or MMIO side effects.
                Droidsx2RuntimeWriteCop0(16U, value);
                break;

            case 24:
                COP0_LOG("MTC0 Breakpoint debug Registers code = %x", cpuRegs.code & 0x3FF);
                break;

            case 25:
                Droidsx2RuntimeWritePerformanceRegister(_Imm_, value);
                COP0_DiagnosticPCCR();
                break;

            default:
                Droidsx2RuntimeWriteCop0(_Rd_, value);
                break;
        }
    }
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tvoid MTC0()\n\t{"
    "\n\tint CPCOND0()"
    "${_droids2_new_mtc0}"
    "MTC0")

set(_droids2_new_cpc_cond0 [=[
	int CPCOND0()
	{
		return Droidsx2RuntimeEvaluateDmacCondition0(
			dmacRegs.stat.CIS, dmacRegs.pcr.CPC) ? 1 : 0;
	}
]=])
_droids2_replace_between(
    _droids2_cop0_source
    "\tint CPCOND0()\n\t{"
    "\n\tvoid BC0F()"
    "${_droids2_new_cpc_cond0}"
    "CPCOND0")


set(_droids2_old_bc0_false "if (CPCOND0() == 0)")
string(FIND "${_droids2_cop0_source}" "${_droids2_old_bc0_false}" _droids2_bc0_false_position)
if(_droids2_bc0_false_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 COP0 migration: BC0 false-branch sites were not found.")
endif()
string(REPLACE "${_droids2_old_bc0_false}"
    "if (Droidsx2RuntimeShouldTakeCop0Branch(CPCOND0() != 0, false))"
    _droids2_cop0_source "${_droids2_cop0_source}")

set(_droids2_old_bc0_true "if (CPCOND0() == 1)")
string(FIND "${_droids2_cop0_source}" "${_droids2_old_bc0_true}" _droids2_bc0_true_position)
if(_droids2_bc0_true_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 COP0 migration: BC0 true-branch sites were not found.")
endif()
string(REPLACE "${_droids2_old_bc0_true}"
    "if (Droidsx2RuntimeShouldTakeCop0Branch(CPCOND0() != 0, true))"
    _droids2_cop0_source "${_droids2_cop0_source}")

file(WRITE "${_droids2_upstream_cop0}" "${_droids2_cop0_source}")
message(STATUS "Droidsx2 COP0 migration V19 patch applied to the pinned Android CPU source.")
