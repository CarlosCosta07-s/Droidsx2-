if(NOT DEFINED DROIDS2_MMI_QFSRV_PATCH OR
   NOT EXISTS "${DROIDS2_MMI_QFSRV_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_QFSRV_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_qfsrv_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_HILO_TRANSFER_MIGRATION_V1
void QFSRV() {
    GPR_reg Rd;
    if (!_Rd_) return;
}
]=])

include("${DROIDS2_MMI_QFSRV_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_QFSRV_MIGRATION_V1"
    "EeMmiAlu::funnelShiftRight128"
    "GPR_reg Rs, Rt;"
    "if (!_Rd_) return;"
    "Rs = cpuRegs.GPR.r[_Rs_]"
    "Rt = cpuRegs.GPR.r[_Rt_]"
    "const std::uint32_t shiftBits = cpuRegs.sa << 3U"
    "cpuRegs.GPR.r[_Rd_].UD[0] = result.low"
    "cpuRegs.GPR.r[_Rd_].UD[1] = result.high")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI QFSRV patch did not produce: ${_required}")
    endif()
endforeach()

function(_droids2_assert_qfsrv_order SOURCE FIRST SECOND)
    string(FIND "${SOURCE}" "void QFSRV()" _start)
    string(SUBSTRING "${SOURCE}" ${_start} -1 _tail)
    string(FIND "${_tail}" "\n}" _end)
    string(SUBSTRING "${_tail}" 0 ${_end} _body)
    string(FIND "${_body}" "${FIRST}" _first_pos)
    string(FIND "${_body}" "${SECOND}" _second_pos)
    if(_first_pos LESS 0 OR _second_pos LESS 0 OR
       _first_pos GREATER_EQUAL _second_pos)
        message(FATAL_ERROR "QFSRV does not snapshot sources before destination writes.")
    endif()
endfunction()
_droids2_assert_qfsrv_order("${_after_first}"
    "Rt = cpuRegs.GPR.r[_Rt_]" "const auto result")
_droids2_assert_qfsrv_order("${_after_first}"
    "const std::uint32_t shiftBits" "const auto result")
_droids2_assert_qfsrv_order("${_after_first}"
    "const auto result" "cpuRegs.GPR.r[_Rd_].UD[0] = result.low")

include("${DROIDS2_MMI_QFSRV_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI QFSRV patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI QFSRV patch test passed.")
