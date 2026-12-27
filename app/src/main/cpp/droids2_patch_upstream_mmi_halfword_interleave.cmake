# Route PINTH/PINTEH halfword interleaves through the Droidsx2 MMI ALU.
# The upstream opcode wrappers retain dispatch and own the destination register.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI halfword interleave migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_RGBA5551_CONVERSION_MIGRATION_V1" _droids2_rgba_marker)
if(_droids2_rgba_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI halfword interleave migration requires the RGBA5551 stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HALFWORD_INTERLEAVE_MIGRATION_V1" _droids2_interleave_marker)
if(NOT _droids2_interleave_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI halfword interleave migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_interleave SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI halfword interleave migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI halfword interleave migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_interleave(
    _droids2_mmi_source
    [=[void PINTH()]=]
    [=[void PINTH() {
    GPR_reg Rs, Rt;
    if (!_Rd_) return;

    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveHalfwords128(
        Rs.UD[0], Rs.UD[1], Rt.UD[0], Rt.UD[1], 4U, 0U, 1U);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PINTH")

_droids2_replace_mmi_interleave(
    _droids2_mmi_source
    [=[void PINTEH()]=]
    [=[void PINTEH() {
    GPR_reg Rs, Rt;
    if (!_Rd_) return;

    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const auto result = droidsx2::core::ps2::EeMmiAlu::interleaveHalfwords128(
        Rs.UD[0], Rs.UD[1], Rt.UD[0], Rt.UD[1], 0U, 0U, 2U);
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
}]=]
    "PINTEH")

string(REPLACE
    [=[// DROIDSX2_MMI_RGBA5551_CONVERSION_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_RGBA5551_CONVERSION_MIGRATION_V1
// DROIDSX2_MMI_HALFWORD_INTERLEAVE_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI halfword interleave migration V1 applied.")
