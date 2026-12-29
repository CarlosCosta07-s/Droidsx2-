if(NOT DEFINED DROIDS2_MMI_ARM64_VECTOR_PATCH OR
   NOT EXISTS "${DROIDS2_MMI_ARM64_VECTOR_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_ARM64_VECTOR_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_arm64_vector_dispatch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")
file(WRITE "${_native_file}" [=[#include "Common.h"
namespace MMI {
void PADDW() {
    old_scalar_handler();
}
void PSUBW() {
    old_scalar_handler();
}
void PCGTW() {
    old_scalar_handler();
}
void PMAXW() {
    old_scalar_handler();
}
void PADDH() {
    old_scalar_handler();
}
void PSUBH() {
    old_scalar_handler();
}
void PCGTH() {
    old_scalar_handler();
}
void PMAXH() {
    old_scalar_handler();
}
void PADDB() {
    old_scalar_handler();
}
void PSUBB() {
    old_scalar_handler();
}
void PCGTB() {
    old_scalar_handler();
}
void PADDSW() {
    old_scalar_handler();
}
void PSUBSW() {
    old_scalar_handler();
}
void PADDSH() {
    old_scalar_handler();
}
void PSUBSH() {
    old_scalar_handler();
}
void PADDSB() {
    old_scalar_handler();
}
void PSUBSB() {
    old_scalar_handler();
}
void PABSW() {
    old_scalar_handler();
}
void PCEQW() {
    old_scalar_handler();
}
void PMINW() {
    old_scalar_handler();
}
void PADSBH() {
    old_scalar_handler();
}
void PABSH() {
    old_scalar_handler();
}
void PCEQH() {
    old_scalar_handler();
}
void PMINH() {
    old_scalar_handler();
}
void PCEQB() {
    old_scalar_handler();
}
void PADDUW () {
    old_scalar_handler();
}
void PSUBUW() {
    old_scalar_handler();
}
void PADDUH() {
    old_scalar_handler();
}
void PSUBUH() {
    old_scalar_handler();
}
void PADDUB() {
    old_scalar_handler();
}
void PSUBUB() {
    old_scalar_handler();
}
void PAND() {
    old_scalar_handler();
}
void PXOR() {
    old_scalar_handler();
}
void PNOR () {
    old_scalar_handler();
}
void POR() {
    old_scalar_handler();
}
}

]=])

include("${DROIDS2_MMI_ARM64_VECTOR_PATCH}")
file(READ "${_native_file}" _after_first)

