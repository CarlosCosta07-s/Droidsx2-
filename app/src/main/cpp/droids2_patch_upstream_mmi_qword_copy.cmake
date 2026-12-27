# Route PCPYLD/PCPYUD qword selection through the Droidsx2 MMI ALU.
# Opcode dispatch and destination register storage remain in the pinned runtime.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI qword copy migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HALFWORD_INTERLEAVE_MIGRATION_V1" _droids2_halfword_marker)
if(_droids2_halfword_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI qword copy migration requires the halfword interleave stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_QWORD_COPY_MIGRATION_V1" _droids2_qword_marker)
if(NOT _droids2_qword_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI qword copy migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_qword_copy SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI qword copy migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI qword copy migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_qword_copy(
    _droids2_mmi_source
    [=[void PCPYLD()]=]
    [=[void PCPYLD() {
    GPR_reg Rs, Rt;
    if (!_Rd_) return;

    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const auto result = droidsx2::core::ps2::EeMmiAlu::copyLowQwords128(
        Rs.UD[0], Rt.UD[0]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PCPYLD")

_droids2_replace_mmi_qword_copy(
    _droids2_mmi_source
    [=[void PCPYUD()]=]
    [=[void PCPYUD() {
    GPR_reg Rs, Rt;
    if (!_Rd_) return;

    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const auto result = droidsx2::core::ps2::EeMmiAlu::copyHighQwords128(
        Rs.UD[1], Rt.UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PCPYUD")

string(REPLACE
    [=[// DROIDSX2_MMI_HALFWORD_INTERLEAVE_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_HALFWORD_INTERLEAVE_MIGRATION_V1
// DROIDSX2_MMI_QWORD_COPY_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI qword copy migration V1 applied.")
