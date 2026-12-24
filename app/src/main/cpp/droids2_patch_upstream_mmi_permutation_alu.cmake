# Route five MMI lane rearrangement instructions through the Droidsx2 ALU.
# Each handler snapshots the source before writing so Rd == Rt stays safe.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 MMI permutation migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_HALFW_SHUFFLE_MIGRATION_V1" _droids2_shuffle_marker)
if(_droids2_shuffle_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 MMI permutation migration requires the halfword shuffle stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PERMUTATION_ALU_MIGRATION_V1" _droids2_permutation_marker)
if(NOT _droids2_permutation_marker EQUAL -1)
    message(STATUS "Droidsx2 MMI permutation migration V1 already applied.")
    return()
endif()

function(_droids2_replace_mmi_permutation SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI permutation migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 MMI permutation migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_replace_mmi_permutation(
    _droids2_mmi_source
    [=[void PREVH () {]=]
    [=[void PREVH () {
    if (!_Rd_) return;
    const auto source = droidsx2::core::ps2::EeMmiAlu::reverseHalfwords128(
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = source.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = source.high;
}]=]
    "PREVH")

_droids2_replace_mmi_permutation(
    _droids2_mmi_source
    [=[void PCPYH() {]=]
    [=[void PCPYH() {
    if (!_Rd_) return;
    const auto source = droidsx2::core::ps2::EeMmiAlu::repeatFirstHalfword128(
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = source.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = source.high;
}]=]
    "PCPYH")

_droids2_replace_mmi_permutation(
    _droids2_mmi_source
    [=[void PEXCW() {]=]
    [=[void PEXCW() {
    if (!_Rd_) return;
    const auto source = droidsx2::core::ps2::EeMmiAlu::exchangeMiddleWords128(
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = source.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = source.high;
}]=]
    "PEXCW")

_droids2_replace_mmi_permutation(
    _droids2_mmi_source
    [=[void PEXEW() {]=]
    [=[void PEXEW() {
    if (!_Rd_) return;
    const auto source = droidsx2::core::ps2::EeMmiAlu::exchangeOuterWords128(
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = source.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = source.high;
}]=]
    "PEXEW")

_droids2_replace_mmi_permutation(
    _droids2_mmi_source
    [=[void PROT3W() {]=]
    [=[void PROT3W() {
    if (!_Rd_) return;
    const auto source = droidsx2::core::ps2::EeMmiAlu::rotateThreeWords128(
        cpuRegs.GPR.r[_Rt_].UD[0], cpuRegs.GPR.r[_Rt_].UD[1]);
    cpuRegs.GPR.r[_Rd_].UD[0] = source.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = source.high;
}]=]
    "PROT3W")

string(REPLACE
    [=[// DROIDSX2_MMI_HALFW_SHUFFLE_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_HALFW_SHUFFLE_MIGRATION_V1
// DROIDSX2_MMI_PERMUTATION_ALU_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 MMI permutation migration V1 applied.")
