# Shares R5900 signed/unsigned comparison semantics with Droidsx2.
# Host opcode dispatch, GPR ownership and zero-register behavior remain upstream.
set(_droids2_upstream_r5900_opcode_impl
    "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900OpcodeImpl.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900_opcode_impl}")
    message(FATAL_ERROR "Droidsx2 comparison ALU migration: R5900OpcodeImpl.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900_opcode_impl}" _droids2_r5900_opcode_source)
string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_COMPARISON_ALU_MIGRATION_V1" _droids2_comparison_marker)
if(NOT _droids2_comparison_marker EQUAL -1)
    message(STATUS "Droidsx2 comparison ALU migration V1 already applied.")
    return()
endif()

string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_UNSIGNED32_ALU_MIGRATION_V1" _droids2_unsigned32_marker)
if(_droids2_unsigned32_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 comparison ALU migration: prior shared ALU migrations are missing.")
endif()

function(_droids2_replace_comparison_alu SOURCE_VARIABLE OLD_TEXT NEW_TEXT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${OLD_TEXT}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 comparison ALU migration: pinned ${LABEL} expression changed.")
    endif()
    string(LENGTH "${OLD_TEXT}" _old_length)
    string(SUBSTRING "${_source}" 0 ${_position} _before)
    math(EXPR _after_position "${_position} + ${_old_length}")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_TEXT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_comparison_alu(
    _droids2_r5900_opcode_source
    [=[(cpuRegs.GPR.r[_Rs_].SD[0] < (s64)(_Imm_)) ? 1 : 0]=]
    [=[droidsx2::core::ps2::EeIntegerAlu::lessThanSignedImmediate(cpuRegs.GPR.r[_Rs_].UD[0], static_cast<u16>(_ImmU_)) ? 1 : 0]=]
    "SLTI")

_droids2_replace_comparison_alu(
    _droids2_r5900_opcode_source
    [=[(cpuRegs.GPR.r[_Rs_].UD[0] < (u64)(_Imm_)) ? 1 : 0]=]
    [=[droidsx2::core::ps2::EeIntegerAlu::lessThanUnsignedImmediate(cpuRegs.GPR.r[_Rs_].UD[0], static_cast<u16>(_ImmU_)) ? 1 : 0]=]
    "SLTIU")

_droids2_replace_comparison_alu(
    _droids2_r5900_opcode_source
    [=[(cpuRegs.GPR.r[_Rs_].SD[0] < cpuRegs.GPR.r[_Rt_].SD[0]) ? 1 : 0]=]
    [=[droidsx2::core::ps2::EeIntegerAlu::lessThanSigned(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]) ? 1 : 0]=]
    "SLT")

_droids2_replace_comparison_alu(
    _droids2_r5900_opcode_source
    [=[(cpuRegs.GPR.r[_Rs_].UD[0] < cpuRegs.GPR.r[_Rt_].UD[0]) ? 1 : 0]=]
    [=[droidsx2::core::ps2::EeIntegerAlu::lessThanUnsigned(cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]) ? 1 : 0]=]
    "SLTU")

string(REPLACE
    "DROIDSX2_EE_UNSIGNED32_ALU_MIGRATION_V1"
    "DROIDSX2_EE_UNSIGNED32_ALU_MIGRATION_V1\n// DROIDSX2_EE_COMPARISON_ALU_MIGRATION_V1"
    _droids2_r5900_opcode_source
    "${_droids2_r5900_opcode_source}")

file(WRITE "${_droids2_upstream_r5900_opcode_impl}" "${_droids2_r5900_opcode_source}")
message(STATUS "Droidsx2 R5900 comparison ALU migration V1 applied.")
