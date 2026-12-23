# Routes a first, bounded group of packed integer MMI lane operations
# through Droidsx2. The active runtime retains 128-bit GPR storage and dispatch.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI lane migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_LANE_ALU_MIGRATION_V1" _droids2_mmi_marker)
if(NOT _droids2_mmi_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI lane ALU migration V1 already applied.")
    return()
endif()

set(_droids2_mmi_include_old [=[#include "Common.h"]=])
set(_droids2_mmi_include_new [=[#include "Common.h"
#include "droidsx2/core/ps2/ee_mmi_alu.hpp"

 // DROIDSX2_MMI_LANE_ALU_MIGRATION_V1]=])
string(REPLACE "${_droids2_mmi_include_old}" "${_droids2_mmi_include_new}"
    _droids2_mmi_source "${_droids2_mmi_source}")

function(_droids2_replace_mmi_lane_helper SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI lane migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI lane migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PADDW(int n)]=]
    [=[static __fi void _PADDW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::addWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PADDW")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PSUBW(int n)]=]
    [=[static __fi void _PSUBW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PSUBW")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PCGTW(int n)]=]
    [=[static __fi void _PCGTW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::greaterThanSignedWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n])
            ? 0xFFFFFFFFU : 0U;
}]=]
    "_PCGTW")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PMAXW(int n)]=]
    [=[static __fi void _PMAXW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::maxSignedWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PMAXW")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PADDH(int n)]=]
    [=[static __fi void _PADDH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::addHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PADDH")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PSUBH(int n)]=]
    [=[static __fi void _PSUBH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PSUBH")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PCGTH(int n)]=]
    [=[static __fi void _PCGTH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::greaterThanSignedHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n])
            ? 0xFFFFU : 0U;
}]=]
    "_PCGTH")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PMAXH(int n)]=]
    [=[static __fi void _PMAXH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::maxSignedHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PMAXH")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PADDSW(int n)]=]
    [=[static __fi void _PADDSW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::addSaturatingSignedWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PADDSW")
_droids2_replace_mmi_lane_helper(
    _droids2_mmi_source
    [=[static __fi void _PSUBSW(int n)]=]
    [=[static __fi void _PSUBSW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractSaturatingSignedWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PSUBSW")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI lane ALU migration V1 applied.")
