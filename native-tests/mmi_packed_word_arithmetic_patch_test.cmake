if(NOT DEFINED DROIDS2_MMI_PACKED_WORD_PATCH OR
   NOT EXISTS "${DROIDS2_MMI_PACKED_WORD_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_PACKED_WORD_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_packed_word_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_QFSRV_MIGRATION_V1
static __fi void _PMADDW(int dd, int ss) {
    old_handler();
}
void PMADDW() {
    _PMADDW(0, 0);
    _PMADDW(1, 2);
}
__fi void  _PMSUBW(int dd, int ss) {
    old_handler();
}
void PMSUBW() {
    _PMSUBW(0, 0);
    _PMSUBW(1, 2);
}
__fi void  _PMULTW(int dd, int ss) {
    old_handler();
}
void PMULTW() {
    _PMULTW(0, 0);
    _PMULTW(1, 2);
}
__fi void  _PDIVW(int dd, int ss) {
    old_handler();
}
void PDIVW() {
    _PDIVW(0, 0);
    _PDIVW(1, 2);
}
static __fi void _PMADDUW(int dd, int ss) {
    old_handler();
}
void PMADDUW() {
    _PMADDUW(0, 0);
    _PMADDUW(1, 2);
}
__fi void  _PMULTUW(int dd, int ss) {
    old_handler();
}
void PMULTUW() {
    _PMULTUW(0, 0);
    _PMULTUW(1, 2);
}
__fi void  _PDIVUW(int dd, int ss) {
    old_handler();
}
void PDIVUW() {
    _PDIVUW(0, 0);
    _PDIVUW(1, 2);
}
]=])

include("${DROIDS2_MMI_PACKED_WORD_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1"
    "EeMmiAlu::multiplyAccumulateSignedWord"
    "EeMmiAlu::multiplySubtractSignedWord"
    "EeMmiAlu::multiplySignedWord"
    "EeMmiAlu::divideSignedWord"
    "EeMmiAlu::multiplyAccumulateUnsignedWord"
    "EeMmiAlu::multiplyUnsignedWord"
    "EeMmiAlu::divideUnsignedWord"
    "void PMADDW()"
    "void PMSUBW()"
    "void PMULTW()"
    "void PDIVW()"
    "void PMADDUW()"
    "void PMULTUW()"
    "void PDIVUW()")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "Packed-word MMI patch did not produce: ${_required}")
    endif()
endforeach()

function(_droidsx2_assert_order SOURCE HANDLER FIRST SECOND)
    string(FIND "${SOURCE}" "${HANDLER}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Packed-word MMI handler was not found: ${HANDLER}")
    endif()
    string(SUBSTRING "${SOURCE}" ${_start} -1 _tail)
    string(FIND "${_tail}" "\n}" _end)
    if(_end EQUAL -1)
        message(FATAL_ERROR "Packed-word MMI handler end was not found: ${HANDLER}")
    endif()
    string(SUBSTRING "${_tail}" 0 ${_end} _body)
    string(FIND "${_body}" "${FIRST}" _first_pos)
    string(FIND "${_body}" "${SECOND}" _second_pos)
    if(_first_pos LESS 0 OR _second_pos LESS 0 OR
       _first_pos GREATER_EQUAL _second_pos)
        message(FATAL_ERROR "${HANDLER} must snapshot inputs before calling its lane helper.")
    endif()
endfunction()

foreach(_handler IN ITEMS PMADDW PMSUBW PMULTW PDIVW PMADDUW PMULTUW PDIVUW)
    _droidsx2_assert_order("${_after_first}" "void ${_handler}()"
        "Rs = cpuRegs.GPR.r[_Rs_]" "_${_handler}(")
    _droidsx2_assert_order("${_after_first}" "void ${_handler}()"
        "Rt = cpuRegs.GPR.r[_Rt_]" "_${_handler}(")
endforeach()
_droidsx2_assert_order("${_after_first}" "void PMADDW()"
    "const std::uint32_t hi2" "_PMADDW(0, 0")
_droidsx2_assert_order("${_after_first}" "void PMSUBW()"
    "const std::uint32_t hi2" "_PMSUBW(0, 0")
_droidsx2_assert_order("${_after_first}" "void PMADDUW()"
    "const std::uint32_t hi2" "_PMADDUW(0, 0")

include("${DROIDS2_MMI_PACKED_WORD_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "Packed-word MMI patch is not idempotent.")
endif()

message(STATUS "Droidsx2 packed-word MMI patch test passed.")