function(_assert_contains SOURCE NEEDLE LABEL)
    string(FIND "${SOURCE}" "${NEEDLE}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "ARM64 MMI vector patch is missing ${LABEL}: ${NEEDLE}")
    endif()
endfunction()

function(_assert_handler SOURCE HANDLER EXPECTED)
    string(FIND "${SOURCE}" "void ${HANDLER}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "ARM64 MMI vector handler not found: ${HANDLER}")
    endif()
    string(SUBSTRING "${SOURCE}" ${_start} -1 _tail)
    string(FIND "${_tail}" "\n}" _end)
    if(_end EQUAL -1)
        message(FATAL_ERROR "ARM64 MMI vector handler end not found: ${HANDLER}")
    endif()
    string(SUBSTRING "${_tail}" 0 ${_end} _body)
    string(FIND "${_body}" "${EXPECTED}" _expected)
    if(_expected EQUAL -1)
        message(FATAL_ERROR "ARM64 MMI vector handler ${HANDLER} lacks call ${EXPECTED}")
    endif()
endfunction()

foreach(_required IN ITEMS
    "DROIDSX2_MMI_ARM64_VECTOR_DISPATCH_V1"
    "droidsx2/core/ps2/ee_mmi_alu_arm64.hpp"
    "_DROIDSX2_MMI0_FAST"
    "_DROIDSX2_MMI1_FAST"
    "_DROIDSX2_MMI_LOGICAL_FAST"
    "EeMmiAluArm64::executeMmi0Packed"
    "EeMmiAluArm64::executeMmi1Packed"
    "EeMmiAluArm64::executeLogical"
    "EeMmiAluArm64::addUnsignedSaturatingWords"
    "GPR_reg rsSource, rtSource;"
    "rsSource = cpuRegs.GPR.r[_Rs_]"
    "cpuRegs.GPR.r[_Rd_].UD[0] = result.low"
    "cpuRegs.GPR.r[_Rd_].UD[1] = result.high")
    _assert_contains("${_after_first}" "${_required}" "${_required}")
endforeach()

_assert_handler("${_after_first}" "PADDW" "_DROIDSX2_MMI0_FAST(0U)")
_assert_handler("${_after_first}" "PSUBW" "_DROIDSX2_MMI0_FAST(1U)")
_assert_handler("${_after_first}" "PCGTW" "_DROIDSX2_MMI0_FAST(2U)")
_assert_handler("${_after_first}" "PMAXW" "_DROIDSX2_MMI0_FAST(3U)")
_assert_handler("${_after_first}" "PADDH" "_DROIDSX2_MMI0_FAST(4U)")
_assert_handler("${_after_first}" "PSUBH" "_DROIDSX2_MMI0_FAST(5U)")
_assert_handler("${_after_first}" "PCGTH" "_DROIDSX2_MMI0_FAST(6U)")
_assert_handler("${_after_first}" "PMAXH" "_DROIDSX2_MMI0_FAST(7U)")
_assert_handler("${_after_first}" "PADDB" "_DROIDSX2_MMI0_FAST(8U)")
_assert_handler("${_after_first}" "PSUBB" "_DROIDSX2_MMI0_FAST(9U)")
_assert_handler("${_after_first}" "PCGTB" "_DROIDSX2_MMI0_FAST(10U)")
_assert_handler("${_after_first}" "PADDSW" "_DROIDSX2_MMI0_FAST(16U)")
_assert_handler("${_after_first}" "PSUBSW" "_DROIDSX2_MMI0_FAST(17U)")
_assert_handler("${_after_first}" "PADDSH" "_DROIDSX2_MMI0_FAST(20U)")
_assert_handler("${_after_first}" "PSUBSH" "_DROIDSX2_MMI0_FAST(21U)")
_assert_handler("${_after_first}" "PADDSB" "_DROIDSX2_MMI0_FAST(24U)")
_assert_handler("${_after_first}" "PSUBSB" "_DROIDSX2_MMI0_FAST(25U)")
_assert_handler("${_after_first}" "PABSW" "_DROIDSX2_MMI1_FAST(1U)")
_assert_handler("${_after_first}" "PCEQW" "_DROIDSX2_MMI1_FAST(2U)")
_assert_handler("${_after_first}" "PMINW" "_DROIDSX2_MMI1_FAST(3U)")
_assert_handler("${_after_first}" "PADSBH" "_DROIDSX2_MMI1_FAST(4U)")
_assert_handler("${_after_first}" "PADSBH" "_PSUBH(0);")
_assert_handler("${_after_first}" "PADSBH" "_PADDH(4);")
_assert_handler("${_after_first}" "PABSH" "_DROIDSX2_MMI1_FAST(5U)")
_assert_handler("${_after_first}" "PCEQH" "_DROIDSX2_MMI1_FAST(6U)")
_assert_handler("${_after_first}" "PMINH" "_DROIDSX2_MMI1_FAST(7U)")
_assert_handler("${_after_first}" "PCEQB" "_DROIDSX2_MMI1_FAST(10U)")
_assert_handler("${_after_first}" "PADDUW" "_DROIDSX2_MMI1_FAST(16U)")
_assert_handler("${_after_first}" "PSUBUW" "_DROIDSX2_MMI1_FAST(17U)")
_assert_handler("${_after_first}" "PADDUH" "_DROIDSX2_MMI1_FAST(20U)")
_assert_handler("${_after_first}" "PSUBUH" "_DROIDSX2_MMI1_FAST(21U)")
_assert_handler("${_after_first}" "PADDUB" "_DROIDSX2_MMI1_FAST(24U)")
_assert_handler("${_after_first}" "PSUBUB" "_DROIDSX2_MMI1_FAST(25U)")
_assert_handler("${_after_first}" "PAND" "_DROIDSX2_MMI_LOGICAL_FAST(18U)")
_assert_handler("${_after_first}" "PXOR" "_DROIDSX2_MMI_LOGICAL_FAST(19U)")
_assert_handler("${_after_first}" "PNOR" "_DROIDSX2_MMI_LOGICAL_FAST(20U)")
_assert_handler("${_after_first}" "POR" "_DROIDSX2_MMI_LOGICAL_FAST(21U)")

_assert_handler("${_after_first}" "PADDW" "_PADDW(0);")
_assert_handler("${_after_first}" "PADDUW" "_PADDUW(0);")
_assert_handler("${_after_first}" "PAND" "cpuRegs.GPR.r[_Rd_].UD[0] =")

string(FIND "${_after_first}" "namespace MMI {" _namespace_pos)
string(FIND "${_after_first}" "static __fi bool _DROIDSX2_MMI0_FAST" _helper_pos)
string(FIND "${_after_first}" "GPR_reg rsSource, rtSource;" _rs_pos)
string(FIND "${_after_first}" "rsSource = cpuRegs.GPR.r[_Rs_]" _rs_load_pos)
string(FIND "${_after_first}" "rtSource = cpuRegs.GPR.r[_Rt_]" _rt_pos)
string(FIND "${_after_first}" "EeMmiAluArm64::executeMmi0Packed" _call_pos)
string(FIND "${_after_first}" "cpuRegs.GPR.r[_Rd_].UD[0] = result.low" _write_pos)
if(_namespace_pos LESS 0 OR _helper_pos LESS 0 OR _rs_pos LESS 0 OR _rs_load_pos LESS 0 OR _rt_pos LESS 0 OR _call_pos LESS 0 OR _write_pos LESS 0 OR
   NOT (_namespace_pos LESS _helper_pos AND _helper_pos LESS _rs_pos AND _rs_pos LESS _rs_load_pos AND _rs_load_pos LESS _rt_pos AND _rt_pos LESS _call_pos AND _call_pos LESS _write_pos))
    message(FATAL_ERROR "ARM64 MMI helpers must be inside namespace MMI and snapshot both sources before writing Rd.")
endif()

include("${DROIDS2_MMI_ARM64_VECTOR_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "ARM64 MMI vector dispatch patch is not idempotent.")
endif()
message(STATUS "Droidsx2 ARM64 MMI vector dispatch patch test passed.")
