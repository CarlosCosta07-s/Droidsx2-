cmake_minimum_required(VERSION 3.22)
project(droidsx2_native_tests LANGUAGES CXX)

include(CTest)
add_subdirectory(../app/src/main/cpp/core droids2-original)

add_executable(droidsx2_ps2_system_tests ps2_system_tests.cpp)
target_link_libraries(droidsx2_ps2_system_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ps2_system_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ps2_system_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ps2_system_tests COMMAND droidsx2_ps2_system_tests)

add_executable(droidsx2_ee_interrupt_tests ee_interrupt_tests.cpp)
target_link_libraries(droidsx2_ee_interrupt_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_interrupt_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_interrupt_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_interrupt_tests COMMAND droidsx2_ee_interrupt_tests)

add_executable(droidsx2_iop_interpreter_tests iop_interpreter_tests.cpp)
target_link_libraries(droidsx2_iop_interpreter_tests PRIVATE droids2-original)
target_compile_features(droidsx2_iop_interpreter_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_iop_interpreter_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_iop_interpreter_tests COMMAND droidsx2_iop_interpreter_tests)

add_executable(droidsx2_iop_sif_dma_tests iop_sif_dma_tests.cpp)
target_link_libraries(droidsx2_iop_sif_dma_tests PRIVATE droids2-original)
target_compile_features(droidsx2_iop_sif_dma_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_iop_sif_dma_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_iop_sif_dma_tests COMMAND droidsx2_iop_sif_dma_tests)

add_executable(droidsx2_iop_memory_tests iop_memory_tests.cpp)
target_link_libraries(droidsx2_iop_memory_tests PRIVATE droids2-original)
target_compile_features(droidsx2_iop_memory_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_iop_memory_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_iop_memory_tests COMMAND droidsx2_iop_memory_tests)

add_executable(droidsx2_ee_memory_tests ee_memory_tests.cpp)
target_link_libraries(droidsx2_ee_memory_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_memory_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_memory_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_memory_tests COMMAND droidsx2_ee_memory_tests)

add_executable(droidsx2_ee_cop0_tests ee_cop0_tests.cpp)
target_link_libraries(droidsx2_ee_cop0_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_cop0_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_cop0_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_cop0_tests COMMAND droidsx2_ee_cop0_tests)

add_executable(droidsx2_ee_tlb_mapping_tests ee_tlb_mapping_tests.cpp)
target_link_libraries(droidsx2_ee_tlb_mapping_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_tlb_mapping_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_tlb_mapping_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_tlb_mapping_tests COMMAND droidsx2_ee_tlb_mapping_tests)

add_executable(droidsx2_ee_memory_bus_tests ee_memory_bus_tests.cpp)
target_link_libraries(droidsx2_ee_memory_bus_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_memory_bus_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_memory_bus_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_memory_bus_tests COMMAND droidsx2_ee_memory_bus_tests)

add_executable(droidsx2_ee_interpreter_tests
    ee_interpreter_tests.cpp
)
target_link_libraries(droidsx2_ee_interpreter_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_interpreter_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_interpreter_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_interpreter_tests COMMAND droidsx2_ee_interpreter_tests)

add_executable(droidsx2_ee_block_profiler_tests ee_block_profiler_tests.cpp)
target_link_libraries(droidsx2_ee_block_profiler_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_block_profiler_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_block_profiler_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_block_profiler_tests COMMAND droidsx2_ee_block_profiler_tests)

add_executable(droidsx2_ee_decoded_block_cache_tests ee_decoded_block_cache_tests.cpp)
target_link_libraries(droidsx2_ee_decoded_block_cache_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_decoded_block_cache_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_decoded_block_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_decoded_block_cache_tests COMMAND droidsx2_ee_decoded_block_cache_tests)

add_executable(droidsx2_ee_arm64_block_compiler_tests ee_arm64_block_compiler_tests.cpp)
target_link_libraries(droidsx2_ee_arm64_block_compiler_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_arm64_block_compiler_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_arm64_block_compiler_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_arm64_block_compiler_tests COMMAND droidsx2_ee_arm64_block_compiler_tests)

add_executable(droidsx2_ee_arm64_executable_cache_tests ee_arm64_executable_cache_tests.cpp)
target_link_libraries(droidsx2_ee_arm64_executable_cache_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_arm64_executable_cache_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_arm64_executable_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_arm64_executable_cache_tests COMMAND droidsx2_ee_arm64_executable_cache_tests)

