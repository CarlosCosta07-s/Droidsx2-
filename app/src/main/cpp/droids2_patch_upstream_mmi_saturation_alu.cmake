# Migrate signed/unsigned saturation, equality masks and absolute-value helpers.
# This stage runs after the word/halfword basics and byte-lane migrations.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI saturation migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
foreach(_required_marker
    "DROIDSX2_MMI_LANE_ALU_MIGRATION_V1"
    "DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1")
    string(FIND "${_droids2_mmi_source}" "${_required_marker}" _marker_position)
    if(_marker_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI saturation migration requires prior MMI lane and byte stages.")
    endif()
endforeach()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_SATURATION_ALU_MIGRATION_V1" _droids2_saturation_marker)
if(NOT _droids2_saturation_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI saturation migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_saturation_helper SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI saturation migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI saturation migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[__fi void  _PADDSH(int n)]=]
    [=[__fi void  _PADDSH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::addSaturatingSignedHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PADDSH")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[__fi void  _PSUBSH(int n)]=]
    [=[__fi void  _PSUBSH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractSaturatingSignedHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PSUBSH")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[__fi void  _PADDUH(int n)]=]
    [=[__fi void  _PADDUH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::addSaturatingUnsignedHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PADDUH")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[__fi void  _PSUBUH(int n)]=]
    [=[__fi void  _PSUBUH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractSaturatingUnsignedHalfword(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PSUBUH")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[__fi void  _PADDUW(int n)]=]
    [=[__fi void  _PADDUW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::addSaturatingUnsignedWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PADDUW")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[__fi void  _PSUBUW(int n)]=]
    [=[__fi void  _PSUBUW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractSaturatingUnsignedWord(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PSUBUW")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[static __fi void  _PCEQH( u8 n )]=]
    [=[static __fi void  _PCEQH( u8 n )
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::equalHalfwordMask(
            cpuRegs.GPR.r[_Rs_].US[n], cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PCEQH")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[static __fi void _PCEQW(int n)]=]
    [=[static __fi void _PCEQW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::equalWordMask(
            cpuRegs.GPR.r[_Rs_].UL[n], cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PCEQW")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[static __fi void _PABSH(int n)]=]
    [=[static __fi void _PABSH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] =
        droidsx2::core::ps2::EeMmiAlu::absoluteSaturatingHalfword(
            cpuRegs.GPR.r[_Rt_].US[n]);
}]=]
    "_PABSH")
_droids2_replace_mmi_saturation_helper(
    _droids2_mmi_source
    [=[static __fi void _PABSW(int n)]=]
    [=[static __fi void _PABSW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] =
        droidsx2::core::ps2::EeMmiAlu::absoluteSaturatingWord(
            cpuRegs.GPR.r[_Rt_].UL[n]);
}]=]
    "_PABSW")

string(REPLACE
    [=[// DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1
// DROIDSX2_MMI_SATURATION_ALU_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI saturation migration V1 applied.")
