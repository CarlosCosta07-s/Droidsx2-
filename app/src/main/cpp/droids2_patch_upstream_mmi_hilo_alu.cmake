# Routes the R5900 MMI/secondary HI-LO arithmetic handlers through Droidsx2.
# Register ownership and opcode dispatch stay in the active runtime.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI HI/LO migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HILO_ALU_MIGRATION_V1" _droids2_mmi_marker)
if(NOT _droids2_mmi_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI HI/LO ALU migration V1 already applied.")
    return()
endif()

set(_droids2_mmi_include_old [=[#include "Common.h"]=])
set(_droids2_mmi_include_new [=[#include "Common.h"
#include "droidsx2/core/ps2/ee_integer_alu.hpp"

// DROIDSX2_MMI_HILO_ALU_MIGRATION_V1]=])
string(FIND "${_droids2_mmi_source}" "${_droids2_mmi_include_old}" _droids2_mmi_include_pos)
if(_droids2_mmi_include_pos EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI HI/LO migration: Common.h include not found.")
endif()
string(REPLACE "${_droids2_mmi_include_old}" "${_droids2_mmi_include_new}"
    _droids2_mmi_source "${_droids2_mmi_source}")

function(_droids2_replace_mmi_hilo_function SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI HI/LO migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "
	}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI HI/LO migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 3")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void MADD() {]=]
    [=[	void MADD() {
		const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplyAccumulateSignedWord(
			cpuRegs.LO.UL[0], cpuRegs.HI.UL[0],
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[0] = result.low;
		cpuRegs.HI.UD[0] = result.high;
		if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
	}]=]
    "MADD")

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void MADDU() {]=]
    [=[	void MADDU() {
		const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplyAccumulateUnsignedWord(
			cpuRegs.LO.UL[0], cpuRegs.HI.UL[0],
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[0] = result.low;
		cpuRegs.HI.UD[0] = result.high;
		if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
	}]=]
    "MADDU")

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void MADD1() {]=]
    [=[	void MADD1() {
		const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplyAccumulateSignedWord(
			cpuRegs.LO.UL[2], cpuRegs.HI.UL[2],
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[1] = result.low;
		cpuRegs.HI.UD[1] = result.high;
		if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
	}]=]
    "MADD1")

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void MADDU1() {]=]
    [=[	void MADDU1() {
		const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplyAccumulateUnsignedWord(
			cpuRegs.LO.UL[2], cpuRegs.HI.UL[2],
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[1] = result.low;
		cpuRegs.HI.UD[1] = result.high;
		if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
	}]=]
    "MADDU1")

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void MULT1() {]=]
    [=[	void MULT1() {
		const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplySignedWord(
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[1] = result.low;
		cpuRegs.HI.UD[1] = result.high;
		if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
	}]=]
    "MULT1")

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void MULTU1() {]=]
    [=[	void MULTU1() {
		const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplyUnsignedWord(
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[1] = result.low;
		cpuRegs.HI.UD[1] = result.high;
		if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
	}]=]
    "MULTU1")

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void DIV1() {]=]
    [=[	void DIV1() {
		const auto result = droidsx2::core::ps2::EeIntegerAlu::divideSignedWord(
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[1] = result.low;
		cpuRegs.HI.UD[1] = result.high;
	}]=]
    "DIV1")

_droids2_replace_mmi_hilo_function(
    _droids2_mmi_source
    [=[	void DIVU1()
	{]=]
    [=[	void DIVU1()
	{
		const auto result = droidsx2::core::ps2::EeIntegerAlu::divideUnsignedWord(
			cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
		cpuRegs.LO.UD[1] = result.low;
		cpuRegs.HI.UD[1] = result.high;
	}]=]
    "DIVU1")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI HI/LO ALU migration V1 applied.")
