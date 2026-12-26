# Route the packed variable MMI word shifts through the Droidsx2-owned ALU.
# The runtime keeps its opcode dispatch and the canonical 128-bit GPR storage.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI variable-shift migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_VARIABLE_SHIFT_ALU_MIGRATION_V1" _droids2_variable_shift_marker)
if(NOT _droids2_variable_shift_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI variable-shift ALU migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_variable_shift SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI variable-shift migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI variable-shift migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_variable_shift(
    _droids2_mmi_source
    [=[void PSLLVW() {]=]
    [=[void PSLLVW() {
    if (!_Rd_) return;

    cpuRegs.GPR.r[_Rd_].UD[0] =
        droidsx2::core::ps2::EeMmiAlu::shiftLeftVariableWord(
            cpuRegs.GPR.r[_Rt_].UL[0], cpuRegs.GPR.r[_Rs_].UL[0]);
    cpuRegs.GPR.r[_Rd_].UD[1] =
        droidsx2::core::ps2::EeMmiAlu::shiftLeftVariableWord(
            cpuRegs.GPR.r[_Rt_].UL[2], cpuRegs.GPR.r[_Rs_].UL[2]);
}]=]
    "PSLLVW")

_droids2_replace_mmi_variable_shift(
    _droids2_mmi_source
    [=[void PSRLVW() {]=]
    [=[void PSRLVW() {
    if (!_Rd_) return;

    cpuRegs.GPR.r[_Rd_].UD[0] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightLogicalVariableWord(
            cpuRegs.GPR.r[_Rt_].UL[0], cpuRegs.GPR.r[_Rs_].UL[0]);
    cpuRegs.GPR.r[_Rd_].UD[1] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightLogicalVariableWord(
            cpuRegs.GPR.r[_Rt_].UL[2], cpuRegs.GPR.r[_Rs_].UL[2]);
}]=]
    "PSRLVW")

_droids2_replace_mmi_variable_shift(
    _droids2_mmi_source
    [=[void PSRAVW() {]=]
    [=[void PSRAVW() {
    if (!_Rd_) return;

    cpuRegs.GPR.r[_Rd_].UD[0] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightArithmeticVariableWord(
            cpuRegs.GPR.r[_Rt_].UL[0], cpuRegs.GPR.r[_Rs_].UL[0]);
    cpuRegs.GPR.r[_Rd_].UD[1] =
        droidsx2::core::ps2::EeMmiAlu::shiftRightArithmeticVariableWord(
            cpuRegs.GPR.r[_Rt_].UL[2], cpuRegs.GPR.r[_Rs_].UL[2]);
}]=]
    "PSRAVW")

string(APPEND _droids2_mmi_source "\n// DROIDSX2_MMI_VARIABLE_SHIFT_ALU_MIGRATION_V1\n")
file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI variable-shift ALU migration V1 applied.")
