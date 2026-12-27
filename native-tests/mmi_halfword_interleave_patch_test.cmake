if(NOT DEFINED DROIDS2_MMI_HALFWORD_INTERLEAVE_PATCH OR
   NOT EXISTS "${DROIDS2_MMI_HALFWORD_INTERLEAVE_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_HALFWORD_INTERLEAVE_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_halfword_interleave_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_RGBA5551_CONVERSION_MIGRATION_V1
void PINTH() {
    if (!_Rd_) return;
    GPR_reg Rs, Rt;
}
void PINTEH() {
    if (!_Rd_) return;
    GPR_reg Rs, Rt;
}
]=])

include("${DROIDS2_MMI_HALFWORD_INTERLEAVE_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_HALFWORD_INTERLEAVE_MIGRATION_V1"
    "EeMmiAlu::interleaveHalfwords128"
    "if (!_Rd_) return;"
    "Rs = cpuRegs.GPR.r[_Rs_]"
    "Rt = cpuRegs.GPR.r[_Rt_]"
    "Rs.UD[0], Rs.UD[1], Rt.UD[0], Rt.UD[1], 4U, 0U, 1U"
    "Rs.UD[0], Rs.UD[1], Rt.UD[0], Rt.UD[1], 0U, 0U, 2U"
    "cpuRegs.GPR.r[_Rd_].UD[0] = result.low"
    "cpuRegs.GPR.r[_Rd_].UD[1] = result.high")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI halfword interleave patch did not produce: ${_required}")
    endif()
endforeach()

include("${DROIDS2_MMI_HALFWORD_INTERLEAVE_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI halfword interleave patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI halfword interleave patch test passed.")
