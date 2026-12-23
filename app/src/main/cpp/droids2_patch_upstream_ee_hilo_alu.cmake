# Routes R5900 word multiply/divide semantics through the Droidsx2 integer ALU.
# Opcode dispatch, HI/LO storage, and guest register ownership stay in the runtime.
set(_droids2_upstream_r5900_opcode_impl
    "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900OpcodeImpl.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900_opcode_impl}")
    message(FATAL_ERROR "Droidsx2 HI/LO ALU migration: R5900OpcodeImpl.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900_opcode_impl}" _droids2_r5900_opcode_source)
string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_HILO_ALU_MIGRATION_V1" _droids2_hilo_marker)
if(NOT _droids2_hilo_marker EQUAL -1)
    message(STATUS "Droidsx2 EE HI/LO ALU migration V1 already applied.")
    return()
endif()

string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_VARIABLE_SHIFT_ALU_MIGRATION_V1" _droids2_variable_shift_marker)
if(_droids2_variable_shift_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 HI/LO ALU migration: prior shared ALU migrations are missing.")
endif()

function(_droids2_replace_hilo_function SOURCE_VARIABLE START_ANCHOR END_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 HI/LO ALU migration: pinned ${LABEL} function start changed.")
    endif()
    # Search for the closing anchor only after this handler begins. The
    # upstream MULT and MULTU functions share the same following comment.
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "${END_ANCHOR}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 HI/LO ALU migration: pinned ${LABEL} function end changed.")
    endif()
    math(EXPR _end "${_start} + ${_relative_end}")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    # The end anchor intentionally begins at the original function's closing
    # newline+brace. Skip those two characters because NEW_FUNCTION already
    # contains its closing brace; retain the following separator/comment.
    math(EXPR _after_position "${_end} + 2")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_hilo_function(
    _droids2_r5900_opcode_source
    [=[void DIV()
{]=]
    [=[
}

// Result is stored in HI/LO [no arithmetic exceptions]
]=]
    [=[void DIV()
{
    // DROIDSX2_EE_HILO_ALU_MIGRATION_V1
    const auto result = droidsx2::core::ps2::EeIntegerAlu::divideSignedWord(
        cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
    cpuRegs.LO.UD[0] = result.low;
    cpuRegs.HI.UD[0] = result.high;
}]=]
    "DIV")

_droids2_replace_hilo_function(
    _droids2_r5900_opcode_source
    [=[void DIVU()
{]=]
    [=[
}

// Result is written to both HI/LO and to the _Rd_ (Lo only)
]=]
    [=[void DIVU()
{
    const auto result = droidsx2::core::ps2::EeIntegerAlu::divideUnsignedWord(
        cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
    cpuRegs.LO.UD[0] = result.low;
    cpuRegs.HI.UD[0] = result.high;
}]=]
    "DIVU")

_droids2_replace_hilo_function(
    _droids2_r5900_opcode_source
    [=[void MULT()
{]=]
    [=[
}

// Result is written to both HI/LO and to the _Rd_ (Lo only)
]=]
    [=[void MULT()
{
    const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplySignedWord(
        cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
    cpuRegs.LO.UD[0] = result.low;
    cpuRegs.HI.UD[0] = result.high;
    if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
}]=]
    "MULT")

_droids2_replace_hilo_function(
    _droids2_r5900_opcode_source
    [=[void MULTU()
{]=]
    [=[
}

/*********************************************************
* Load higher 16 bits of the first word in GPR with imm  *]=]
    [=[void MULTU()
{
    const auto result = droidsx2::core::ps2::EeIntegerAlu::multiplyUnsignedWord(
        cpuRegs.GPR.r[_Rs_].UL[0], cpuRegs.GPR.r[_Rt_].UL[0]);
    cpuRegs.LO.UD[0] = result.low;
    cpuRegs.HI.UD[0] = result.high;
    if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
}

]=]
    "MULTU")

file(WRITE "${_droids2_upstream_r5900_opcode_impl}" "${_droids2_r5900_opcode_source}")
message(STATUS "Droidsx2 EE HI/LO ALU migration V1 applied.")
