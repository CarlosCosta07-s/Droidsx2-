# Routes fixed and word-width EE shifts through the Droidsx2 integer ALU.
# Opcode dispatch and GPR ownership stay with the active EE runtime.
set(_droids2_upstream_r5900_opcode_impl
    "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900OpcodeImpl.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900_opcode_impl}")
    message(FATAL_ERROR "Droidsx2 shift ALU migration: R5900OpcodeImpl.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900_opcode_impl}" _droids2_r5900_opcode_source)
string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_SHIFT_ALU_MIGRATION_V1" _droids2_shift_marker)
if(NOT _droids2_shift_marker EQUAL -1)
    message(STATUS "Droidsx2 EE shift ALU migration V1 already applied.")
    return()
endif()

string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_COMPARISON_ALU_MIGRATION_V1" _droids2_shared_alu_marker)
if(_droids2_shared_alu_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 shift ALU migration: prior shared ALU migrations are missing.")
endif()

function(_droids2_replace_shift_alu SOURCE_VARIABLE OLD_TEXT NEW_TEXT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${OLD_TEXT}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 shift ALU migration: pinned ${LABEL} expression changed.")
    endif()
    string(LENGTH "${OLD_TEXT}" _old_length)
    string(SUBSTRING "${_source}" 0 ${_position} _before)
    math(EXPR _after_position "${_position} + ${_old_length}")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_TEXT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = (s32)(cpuRegs.GPR.r[_Rt_].SL[0] >> _Sa_);]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightArithmetic32(static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]), static_cast<u32>(_Sa_));]=]
    "SRA")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = (s32)(cpuRegs.GPR.r[_Rt_].UL[0] >> _Sa_);]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightLogical32(static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]), static_cast<u32>(_Sa_));]=]
    "SRL")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = (s32)(cpuRegs.GPR.r[_Rt_].UL[0] << _Sa_);]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftLeftLogical32(static_cast<u32>(cpuRegs.GPR.r[_Rt_].UL[0]), static_cast<u32>(_Sa_));]=]
    "SLL")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = (u64)(cpuRegs.GPR.r[_Rt_].UD[0] << _Sa_);]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftLeftLogical64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(_Sa_));]=]
    "DSLL")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = (u64)(cpuRegs.GPR.r[_Rt_].UD[0] << (_Sa_+32));]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftLeftLogical64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(_Sa_ + 32));]=]
    "DSLL32")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = cpuRegs.GPR.r[_Rt_].SD[0] >> _Sa_;]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightArithmetic64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(_Sa_));]=]
    "DSRA")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].SD[0] = cpuRegs.GPR.r[_Rt_].SD[0] >> (_Sa_+32);]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightArithmetic64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(_Sa_ + 32));]=]
    "DSRA32")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rt_].UD[0] >> _Sa_;]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightLogical64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(_Sa_));]=]
    "DSRL")

_droids2_replace_shift_alu(
    _droids2_r5900_opcode_source
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rt_].UD[0] >> (_Sa_+32);]=]
    [=[cpuRegs.GPR.r[_Rd_].UD[0] = droidsx2::core::ps2::EeIntegerAlu::shiftRightLogical64(cpuRegs.GPR.r[_Rt_].UD[0], static_cast<u32>(_Sa_ + 32));]=]
    "DSRL32")

string(REPLACE
    "DROIDSX2_EE_COMPARISON_ALU_MIGRATION_V1"
    "DROIDSX2_EE_COMPARISON_ALU_MIGRATION_V1\n// DROIDSX2_EE_SHIFT_ALU_MIGRATION_V1"
    _droids2_r5900_opcode_source
    "${_droids2_r5900_opcode_source}")

file(WRITE "${_droids2_upstream_r5900_opcode_impl}" "${_droids2_r5900_opcode_source}")
message(STATUS "Droidsx2 EE constant shift ALU migration V1 applied.")
