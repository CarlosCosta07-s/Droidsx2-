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
string(FIND "${_droids2_cop0_source}" "DROIDSX2_COP0_MIGRATION_V1" _droids2_patch_marker)
if(NOT _droids2_patch_marker EQUAL -1)
    message(STATUS "Droidsx2 COP0 migration patch already applied.")
    return()
endif()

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

// DROIDSX2_COP0_MIGRATION_V1
extern "C" bool Droidsx2RuntimeBindCop0(
    u32* registers, u32* performanceRegisters,
    u64* eeCycles, u64* lastCop0Cycle, u64* lastPerformanceCycles);
extern "C" u32 Droidsx2RuntimeReadCop0(u32 index);
extern "C" u32 Droidsx2RuntimeReadPerformanceRegister(u32 selector);
extern "C" bool Droidsx2RuntimeWriteCop0(u32 index, u32 value);
extern "C" bool Droidsx2RuntimeWritePerformanceRegister(u32 selector, u32 value);
extern "C" void Droidsx2RuntimeUpdatePerformanceCounters();

static bool Droidsx2BindRuntimeCop0()
{
    return Droidsx2RuntimeBindCop0(
        cpuRegs.CP0.r, cpuRegs.PERF.r, &cpuRegs.cycle,
        &cpuRegs.lastCOP0Cycle, cpuRegs.lastPerformanceCycle);
}
]=])
string(FIND "${_droids2_cop0_source}" "${_droids2_old_includes}" _include_position)
if(_include_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 COP0 migration: unexpected COP0.cpp include block.")
endif()
string(REPLACE "${_droids2_old_includes}" "${_droids2_new_includes}"
    _droids2_cop0_source "${_droids2_cop0_source}")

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
                WriteCP0Status(value);
                break;

            case 16:
                WriteCP0Config(value);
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

file(WRITE "${_droids2_upstream_cop0}" "${_droids2_cop0_source}")
message(STATUS "Droidsx2 COP0 migration patch applied to the pinned Android CPU source.")
