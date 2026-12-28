if(NOT DEFINED DROIDS2_MMI_PACKED_HALFWORD_PATCH OR
   NOT EXISTS "${DROIDS2_MMI_PACKED_HALFWORD_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_PACKED_HALFWORD_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_packed_halfword_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1
void PMADDH() {
    old_pmaddh();
}
void PMSUBH() {
    old_pmsubh();
}
void PMULTH() {
    old_pmulth();
}
void PHMADH() {
    old_phmadh();
}
void PHMSBH() {
    old_phmsbh();
}
void PDIVBW() {
    old_pdivbw();
}
]=])

include("${DROIDS2_MMI_PACKED_HALFWORD_PATCH}")
file(READ "${_native_file}" _after_first)

foreach(_required IN ITEMS
    "DROIDSX2_MMI_PACKED_HALFWORD_ARITHMETIC_MIGRATION_V1"
    "DROIDSX2_MMI_PMADDH_MIGRATION_V1"
    "EeMmiAlu::addPackedHalfwordProducts"
    "EeMmiAlu::subtractPackedHalfwordProducts"
    "EeMmiAlu::multiplyPackedHalfwords"
    "EeMmiAlu::pairedHalfwordMultiply"
    "EeMmiAlu::dividePackedWordsByHalfword"
    "void PMADDH()"
    "void PMSUBH()"
    "void PMULTH()"
    "void PHMADH()"
    "void PHMSBH()"
    "void PDIVBW()"
    "Rs = cpuRegs.GPR.r[_Rs_]"
    "Rt = cpuRegs.GPR.r[_Rt_]"
    "cpuRegs.LO.UL[lane] = result.lo[lane]"
    "cpuRegs.HI.UL[lane] = result.hi[lane]")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "Packed-halfword MMI patch did not produce: ${_required}")
    endif()
endforeach()

function(_droidsx2_assert_snapshot SOURCE HANDLER)
    string(FIND "${SOURCE}" "${HANDLER}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Packed-halfword handler missing: ${HANDLER}")
    endif()
    string(SUBSTRING "${SOURCE}" ${_start} -1 _tail)
    string(FIND "${_tail}" "\n}" _end)
    if(_end EQUAL -1)
        message(FATAL_ERROR "Packed-halfword handler end missing: ${HANDLER}")
    endif()
    string(SUBSTRING "${_tail}" 0 ${_end} _body)
    string(FIND "${_body}" "Rs = cpuRegs.GPR.r[_Rs_]" _rs)
    string(FIND "${_body}" "Rt = cpuRegs.GPR.r[_Rt_]" _rt)
    string(FIND "${_body}" "EeMmiAlu::" _alu)
    if(_rs LESS 0 OR _rt LESS 0 OR _alu LESS 0 OR
       _rs GREATER_EQUAL _alu OR _rt GREATER_EQUAL _alu)
        message(FATAL_ERROR "${HANDLER} must snapshot both input GPRs before ALU execution.")
    endif()
endfunction()

foreach(_handler IN ITEMS PMADDH PMSUBH PMULTH PHMADH PHMSBH PDIVBW)
    _droidsx2_assert_snapshot("${_after_first}" "void ${_handler}()")
endforeach()

include("${DROIDS2_MMI_PACKED_HALFWORD_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "Packed-halfword MMI patch is not idempotent.")
endif()



# Existing Android build trees may already contain the V1 handler rewrites.
# The patch must add PMADDH without trying to replace those already-rewritten
# function bodies again.
set(_legacy_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_packed_halfword_patch_legacy_fixture")
set(DROIDS2_ARMSX2_ROOT "${_legacy_root}/upstream")
set(_legacy_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_legacy_native_file "${_legacy_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_legacy_native_dir}")
file(WRITE "${_legacy_native_file}" [=[// DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1
// DROIDSX2_MMI_PACKED_HALFWORD_ARITHMETIC_MIGRATION_V1
void PMADDH() {
    old_pmaddh();
}
]=])
include("${DROIDS2_MMI_PACKED_HALFWORD_PATCH}")
file(READ "${_legacy_native_file}" _legacy_after)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_PMADDH_MIGRATION_V1"
    "EeMmiAlu::addPackedHalfwordProducts"
    "void PMADDH()")
    string(FIND "${_legacy_after}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "Legacy MMI patch upgrade did not produce: ${_required}")
    endif()
endforeach()

message(STATUS "Droidsx2 packed-halfword MMI patch test passed.")
