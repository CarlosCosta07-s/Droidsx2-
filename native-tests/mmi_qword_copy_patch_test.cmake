if(NOT DEFINED DROIDS2_MMI_QWORD_COPY_PATCH OR
   NOT EXISTS "${DROIDS2_MMI_QWORD_COPY_PATCH}")
    message(FATAL_ERROR "DROIDS2_MMI_QWORD_COPY_PATCH must point to the source patch.")
endif()

set(_fixture_root "${CMAKE_CURRENT_BINARY_DIR}/mmi_qword_copy_patch_fixture")
set(DROIDS2_ARMSX2_ROOT "${_fixture_root}/upstream")
set(_native_dir "${DROIDS2_ARMSX2_ROOT}/pcsx2")
set(_native_file "${_native_dir}/MMI.cpp")
file(MAKE_DIRECTORY "${_native_dir}")

file(WRITE "${_native_file}" [=[// DROIDSX2_MMI_HALFWORD_INTERLEAVE_MIGRATION_V1
void PCPYLD() {
    if (!_Rd_) return;
    GPR_reg Rs, Rt;
}
void PCPYUD() {
    if (!_Rd_) return;
    GPR_reg Rs, Rt;
}
]=])

include("${DROIDS2_MMI_QWORD_COPY_PATCH}")
file(READ "${_native_file}" _after_first)
foreach(_required IN ITEMS
    "DROIDSX2_MMI_QWORD_COPY_MIGRATION_V1"
    "EeMmiAlu::copyLowQwords128"
    "EeMmiAlu::copyHighQwords128"
    "if (!_Rd_) return;"
    "Rs = cpuRegs.GPR.r[_Rs_]"
    "Rt = cpuRegs.GPR.r[_Rt_]"
    "Rs.UD[0], Rt.UD[0]"
    "Rs.UD[1], Rt.UD[1]"
    "cpuRegs.GPR.r[_Rd_].UD[0] = result.low"
    "cpuRegs.GPR.r[_Rd_].UD[1] = result.high")
    string(FIND "${_after_first}" "${_required}" _found)
    if(_found EQUAL -1)
        message(FATAL_ERROR "MMI qword copy patch did not produce: ${_required}")
    endif()
endforeach()

foreach(_handler IN ITEMS PCPYLD PCPYUD)
    string(FIND "${_after_first}" "void ${_handler}()" _handler_start)
    string(SUBSTRING "${_after_first}" ${_handler_start} -1 _handler_tail)
    string(FIND "${_handler_tail}" "\n}" _handler_end)
    string(SUBSTRING "${_handler_tail}" 0 ${_handler_end} _handler_body)

    string(FIND "${_handler_body}" "Rs = cpuRegs.GPR.r[_Rs_]" _rs_pos)
    string(FIND "${_handler_body}" "Rt = cpuRegs.GPR.r[_Rt_]" _rt_pos)
    string(FIND "${_handler_body}" "const auto result" _result_pos)
    string(FIND "${_handler_body}" "cpuRegs.GPR.r[_Rd_].UD[0] = result.low" _low_pos)
    string(FIND "${_handler_body}" "cpuRegs.GPR.r[_Rd_].UD[1] = result.high" _high_pos)

    if(_rs_pos LESS 0 OR _rt_pos LESS 0 OR _result_pos LESS 0 OR
       _low_pos LESS 0 OR _high_pos LESS 0 OR
       NOT _rs_pos LESS _result_pos OR NOT _rt_pos LESS _result_pos OR
       NOT _result_pos LESS _low_pos OR NOT _low_pos LESS _high_pos)
        message(FATAL_ERROR "${_handler} does not snapshot both sources before writing the destination.")
    endif()
endforeach()

include("${DROIDS2_MMI_QWORD_COPY_PATCH}")
file(READ "${_native_file}" _after_second)
if(NOT _after_first STREQUAL _after_second)
    message(FATAL_ERROR "MMI qword copy patch is not idempotent.")
endif()

message(STATUS "Droidsx2 MMI qword copy patch test passed.")
