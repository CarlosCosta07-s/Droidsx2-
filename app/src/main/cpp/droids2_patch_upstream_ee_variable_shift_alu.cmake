# Routes variable EE shifts through the Droidsx2 integer ALU.
# The host keeps instruction dispatch, GPR ownership and zero-register rules.
set(_droids2_upstream_r5900_opcode_impl
    "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900OpcodeImpl.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900_opcode_impl}")
    message(FATAL_ERROR "Droidsx2 variable shift migration: R5900OpcodeImpl.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900_opcode_impl}" _droids2_r5900_opcode_source)
string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_VARIABLE_SHIFT_ALU_MIGRATION_V1" _droids2_variable_shift_marker)
if(NOT _droids2_variable_shift_marker EQUAL -1)
    message(STATUS "Droidsx2 EE variable shift ALU migration V1 already applied.")
    return()
endif()

string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_SHIFT_ALU_MIGRATION_V1" _droids2_constant_shift_marker)
if(_droids2_constant_shift_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 variable shift migration: constant shift ALU migration is missing.")
endif()

function(_droids2_replace_variable_shift_alu SOURCE_VARIABLE OLD_TEXT NEW_TEXT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${OLD_TEXT}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 variable shift migration: pinned ${LABEL} expression changed.")
    endif()
    string(LENGTH "${OLD_TEXT}" _old_length)
    string(SUBSTRING "${_source}" 0 ${_position} _before)
    math(EXPR _after_position "${_position} + ${_old_length}")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_TEXT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_variable_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = (s32)(cpuRegs.GPR.r[_Rt_].UL[0] << (cpuRegs.GPR.r[_Rs_].UL[0] &0x1f));]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftLeftLogicalVariable32(static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]), static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]));]=]
    "SLLV")

_droids2_replace_variable_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = (s32)(cpuRegs.GPR.r[_Rt_].SL[0] >> (cpuRegs.GPR.r[_Rs_].UL[0] &0x1f));]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightArithmeticVariable32(static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]), static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]));]=]
    "SRAV")

_droids2_replace_variable_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = (s32)(cpuRegs.GPR.r[_Rt_].UL[0] >> (cpuRegs.GPR.r[_Rs_].UL[0] &0x1f));]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightLogicalVariable32(static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]), static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]));]=]
    "SRLV")

_droids2_replace_variable_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = (u64)(cpuRegs.GPR.r[_Rt_].UD[0] << (cpuRegs.GPR.r[_Rs_].UL[0] &0x3f));]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftLeftLogicalVariable64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]));]=]
    "DSLLV")

_droids2_replace_variable_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = (s64)(cpuRegs.GPR.r[_Rt_].SD[0] >> (cpuRegs.GPR.r[_Rs_].UL[0] &0x3f));]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightArithmeticVariable64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]));]=]
    "DSRAV")

_droids2_replace_variable_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = (u64)(cpuRegs.GPR.r[_Rt_].UD[0] >> (cpuRegs.GPR.r[_Rs_].UL[0] &0x3f));]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightLogicalVariable64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]));]=]
    "DSRLV")

string(REPLACE
    "DROIDSX2_EE_SHIFT_ALU_MIGRATION_V1"
    "DROIDSX2_EE_SHIFT_ALU_MIGRATION_V1\n// DROIDSX2_EE_VARIABLE_SHIFT_ALU_MIGRATION_V1"
    _droids2_r5900_opcode_source
    "${_droids2_r5900_opcode_source}")

file(WRITE "${_droids2_upstream_r5900_opcode_impl}" "${_droids2_r5900_opcode_source}")
message(STATUS "Droidsx2 EE variable shift ALU migration V1 applied.")
