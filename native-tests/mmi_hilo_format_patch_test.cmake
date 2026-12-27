if(NOT DEFINED DROIDS2_MMI_HILO_FORMAT_PATCH OR NOT EXISTS "${DROIDS2_MMI_HILO_FORMAT_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_HILO_FORMAT_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_hilo_format_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_LANE_EXTRACT_MIGRATION_V1
void PMFHL() {
    if (!_Rd_) return;
    switch (_Sa_) {
        case 0: break;
        case 1: break;
    }
}
void PMTHL() {
    if (_Sa_ != 0) return;
}
]=])

include("${DROIDS2_MMI_HILO_FORMAT_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_HILO_FORMAT_MIGRATION_V1"
    "EeMmiAlu::HiLoWords"
    "EeMmiAlu::formatHiLo(_Sa_, source)"
    "result.value.low"
    "result.value.high"
    "EeMmiAlu::distributePmthlWords"
    "writeback.lo0"
    "writeback.hi0"
    "writeback.lo2"
    "writeback.hi2"
    "cpuRegs.LO.UL[0]"
    "cpuRegs.HI.UL[2]")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI HI/LO format patch did not produce: ${_required}")
    endif()
endforeach()

include("${DROIDS2_MMI_HILO_FORMAT_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI HI/LO format patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI HI/LO format patch test passed.")
