# Migrate the byte-lane MMI helpers after the word/halfword lane migration.
# This patch is deliberately separate so CMake reconfiguration can apply it
# without trying to repeat the already-applied V1 replacements.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI byte ALU migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_LANE_ALU_MIGRATION_V1" _droids2_lane_marker)
if(_droids2_lane_marker EQUAL -1)
    message(FATAL_ERROR
        "Droidsx2 MMI byte ALU migration requires the word/halfword lane patch first.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1" _droids2_byte_marker)
if(NOT _droids2_byte_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI byte ALU migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_byte_helper SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI byte ALU migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR
            "Droidsx2 MMI byte ALU migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[static __fi void _PADDB(int n)]=]
    [=[static __fi void _PADDB(int n)
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::addByte(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n]);
}]=]
    "_PADDB")
_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[static __fi void _PSUBB(int n)]=]
    [=[static __fi void _PSUBB(int n)
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractByte(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n]);
}]=]
    "_PSUBB")
_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[static __fi void _PCGTB(int n)]=]
    [=[static __fi void _PCGTB(int n)
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::greaterThanSignedByte(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n])
            ? 0xFFU : 0U;
}]=]
    "_PCGTB")
_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[__fi void  _PCEQB(int n)]=]
    [=[__fi void  _PCEQB(int n)
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::equalByteMask(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n]);
}]=]
    "_PCEQB")
_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[__fi void  _PADDSB(int n)]=]
    [=[__fi void  _PADDSB(int n)
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::addSaturatingSignedByte(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n]);
}]=]
    "_PADDSB")
_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[static __fi void _PSUBSB( u8 n )]=]
    [=[static __fi void _PSUBSB( u8 n )
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractSaturatingSignedByte(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n]);
}]=]
    "_PSUBSB")
_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[__fi void  _PADDUB(int n)]=]
    [=[__fi void  _PADDUB(int n)
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::addSaturatingUnsignedByte(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n]);
}]=]
    "_PADDUB")
_droids2_replace_mmi_byte_helper(
    _droids2_mmi_source
    [=[__fi void  _PSUBUB(int n)]=]
    [=[__fi void  _PSUBUB(int n)
{
    cpuRegs.GPR.r[_Rd_].UC[n] =
        droidsx2::core::ps2::EeMmiAlu::subtractSaturatingUnsignedByte(
            cpuRegs.GPR.r[_Rs_].UC[n], cpuRegs.GPR.r[_Rt_].UC[n]);
}]=]
    "_PSUBUB")

string(REPLACE
    [=[// DROIDSX2_MMI_LANE_ALU_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_LANE_ALU_MIGRATION_V1
// DROIDSX2_MMI_BYTE_ALU_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI byte ALU migration V1 applied.")
