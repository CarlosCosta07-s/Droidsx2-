if(NOT DEFINED DROIDS2_MMI_VARIABLE_SHIFT_PATCH OR NOT EXISTS "${DROIDS2_MMI_VARIABLE_SHIFT_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_VARIABLE_SHIFT_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_variable_shift_alu_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[void PSLLVW() {
    if (!_Rd_) return;
    cpuRegs.GPR.r[_Rd_].SD[0] = (s64)(s32)(cpuRegs.GPR.r[_Rt_].UL[0] <<
        (cpuRegs.GPR.r[_Rs_].UL[0] & 0x1F));
    cpuRegs.GPR.r[_Rd_].SD[1] = (s64)(s32)(cpuRegs.GPR.r[_Rt_].UL[2] <<
        (cpuRegs.GPR.r[_Rs_].UL[2] & 0x1F));
}
void PSRLVW() {
    if (!_Rd_) return;
    cpuRegs.GPR.r[_Rd_].SD[0] = (s64)(s32)(cpuRegs.GPR.r[_Rt_].UL[0] >>
        (cpuRegs.GPR.r[_Rs_].UL[0] & 0x1F));
    cpuRegs.GPR.r[_Rd_].SD[1] = (s64)(s32)(cpuRegs.GPR.r[_Rt_].UL[2] >>
        (cpuRegs.GPR.r[_Rs_].UL[2] & 0x1F));
}
void PSRAVW() {
    if (!_Rd_) return;
    cpuRegs.GPR.r[_Rd_].SD[0] = (s64)(cpuRegs.GPR.r[_Rt_].SL[0] >>
        (cpuRegs.GPR.r[_Rs_].UL[0] & 0x1F));
    cpuRegs.GPR.r[_Rd_].SD[1] = (s64)(cpuRegs.GPR.r[_Rt_].SL[2] >>
        (cpuRegs.GPR.r[_Rs_].UL[2] & 0x1F));
}
]=])

include("${DROIDS2_MMI_VARIABLE_SHIFT_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_VARIABLE_SHIFT_ALU_MIGRATION_V1"
    "EeMmiAlu::shiftLeftVariableWord"
    "EeMmiAlu::shiftRightLogicalVariableWord"
    "EeMmiAlu::shiftRightArithmeticVariableWord"
    "cpuRegs.GPR.r[_Rs_].UL[2]"
    "cpuRegs.GPR.r[_Rt_].UL[2]")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI variable-shift patch did not produce: ${_required}")
    endif()
endforeach()

string(FIND "${_after_first}" "cpuRegs.GPR.r[_Rt_].SL[2] >>" _old_signed_lane_shift)
if(NOT _old_signed_lane_shift EQUAL -1)
    message(FATAL_ERROR "MMI variable arithmetic shift still uses the signed upstream lane.")
endif()

include("${DROIDS2_MMI_VARIABLE_SHIFT_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI variable-shift patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI variable-shift patch test passed.")
