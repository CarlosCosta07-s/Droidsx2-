set(_patch_root "${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp")
set(_patch_names
    droids2_patch_upstream_mmi_halfword_interleave.cmake
    droids2_patch_upstream_mmi_hilo_format.cmake
    droids2_patch_upstream_mmi_hilo_transfer.cmake
    droids2_patch_upstream_mmi_lane_extract.cmake
    droids2_patch_upstream_mmi_packed_word_arithmetic.cmake
    droids2_patch_upstream_mmi_packed_halfword_arithmetic.cmake
    droids2_patch_upstream_mmi_qfsrv.cmake
    droids2_patch_upstream_mmi_qword_copy.cmake
    droids2_patch_upstream_mmi_rgba5551.cmake
)

foreach(_patch_name IN LISTS _patch_names)
    set(_patch_file "${_patch_root}/${_patch_name}")
    if(NOT EXISTS "${_patch_file}")
        message(FATAL_ERROR "Required MMI patch script is missing: ${_patch_name}")
    endif()

    file(READ "${_patch_file}" _patch_source)
    string(FIND "${_patch_source}"
        "\"\${_droids2_mmi_source}\" _droids2_mmi_source)"
        _malformed_replace_argument)
    if(NOT _malformed_replace_argument EQUAL -1)
        message(FATAL_ERROR
            "${_patch_name} has an extra output-variable argument in string(REPLACE).")
    endif()
endforeach()

message(STATUS "MMI patch-script string(REPLACE) argument audit passed.")
