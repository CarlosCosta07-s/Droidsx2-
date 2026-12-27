if(NOT DEFINED DROIDS2_MMI_LANE_EXTRACT_PATCH OR NOT EXISTS "${DROIDS2_MMI_LANE_EXTRACT_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_LANE_EXTRACT_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_lane_extract_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_PERMUTATION_ALU_MIGRATION_V1
void PEXTLW() {
    if (!_Rd_) return;
}
void PEXTUW() {
    if (!_Rd_) return;
}
void PPACW() {
    if (!_Rd_) return;
}
void PEXTLH() {
    if (!_Rd_) return;
}
void PEXTUH() {
    if (!_Rd_) return;
}
void PPACH() {
    if (!_Rd_) return;
}
void PEXTLB() {
    if (!_Rd_) return;
}
void PEXTUB() {
    if (!_Rd_) return;
}
void PPACB() {
    if (!_Rd_) return;
}
]=])

include("${DROIDS2_MMI_LANE_EXTRACT_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_LANE_EXTRACT_MIGRATION_V1"
    "EeMmiAlu::interleaveLowWords128"
    "EeMmiAlu::interleaveHighWords128"
    "EeMmiAlu::packEvenWords128"
    "EeMmiAlu::interleaveLowHalfwords128"
    "EeMmiAlu::interleaveHighHalfwords128"
    "EeMmiAlu::packEvenHalfwords128"
    "EeMmiAlu::interleaveLowBytes128"
    "EeMmiAlu::interleaveHighBytes128"
    "EeMmiAlu::packEvenBytes128"
    "cpuRegs.GPR.r[_Rs_].UD[1]"
    "cpuRegs.GPR.r[_Rt_].UD[1]"
    "const auto result"
    "result.low"
    "result.high")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI lane-extract patch did not produce: ${_required}")
    endif()
endforeach()

include("${DROIDS2_MMI_LANE_EXTRACT_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI lane-extract patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI lane-extract patch test passed.")
