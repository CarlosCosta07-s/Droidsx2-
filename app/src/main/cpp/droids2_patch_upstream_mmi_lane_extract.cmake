# Route MMI lane extraction and packing through the Droidsx2 ALU.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI lane-extract migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PERMUTATION_ALU_MIGRATION_V1" _droids2_permutation_marker)
if(_droids2_permutation_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI lane-extract migration requires the permutation stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_LANE_EXTRACT_MIGRATION_V1" _droids2_lane_extract_marker)
if(NOT _droids2_lane_extract_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI lane-extract migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_lane_extract SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI lane-extract migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI lane-extract migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PEXTLW() {]=]
    [=[void PEXTLW() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveLowWords128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PEXTLW")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PEXTUW() {]=]
    [=[void PEXTUW() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveHighWords128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PEXTUW")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PPACW() {]=]
    [=[void PPACW() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::packEvenWords128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PPACW")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PEXTLH() {]=]
    [=[void PEXTLH() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveLowHalfwords128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PEXTLH")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PEXTUH() {]=]
    [=[void PEXTUH() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveHighHalfwords128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PEXTUH")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PPACH() {]=]
    [=[void PPACH() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::packEvenHalfwords128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PPACH")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PEXTLB() {]=]
    [=[void PEXTLB() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveLowBytes128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PEXTLB")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PEXTUB() {]=]
    [=[void PEXTUB() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveHighBytes128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PEXTUB")

_droids2_replace_mmi_lane_extract(
    _droids2_mmi_source
    [=[void PPACB() {]=]
    [=[void PPACB() {
    if (!_Rd_) return;
    const auto result = droidsx2::core::ps2::EeMmiAlu::packEvenBytes128(
        cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1],
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PPACB")

string(REPLACE
    [=[// DROIDSX2_MMI_PERMUTATION_ALU_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_PERMUTATION_ALU_MIGRATION_V1
// DROIDSX2_MMI_LANE_EXTRACT_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI lane-extract migration V1 applied.")
