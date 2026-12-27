if(NOT DEFINED DROIDS2_MMI_RGBA5551_PATCH OR NOT EXISTS "${DROIDS2_MMI_RGBA5551_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_RGBA5551_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_rgba5551_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_HILO_FORMAT_MIGRATION_V1
void  _PEXT5(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] = 0U;
}
void  _PPAC5(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] = 0U;
}
]=])

include("${DROIDS2_MMI_RGBA5551_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_RGBA5551_CONVERSION_MIGRATION_V1"
    "EeMmiAlu::expandRgba5551ToRgba8888"
    "EeMmiAlu::packRgba8888ToRgba5551"
    "cpuRegs.GPR.r[_Rt_].UL[n]"
    "cpuRegs.GPR.r[_Rd_].UL[n]")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI RGBA5551 patch did not produce: ${_required}")
    endif()
endforeach()

include("${DROIDS2_MMI_RGBA5551_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI RGBA5551 patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI RGBA5551 patch test passed.")
