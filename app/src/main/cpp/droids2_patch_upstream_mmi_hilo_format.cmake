# Route PMFHL and PMTHL HI/LO data transformations through Droidsx2.
# The runtime continues to own the authoritative HI/LO and GPR register storage.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI HI/LO format migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_LANE_EXTRACT_MIGRATION_V1" _droids2_lane_extract_marker)
if(_droids2_lane_extract_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI HI/LO format migration requires the lane-extract stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HILO_FORMAT_MIGRATION_V1" _droids2_hilo_marker)
if(NOT _droids2_hilo_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI HI/LO format migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_hilo_format SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI HI/LO format migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI HI/LO format migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_hilo_format(
    _droids2_mmi_source
    [=[void PMFHL() {]=]
    [=[void PMFHL() {
    if (!_Rd_) return;

    const droidsx2::core::ps2::EeMmiAlu::HiLoWords source{
        {cpuRegs.LO.UL[0], cpuRegs.LO.UL[1], cpuRegs.LO.UL[2], cpuRegs.LO.UL[3]},
        {cpuRegs.HI.UL[0], cpuRegs.HI.UL[1], cpuRegs.HI.UL[2], cpuRegs.HI.UL[3]}
    };
    const auto result =
        droidsx2::core::ps2::EeMmiAlu::formatHiLo(_Sa_, source);
    if (!result.writes) return;

    cpuRegs.GPR.r[_Rd_].UD[0] = result.value.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.value.high;
}]=]
    "PMFHL")

_droids2_replace_mmi_hilo_format(
    _droids2_mmi_source
    [=[void PMTHL() {]=]
    [=[void PMTHL() {
    if (_Sa_ != 0) return;

    const auto writeback =
        droidsx2::core::ps2::EeMmiAlu::distributePmthlWords(
            cpuRegs.GPR.r[_Rs_].UD[0], cpuRegs.GPR.r[_Rs_].UD[1]);
    cpuRegs.LO.UL[0] = writeback.lo0;
    cpuRegs.HI.UL[0] = writeback.hi0;
    cpuRegs.LO.UL[2] = writeback.lo2;
    cpuRegs.HI.UL[2] = writeback.hi2;
}]=]
    "PMTHL")

string(REPLACE
    [=[// DROIDSX2_MMI_LANE_EXTRACT_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_LANE_EXTRACT_MIGRATION_V1
// DROIDSX2_MMI_HILO_FORMAT_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI HI/LO format migration V1 applied.")
