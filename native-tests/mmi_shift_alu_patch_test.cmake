if(NOT DEFINED DROIDS2_MMI_SHIFT_PATCH OR NOT EXISTS "${DROIDS2_MMI_SHIFT_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_SHIFT_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_shift_alu_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[void _PSLLH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] = cpuRegs.GPR.r[_Rt_].US[n] << ( _Sa_ & 0xf );
}
static __fi void _PSRLH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] = cpuRegs.GPR.r[_Rt_].US[n] >> ( _Sa_ & 0xf );
}
static __fi void _PSRAH(int n)
{
    cpuRegs.GPR.r[_Rd_].US[n] = cpuRegs.GPR.r[_Rt_].SS[n] >> ( _Sa_ & 0xf );
}
static __fi void _PSLLW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] = cpuRegs.GPR.r[_Rt_].UL[n] << _Sa_;
}
static __fi void _PSRLW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] = cpuRegs.GPR.r[_Rt_].UL[n] >> _Sa_;
}
static __fi void _PSRAW(int n)
{
    cpuRegs.GPR.r[_Rd_].UL[n] = cpuRegs.GPR.r[_Rt_].SL[n] >> _Sa_;
}
]=])

include("${DROIDS2_MMI_SHIFT_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_SHIFT_ALU_MIGRATION_V1"
    "EeMmiAlu::shiftLeftHalfword"
    "EeMmiAlu::shiftRightLogicalHalfword"
    "EeMmiAlu::shiftRightArithmeticHalfword"
    "EeMmiAlu::shiftLeftWord"
    "EeMmiAlu::shiftRightLogicalWord"
    "EeMmiAlu::shiftRightArithmeticWord")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI shift patch did not produce: ${_required}")
    endif()
endforeach()

string(FIND "${_after_first}" "cpuRegs.GPR.r[_Rt_].SS[n] >>" _old_arithmetic_shift)
if(NOT _old_arithmetic_shift EQUAL -1)
    message(FATAL_ERROR "MMI arithmetic shift still uses the upstream signed helper.")
endif()

include("${DROIDS2_MMI_SHIFT_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI shift patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI shift patch test passed.")
