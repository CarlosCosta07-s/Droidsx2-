if(NOT DEFINED DROIDS2_MMI_HILO_TRANSFER_PATCH OR
   NOT EXISTS "${DROIDS2_MMI_HILO_TRANSFER_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_HILO_TRANSFER_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_hilo_transfer_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_QWORD_COPY_MIGRATION_V1
void PMFHI() {
    if (!_Rd_) return;
}
void PMFLO() {
    if (!_Rd_) return;
}
void PMTHI() {
}
void PMTLO() {
}
]=])

include("${DROIDS2_MMI_HILO_TRANSFER_PATCH}")
file(READ "${_native_file}" _after_first)

foreach(_required IN ITEMS
    "DROIDSX2_MMI_HILO_TRANSFER_MIGRATION_V1"
    "EeMmiAlu::transferHiToGpr128"
    "EeMmiAlu::transferLoToGpr128"
    "EeMmiAlu::transferGprToHi128"
    "EeMmiAlu::transferGprToLo128"
    "if (!_Rd_) return;"
    "const auto sourceLow = cpuRegs.HI.UD[0]"
    "const auto sourceHigh = cpuRegs.HI.UD[1]"
    "const auto sourceLow = cpuRegs.LO.UD[0]"
    "const auto sourceHigh = cpuRegs.LO.UD[1]"
    "GPR_reg Rs;"
    "Rs = cpuRegs.GPR.r[_Rs_]"
    "cpuRegs.HI.UD[0] = result.low"
    "cpuRegs.HI.UD[1] = result.high"
    "cpuRegs.LO.UD[0] = result.low"
    "cpuRegs.LO.UD[1] = result.high"
    "cpuRegs.GPR.r[_Rd_].UD[0] = result.low"
    "cpuRegs.GPR.r[_Rd_].UD[1] = result.high")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI HI/LO transfer patch did not produce: ${_required}")
    endif()
endforeach()

function(_droids2_assert_order SOURCE HANDLER FIRST SECOND)
    string(FIND "${SOURCE}" "void ${HANDLER}()" _handler_start)
    if(_handler_start EQUAL -1)
        message(FATAL_ERROR "${HANDLER} handler was not found after patching.")
    endif()
    string(SUBSTRING "${SOURCE}" ${_handler_start} -1 _handler_tail)
    string(FIND "${_handler_tail}" "\n}" _handler_end)
    if(_handler_end EQUAL -1)
        message(FATAL_ERROR "${HANDLER} handler end was not found.")
    endif()
    string(SUBSTRING "${_handler_tail}" 0 ${_handler_end} _handler_body)
    string(FIND "${_handler_body}" "${FIRST}" _first_pos)
    string(FIND "${_handler_body}" "${SECOND}" _second_pos)
    if(_first_pos LESS 0 OR _second_pos LESS 0)
        message(FATAL_ERROR "${HANDLER} is missing a required source or destination operation.")
    endif()
    if(_first_pos GREATER_EQUAL _second_pos)
        message(FATAL_ERROR "${HANDLER} does not preserve the required source-before-destination ordering.")
    endif()
endfunction()

_droids2_assert_order("${_after_first}" PMFHI
    "if (!_Rd_) return;" "const auto sourceLow")
_droids2_assert_order("${_after_first}" PMFLO
    "if (!_Rd_) return;" "const auto sourceLow")
_droids2_assert_order("${_after_first}" PMTHI
    "GPR_reg Rs;" "Rs = cpuRegs.GPR.r[_Rs_]")
_droids2_assert_order("${_after_first}" PMTHI
    "Rs = cpuRegs.GPR.r[_Rs_]" "const auto result")
_droids2_assert_order("${_after_first}" PMTLO
    "GPR_reg Rs;" "Rs = cpuRegs.GPR.r[_Rs_]")
_droids2_assert_order("${_after_first}" PMTLO
    "Rs = cpuRegs.GPR.r[_Rs_]" "const auto result")
_droids2_assert_order("${_after_first}" PMFHI
    "const auto sourceHigh" "cpuRegs.GPR.r[_Rd_].UD[0] = result.low")
_droids2_assert_order("${_after_first}" PMFLO
    "const auto sourceHigh" "cpuRegs.GPR.r[_Rd_].UD[0] = result.low")
_droids2_assert_order("${_after_first}" PMTHI
    "Rs = cpuRegs.GPR.r[_Rs_]" "cpuRegs.HI.UD[0] = result.low")
_droids2_assert_order("${_after_first}" PMTLO
    "Rs = cpuRegs.GPR.r[_Rs_]" "cpuRegs.LO.UD[0] = result.low")

include("${DROIDS2_MMI_HILO_TRANSFER_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI HI/LO transfer patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI HI/LO transfer patch test passed.")
