# Route signed packed minimum instructions through the Droidsx2-owned MMI ALU.
# The upstream opcode dispatch and 128-bit GPR storage remain unchanged.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI minimum migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_SATURATION_ALU_MIGRATION_V1" _droids2_saturation_marker)
if(_droids2_saturation_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI minimum migration requires the saturation stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_MIN_ALU_MIGRATION_V1" _droids2_min_marker)
if(NOT _droids2_min_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI signed-minimum migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_min_helper SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI minimum migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI minimum migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_min_helper(
    _droids2_mmi_source
    [=[static __fi void _PMINW( u8 n )]=]
    [=[static __fi void _PMINW( u8 n )
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::minSignedWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PMINW")

_droids2_replace_mmi_min_helper(
    _droids2_mmi_source
    [=[static __fi void  _PMINH( u8 n )]=]
    [=[static __fi void  _PMINH( u8 n )
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::minSignedHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PMINH")

string(REPLACE
    [=[// DROIDSX2_MMI_SATURATION_ALU_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_SATURATION_ALU_MIGRATION_V1
// DROIDSX2_MMI_MIN_ALU_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI signed-minimum migration V1 applied.")
