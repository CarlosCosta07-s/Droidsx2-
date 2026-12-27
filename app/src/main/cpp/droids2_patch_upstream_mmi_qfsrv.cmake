# Route QFSRV through the Droidsx2-owned 128-bit funnel-shift helper.
# Source GPR snapshots, SA state, and destination storage remain runtime-owned.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI QFSRV migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HILO_TRANSFER_MIGRATION_V1" _droids2_hilo_marker)
if(_droids2_hilo_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI QFSRV migration requires the HI/LO transfer stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_QFSRV_MIGRATION_V1" _droids2_qfsrv_marker)
if(NOT _droids2_qfsrv_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI QFSRV migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_qfsrv SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI QFSRV migration: pinned QFSRV handler start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI QFSRV migration: pinned QFSRV handler end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_qfsrv(
    _droids2_mmi_source
    [=[void QFSRV()]=]
    [=[void QFSRV() {
    GPR_reg Rs, Rt;
    if (!_Rd_) return;

    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const std::uint32_t shiftBits = cpuRegs.sa << 3U;
    const auto result = droidsx2::core::ps2::EeMmiAlu::funnelShiftRight128(
        Rs.UD[0], Rs.UD[1], Rt.UD[0], Rt.UD[1], shiftBits);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=])

string(REPLACE
    [=[// DROIDSX2_MMI_HILO_TRANSFER_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_HILO_TRANSFER_MIGRATION_V1
// DROIDSX2_MMI_QFSRV_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI QFSRV migration V1 applied.")
