# Route the six fixed-count MMI lane shifts through the Droidsx2-owned ALU.
# The upstream runtime retains opcode dispatch and authoritative GPR storage.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI shift migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_SHIFT_ALU_MIGRATION_V1" _droids2_shift_marker)
if(NOT _droids2_shift_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI shift ALU migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_shift_helper SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI shift migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI shift migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_shift_helper(
    _droids2_mmi_source
    [=[void _PSLLH(int n)]=]
    [=[void _PSLLH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::shiftLeftHalfword(
            cpuRegs.GPR.r[_Rt_].US[n], _Sa_ & 0xf);
}]=]
    "_PSLLH")

_droids2_replace_mmi_shift_helper(
    _droids2_mmi_source
    [=[static __fi void _PSRLH(int n)]=]
    [=[static __fi void _PSRLH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightLogicalHalfword(
            cpuRegs.GPR.r[_Rt_].US[n], _Sa_ & 0xf);
}]=]
    "_PSRLH")

_droids2_replace_mmi_shift_helper(
    _droids2_mmi_source
    [=[static __fi void _PSRAH(int n)]=]
    [=[static __fi void _PSRAH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightArithmeticHalfword(
            cpuRegs.GPR.r[_Rt_].US[n], _Sa_ & 0xf);
}]=]
    "_PSRAH")

_droids2_replace_mmi_shift_helper(
    _droids2_mmi_source
    [=[static __fi void _PSLLW(int n)]=]
    [=[static __fi void _PSLLW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::shiftLeftWord(
            cpuRegs.GPR.r[_Rt_].UL[n], _Sa_);
}]=]
    "_PSLLW")

_droids2_replace_mmi_shift_helper(
    _droids2_mmi_source
    [=[static __fi void _PSRLW(int n)]=]
    [=[static __fi void _PSRLW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightLogicalWord(
            cpuRegs.GPR.r[_Rt_].UL[n], _Sa_);
}]=]
    "_PSRLW")

_droids2_replace_mmi_shift_helper(
    _droids2_mmi_source
    [=[static __fi void _PSRAW(int n)]=]
    [=[static __fi void _PSRAW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightArithmeticWord(
            cpuRegs.GPR.r[_Rt_].UL[n], _Sa_);
}]=]
    "_PSRAW")

string(APPEND _droids2_mmi_source "\n// DROIDSX2_MMI_SHIFT_ALU_MIGRATION_V1\n")
file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI fixed-count shift ALU migration V1 applied.")
