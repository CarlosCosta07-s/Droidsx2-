# Route PCEQW and PCEQH lane comparisons through the Droidsx2 MMI ALU.
# Opcode dispatch and 128-bit GPR storage remain owned by the upstream runtime.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI equality migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1" _droids2_byte_marker)
if(_droids2_byte_marker EQUAL -1)
    message(FATAL_ERROR
        "Droidsx2 MMI equality migration requires the byte-lane ALU patch first.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_EQUALITY_ALU_MIGRATION_V1" _droids2_equality_marker)
if(NOT _droids2_equality_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI equality ALU migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_equality_helper SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI equality migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI equality migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_equality_helper(
    _droids2_mmi_source
    [=[static __fi void _PCEQW(int n)]=]
    [=[static __fi void _PCEQW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::equalWordMask(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PCEQW")

_droids2_replace_mmi_equality_helper(
    _droids2_mmi_source
    [=[static __fi void  _PCEQH( u8 n )]=]
    [=[static __fi void  _PCEQH( u8 n )
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::equalHalfwordMask(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PCEQH")

string(REPLACE
    [=[// DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1
// DROIDSX2_MMI_EQUALITY_ALU_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI equality ALU migration V1 applied.")
