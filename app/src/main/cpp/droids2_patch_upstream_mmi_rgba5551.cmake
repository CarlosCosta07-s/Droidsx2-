# Route the PEXT5/PPAC5 conversion helpers through the Droidsx2 MMI ALU.
# The R5900 runtime keeps opcode wrappers and owns all vector register writes.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI RGBA5551 conversion migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HILO_FORMAT_MIGRATION_V1" _droids2_hilo_marker)
if(_droids2_hilo_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI RGBA5551 migration requires the HI/LO format stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_RGBA5551_CONVERSION_MIGRATION_V1" _droids2_rgba_marker)
if(NOT _droids2_rgba_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI RGBA5551 conversion migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_rgba_helper SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI RGBA5551 migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI RGBA5551 migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_rgba_helper(
    _droids2_mmi_source
    [=[void  _PEXT5(int n)]=]
    [=[void  _PEXT5(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::expandRgba5551ToRgba8888(
            cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PEXT5")

_droids2_replace_mmi_rgba_helper(
    _droids2_mmi_source
    [=[void  _PPAC5(int n)]=]
    [=[void  _PPAC5(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::packRgba8888ToRgba5551(
            cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PPAC5")

string(REPLACE
    [=[// DROIDSX2_MMI_HILO_FORMAT_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_HILO_FORMAT_MIGRATION_V1
// DROIDSX2_MMI_RGBA5551_CONVERSION_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI RGBA5551 conversion migration V1 applied.")
