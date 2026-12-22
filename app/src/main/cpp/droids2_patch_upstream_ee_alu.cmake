# Moves the first R5900 integer ALU semantic slice into Droidsx2.
set(_droids2_upstream_ee_alu "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900OpcodeImpl.cpp")
if(NOT EXISTS "${_droids2_upstream_ee_alu}")
    message(FATAL_ERROR "Droidsx2 EE ALU migration: R5900OpcodeImpl.cpp was not found.")
endif()
file(READ "${_droids2_upstream_ee_alu}" _droids2_ee_alu_source)
string(FIND "${_droids2_ee_alu_source}" "DROIDSX2_EE_INTEGER_ALU_MIGRATION_V1" _droids2_ee_alu_marker)
if(NOT _droids2_ee_alu_marker EQUAL -1)
    message(STATUS "Droidsx2 R5900 integer ALU migration V1 already applied.")
    return()
endif()
set(_droids2_include_old [=[#include "R5900.h"]=])
set(_droids2_include_new [=[#include "R5900.h"
#include "droidsx2/core/ps2/ee_integer_alu.hpp"

// DROIDSX2_EE_INTEGER_ALU_MIGRATION_V1]=])
string(FIND "${_droids2_ee_alu_source}" "${_droids2_include_old}" _include_position)
if(_include_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 EE ALU migration: R5900.h include not found.")
endif()
string(REPLACE "${_droids2_include_old}" "${_droids2_include_new}" _droids2_ee_alu_source "${_droids2_ee_alu_source}")
function(_droids2_replace_ee_alu SOURCE_VARIABLE OLD_TEXT NEW_TEXT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${OLD_TEXT}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 EE ALU migration: pinned ${LABEL} expression changed.")
    endif()
    string(LENGTH "${OLD_TEXT}" _old_length)
    string(SUBSTRING "${_source}" 0 ${_position} _before)
    math(EXPR _after_position "${_position} + ${_old_length}")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_TEXT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()
_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0]  + cpuRegs.GPR.r[_Rt_].UD[0];]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::addUnsigned(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);]=]
    "DADDU")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0]  - cpuRegs.GPR.r[_Rt_].UD[0];]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::subtractUnsigned(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);]=]
    "DSUBU")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0]  & cpuRegs.GPR.r[_Rt_].UD[0];]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::bitAnd(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);]=]
    "AND")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0]  | cpuRegs.GPR.r[_Rt_].UD[0];]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::bitOr(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);]=]
    "OR")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0]  ^ cpuRegs.GPR.r[_Rt_].UD[0];]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::bitXor(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);]=]
    "XOR")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] =~(cpuRegs.GPR.r[_Rs_].UD[0] | cpuRegs.GPR.r[_Rt_].UD[0]);]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::bitNor(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);]=]
    "NOR")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0] + u64(s64(_Imm_));]=]
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::addImmediateUnsigned(cpuRegs.GPR.r[_Rs_].UD[0], static_cast<u16>(_ImmU_));]=]
    "DADDIU")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0] & (u64)_ImmU_;]=]
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::andImmediate(cpuRegs.GPR.r[_Rs_].UD[0], static_cast<u16>(_ImmU_));]=]
    "ANDI")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0] | (u64)_ImmU_;]=]
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::orImmediate(cpuRegs.GPR.r[_Rs_].UD[0], static_cast<u16>(_ImmU_));]=]
    "ORI")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0] ^ (u64)_ImmU_;]=]
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::xorImmediate(cpuRegs.GPR.r[_Rs_].UD[0], static_cast<u16>(_ImmU_));]=]
    "XORI")

_droids2_replace_ee_alu(_droids2_ee_alu_source
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = (s32)(cpuRegs.code << 16);]=]
    [=[cpuRegs.GPR.r[_Rt_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::loadUpperImmediate(static_cast<u16>(_ImmU_));]=]
    "LUI")

file(WRITE "${_droids2_upstream_ee_alu}" "${_droids2_ee_alu_source}")
message(STATUS "Droidsx2 R5900 integer ALU migration V1 applied.")
