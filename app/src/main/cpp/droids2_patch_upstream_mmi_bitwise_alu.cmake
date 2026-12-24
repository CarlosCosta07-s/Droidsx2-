# Route the packed 128-bit logical MMI instructions through the Droidsx2 ALU.
# Keep upstream dispatch, zero-register handling and GPR storage unchanged.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI bitwise migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PLZCW_ALU_MIGRATION_V1" _droids2_plzcw_marker)
if(_droids2_plzcw_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI bitwise migration requires the PLZCW stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_BITWISE_ALU_MIGRATION_V1" _droids2_bitwise_marker)
if(NOT _droids2_bitwise_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI bitwise migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_bitwise SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI bitwise migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI bitwise migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_bitwise(
    _droids2_mmi_source
    [=[void PAND() {]=]
    [=[void PAND() {
    if (!_Rd_) return;
    cpuRegs.GPR.r[_Rd_].UD[0] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseAnd64(
            cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);
    cpuRegs.GPR.r[_Rd_].UD[1] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseAnd64(
            cpuRegs.GPR.r[_Rs_].UD[1], cpuRegs.GPR.r[_Rt_].UD[1]);
}]=]
    "PAND")

_droids2_replace_mmi_bitwise(
    _droids2_mmi_source
    [=[void POR() {]=]
    [=[void POR() {
    if (!_Rd_) return;
    cpuRegs.GPR.r[_Rd_].UD[0] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseOr64(
            cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);
    cpuRegs.GPR.r[_Rd_].UD[1] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseOr64(
            cpuRegs.GPR.r[_Rs_].UD[1], cpuRegs.GPR.r[_Rt_].UD[1]);
}]=]
    "POR")

_droids2_replace_mmi_bitwise(
    _droids2_mmi_source
    [=[void PXOR() {]=]
    [=[void PXOR() {
    if (!_Rd_) return;
    cpuRegs.GPR.r[_Rd_].UD[0] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseXor64(
            cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);
    cpuRegs.GPR.r[_Rd_].UD[1] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseXor64(
            cpuRegs.GPR.r[_Rs_].UD[1], cpuRegs.GPR.r[_Rt_].UD[1]);
}]=]
    "PXOR")

_droids2_replace_mmi_bitwise(
    _droids2_mmi_source
    [=[void PNOR () {]=]
    [=[void PNOR () {
    if (!_Rd_) return;
    cpuRegs.GPR.r[_Rd_].UD[0] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseNor64(
            cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rt_].UD[0]);
    cpuRegs.GPR.r[_Rd_].UD[1] =
        droidsx2::core::ps2::EeMmiAlu::bitwiseNor64(
            cpuRegs.GPR.r[_Rs_].UD[1], cpuRegs.GPR.r[_Rt_].UD[1]);
}]=]
    "PNOR")

string(REPLACE
    [=[// DROIDSX2_MMI_PLZCW_ALU_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_PLZCW_ALU_MIGRATION_V1
// DROIDSX2_MMI_BITWISE_ALU_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI bitwise migration V1 applied.")
