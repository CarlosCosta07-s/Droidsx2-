# Shares unsigned 32-bit EE arithmetic semantics with Droidsx2.
# Host opcode dispatch, GPR ownership and zero-register behavior remain upstream.
set(_droids2_upstream_r5900_opcode_impl
    "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900OpcodeImpl.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900_opcode_impl}")
    message(FATAL_ERROR "Droidsx2 unsigned word ALU migration: R5900OpcodeImpl.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900_opcode_impl}" _droids2_r5900_opcode_source)
string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_UNSIGNED32_ALU_MIGRATION_V1" _droids2_unsigned32_marker)
if(NOT _droids2_unsigned32_marker EQUAL -1)
    message(STATUS "Droidsx2 unsigned word ALU migration V1 already applied.")
    return()
endif()

string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_INTEGER_ALU_MIGRATION_V1" _droids2_shared_alu_marker)
if(_droids2_shared_alu_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 unsigned word ALU migration: shared ALU header include is missing.")
endif()

function(_droids2_replace_unsigned_word_alu SOURCE_VARIABLE OLD_TEXT NEW_TEXT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${OLD_TEXT}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 unsigned word ALU migration: pinned ${LABEL} expression changed.")
    endif()
    string(LENGTH "${OLD_TEXT}" _old_length)
    string(SUBSTRING "${_source}" 0 ${_position} _before)
    math(EXPR _after_position "${_position} + ${_old_length}")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_TEXT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_unsigned_word_alu(
    _droids2_r5900_opcode_source
    [=[u64(s64(s32(cpuRegs.GPR.r[_Rs_].UL[0] + u32(s32(_Imm_)))))]=]
    [=[droidsx2::core::ps2::EeIntegerAlu::addImmediateUnsigned32(static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]), static_cast<u16>(_ImmU_))]=]
    "ADDIU")

_droids2_replace_unsigned_word_alu(
    _droids2_r5900_opcode_source
    [=[u64(s64(s32(cpuRegs.GPR.r[_Rs_].UL[0]  + cpuRegs.GPR.r[_Rt_].UL[0])))]=]
    [=[droidsx2::core::ps2::EeIntegerAlu::addUnsigned32(static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]), static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]))]=]
    "ADDU")

_droids2_replace_unsigned_word_alu(
    _droids2_r5900_opcode_source
    [=[u64(s64(s32(cpuRegs.GPR.r[_Rs_].UL[0]  - cpuRegs.GPR.r[_Rt_].UL[0])))]=]
    [=[droidsx2::core::ps2::EeIntegerAlu::subtractUnsigned32(static_cast<u32>(cpuRegs.GPR.r[_Rs_].UL[0]), static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]))]=]
    "SUBU")

string(REPLACE
    "DROIDSX2_EE_SIGNED32_ALU_MIGRATION_V1"
    "DROIDSX2_EE_SIGNED32_ALU_MIGRATION_V1\n// DROIDSX2_EE_UNSIGNED32_ALU_MIGRATION_V1"
    _droids2_r5900_opcode_source
    "${_droids2_r5900_opcode_source}")

file(WRITE "${_droids2_upstream_r5900_opcode_impl}" "${_droids2_r5900_opcode_source}")
message(STATUS "Droidsx2 unsigned word ALU migration V1 applied.")
