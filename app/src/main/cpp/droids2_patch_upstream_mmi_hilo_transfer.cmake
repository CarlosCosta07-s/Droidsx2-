# Route PMFHI/PMFLO/PMTHI/PMTLO through the Droidsx2 MMI transfer helpers.
# The runtime remains the owner of the authoritative GPR and HI/LO storage.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI HI/LO transfer migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_QWORD_COPY_MIGRATION_V1" _droids2_qword_marker)
if(_droids2_qword_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI HI/LO transfer migration requires the qword copy stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HILO_TRANSFER_MIGRATION_V1" _droids2_hilo_marker)
if(NOT _droids2_hilo_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI HI/LO transfer migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_hilo_transfer SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI HI/LO transfer migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI HI/LO transfer migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_hilo_transfer(
    _droids2_mmi_source
    [=[void PMFHI()]=]
    [=[void PMFHI() {
    if (!_Rd_) return;

    const auto sourceLow = cpuRegs.HI.UD[0];
    const auto sourceHigh = cpuRegs.HI.UD[1];
    const auto result = droidsx2::core::ps2::EeMmiAlu::transferHiToGpr128(
        sourceLow, sourceHigh);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PMFHI")

_droids2_replace_mmi_hilo_transfer(
    _droids2_mmi_source
    [=[void PMFLO()]=]
    [=[void PMFLO() {
    if (!_Rd_) return;

    const auto sourceLow = cpuRegs.LO.UD[0];
    const auto sourceHigh = cpuRegs.LO.UD[1];
    const auto result = droidsx2::core::ps2::EeMmiAlu::transferLoToGpr128(
        sourceLow, sourceHigh);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PMFLO")

_droids2_replace_mmi_hilo_transfer(
    _droids2_mmi_source
    [=[void PMTHI()]=]
    [=[void PMTHI() {
    GPR_reg Rs;
    Rs = cpuRegs.GPR.r[_Rs_];
    const auto result = droidsx2::core::ps2::EeMmiAlu::transferGprToHi128(
        Rs.UD[0], Rs.UD[1]);
    cpuRegs.HI.UD[0] = result.low;
    cpuRegs.HI.UD[1] = result.high;
}]=]
    "PMTHI")

_droids2_replace_mmi_hilo_transfer(
    _droids2_mmi_source
    [=[void PMTLO()]=]
    [=[void PMTLO() {
    GPR_reg Rs;
    Rs = cpuRegs.GPR.r[_Rs_];
    const auto result = droidsx2::core::ps2::EeMmiAlu::transferGprToLo128(
        Rs.UD[0], Rs.UD[1]);
    cpuRegs.LO.UD[0] = result.low;
    cpuRegs.LO.UD[1] = result.high;
}]=]
    "PMTLO")

string(REPLACE
    [=[// DROIDSX2_MMI_QWORD_COPY_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_QWORD_COPY_MIGRATION_V1
// DROIDSX2_MMI_HILO_TRANSFER_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI HI/LO transfer migration V1 applied.")
