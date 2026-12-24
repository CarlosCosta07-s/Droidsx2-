# Route PLZCW through the Droidsx2-owned integer/MMI ALU.
# The upstream opcode entry, register storage and zero-register handling stay intact.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 PLZCW migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
foreach(_required_marker
    "DROIDSX2_MMI_MIN_ALU_MIGRATION_V1")
    string(FIND "${_droids2_mmi_source}" "${_required_marker}" _marker_position)
    if(_marker_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 PLZCW migration requires the signed-minimum MMI stage.")
    endif()
endforeach()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PLZCW_ALU_MIGRATION_V1" _droids2_plzcw_marker)
if(NOT _droids2_plzcw_marker EQUAL -1)
    message(STATUS "Droidsx2 PLZCW migration V1 already applied.")
    return()
endif()

function(_droids2_replace_plzcw SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 PLZCW migration: pinned function start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 PLZCW migration: pinned function end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_plzcw(
    _droids2_mmi_source
    [=[void PLZCW() {]=]
    [=[void PLZCW() {
    if (!_Rd_)
        return;

    cpuRegs.GPR.r[_Rd_].UL[0] =
        droidsx2::core::ps2::EeMmiAlu::countLeadingSignBitsMinusOne(
            cpuRegs.GPR.r[_Rs_].UL[0]);
    cpuRegs.GPR.r[_Rd_].UL[1] =
        droidsx2::core::ps2::EeMmiAlu::countLeadingSignBitsMinusOne(
            cpuRegs.GPR.r[_Rs_].UL[1]);
}]=])

string(REPLACE
    [=[// DROIDSX2_MMI_MIN_ALU_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_MIN_ALU_MIGRATION_V1
// DROIDSX2_MMI_PLZCW_ALU_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 PLZCW migration V1 applied.")