add_executable(droidsx2_gif_unit_tests gif_unit_tests.cpp)
target_link_libraries(droidsx2_gif_unit_tests PRIVATE droids2-original)
target_compile_features(droidsx2_gif_unit_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_gif_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_gif_unit_tests COMMAND droidsx2_gif_unit_tests)

add_executable(droidsx2_hardware_data_tests hardware_data_tests.cpp)
target_link_libraries(droidsx2_hardware_data_tests PRIVATE droids2-original)
target_compile_features(droidsx2_hardware_data_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_hardware_data_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_hardware_data_tests COMMAND droidsx2_hardware_data_tests)

add_executable(droidsx2_gs_clut_control_tests gs_clut_control_tests.cpp)
target_link_libraries(droidsx2_gs_clut_control_tests PRIVATE droids2-original)
target_compile_features(droidsx2_gs_clut_control_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_gs_clut_control_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_gs_clut_control_tests COMMAND droidsx2_gs_clut_control_tests)

add_executable(droidsx2_gs_clut_tests gs_clut_tests.cpp)
target_link_libraries(droidsx2_gs_clut_tests PRIVATE droids2-original)
target_compile_features(droidsx2_gs_clut_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_gs_clut_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_gs_clut_tests COMMAND droidsx2_gs_clut_tests)

add_executable(droidsx2_gs_local_memory_tests gs_local_memory_tests.cpp)
target_link_libraries(droidsx2_gs_local_memory_tests PRIVATE droids2-original)
target_compile_features(droidsx2_gs_local_memory_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_gs_local_memory_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_gs_local_memory_tests COMMAND droidsx2_gs_local_memory_tests)

add_executable(droidsx2_ee_tlb_fastmem_cache_tests ee_tlb_fastmem_cache_tests.cpp)
target_link_libraries(droidsx2_ee_tlb_fastmem_cache_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_tlb_fastmem_cache_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_tlb_fastmem_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_tlb_fastmem_cache_tests COMMAND droidsx2_ee_tlb_fastmem_cache_tests)

add_executable(droidsx2_ee_integer_alu_tests ee_integer_alu_tests.cpp)
target_link_libraries(droidsx2_ee_integer_alu_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_integer_alu_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_integer_alu_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_integer_alu_tests COMMAND droidsx2_ee_integer_alu_tests)

add_executable(droidsx2_ee_mmi_alu_tests ee_mmi_alu_tests.cpp)
target_link_libraries(droidsx2_ee_mmi_alu_tests PRIVATE droids2-original)
target_compile_features(droidsx2_ee_mmi_alu_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_mmi_alu_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_mmi_alu_tests COMMAND droidsx2_ee_mmi_alu_tests)

add_test(
    NAME droidsx2_mmi_shift_alu_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_SHIFT_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_shift_alu.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_shift_alu_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_variable_shift_alu_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_VARIABLE_SHIFT_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_variable_shift_alu.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_variable_shift_alu_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_lane_extract_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_LANE_EXTRACT_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_lane_extract.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_lane_extract_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_hilo_format_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_HILO_FORMAT_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_hilo_format.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_hilo_format_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_rgba5551_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_RGBA5551_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_rgba5551.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_rgba5551_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_halfword_interleave_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_HALFWORD_INTERLEAVE_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_halfword_interleave.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_halfword_interleave_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_qword_copy_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_QWORD_COPY_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_qword_copy.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_qword_copy_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_hilo_transfer_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_HILO_TRANSFER_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_hilo_transfer.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_hilo_transfer_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_qfsrv_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_QFSRV_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_qfsrv.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_qfsrv_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_packed_word_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_PACKED_WORD_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_packed_word_arithmetic.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_packed_word_arithmetic_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_packed_halfword_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_PACKED_HALFWORD_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_packed_halfword_arithmetic.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_packed_halfword_arithmetic_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_arm64_vector_dispatch_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_MMI_ARM64_VECTOR_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_mmi_arm64_vector_dispatch.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_arm64_vector_dispatch_patch_test.cmake"
)

add_test(
    NAME droidsx2_mmi_patch_script_arguments_tests
    COMMAND ${CMAKE_COMMAND}
        -P "${CMAKE_CURRENT_LIST_DIR}/mmi_patch_script_arguments_test.cmake"
)

add_test(
    NAME droidsx2_game_ini_merge_patch_tests
    COMMAND ${CMAKE_COMMAND}
        "-DDROIDS2_GAME_INI_MERGE_PATCH=${CMAKE_CURRENT_LIST_DIR}/../app/src/main/cpp/droids2_patch_upstream_game_ini_merge.cmake"
        -P "${CMAKE_CURRENT_LIST_DIR}/game_ini_merge_patch_test.cmake"
)
