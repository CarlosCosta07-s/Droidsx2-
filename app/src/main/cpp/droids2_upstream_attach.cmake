# This file is loaded by CMake after the upstream Android project() call.
# The upstream Android CMake project remains the top-level source tree so its
# relative 3rdparty paths, generated resources and toolchain modules resolve
# exactly as intended. Droidsx2 is attached only after the upstream targets
# have been declared.

get_property(DROIDS2_ATTACH_SCHEDULED GLOBAL PROPERTY DROIDS2_ATTACH_SCHEDULED)
if(NOT DROIDS2_ATTACH_SCHEDULED)
    set_property(GLOBAL PROPERTY DROIDS2_ATTACH_SCHEDULED TRUE)
    set(DROIDS2_CPP_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}")
    # Patch the pinned upstream CPU dispatch before its source target is declared.
    # The patch routes COP0 instructions to the Droidsx2 implementation while
    # binding directly to the existing CPU register/performance/cycle storage.
    get_filename_component(DROIDS2_ARMSX2_ROOT
        "${CMAKE_SOURCE_DIR}/../../../../../.." ABSOLUTE)
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_cop0.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_interrupts.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_timer.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_signed_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_signed32_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_unsigned32_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_comparison_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_shift_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_variable_shift_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_ee_hilo_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_hilo_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_lane_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_shift_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_variable_shift_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_byte_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_equality_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_saturation_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_min_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_plzcw.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_bitwise_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_halfword_shuffle.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_permutation_alu.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_lane_extract.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_hilo_format.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_rgba5551.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_halfword_interleave.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_qword_copy.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_hilo_transfer.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_qfsrv.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_packed_word_arithmetic.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_packed_halfword_arithmetic.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_mmi_arm64_vector_dispatch.cmake")
    include("${DROIDS2_CPP_SOURCE_DIR}/droids2_patch_upstream_game_ini_merge.cmake")

    # add_subdirectory() cannot run from CMake's deferred-call phase. Declare
    # the original Droidsx2 target now; it remains isolated from the APK link.
    add_subdirectory(
        "${DROIDS2_CPP_SOURCE_DIR}/core"
        "${CMAKE_BINARY_DIR}/droids2-original"
    )

    function(droids2_attach_unified_core)
        foreach(required_target PCSX2 PCSX2_FLAGS common imgui libzip::zip SDL3::SDL3 shaderc vixl adrenotools Zstd::Zstd libminiupnpc-static)
            if(NOT TARGET ${required_target})
                message(FATAL_ERROR "Droidsx2 integration: required upstream target '${required_target}' was not created.")
            endif()
        endforeach()

        # The only native library selected by Gradle and loaded by NativeBridge.
        # It contains the upstream Android VM host and, now, the Droidsx2-owned
        # partial core used only by an exclusive BIOS/instruction diagnostic path.
        # The upstream emucore target is not packaged as a second library.
        add_library(droids2-core SHARED
            "${ARMSX2_ROOT}/platforms/android/app/src/main/cpp/native-lib.cpp"
            "${ARMSX2_ROOT}/platforms/android/app/src/main/cpp/remote_play.cpp"
            "${ARMSX2_ROOT}/platforms/android/app/src/main/cpp/remote_play_upnp.cpp"
            "${DROIDS2_CPP_SOURCE_DIR}/droidsx2_jni.cpp"
            "${DROIDS2_CPP_SOURCE_DIR}/droidsx2_cop0_adapter.cpp"
        )

        # The active R5900 opcode handlers use the shared Droidsx2 ALU.
        target_include_directories(PCSX2 PRIVATE
            "${DROIDS2_CPP_SOURCE_DIR}/core/include"
        )

        # The patched ARM64 MMI handlers call Droidsx2-owned NEON kernels.
        target_link_libraries(PCSX2 PRIVATE droids2-original)

        target_include_directories(droids2-core PRIVATE
            "${DROIDS2_CPP_SOURCE_DIR}/core/include"
            "${ARMSX2_ROOT}"
            "${ARMSX2_ROOT}/pcsx2"
            "${ARMSX2_ROOT}/3rdparty/include"
            "${ARMSX2_ROOT}/platforms/android/app/src/main/cpp"
        )

        target_compile_features(droids2-core PRIVATE cxx_std_17)
        target_compile_options(droids2-core PRIVATE -Wall -Wextra -Wpedantic)

        # Match the dependency surface used by the upstream Android native core.
        # PCSX2/ARMSX2 remains the gameplay backend. Droidsx2 exports its own
        # diagnostic JNI methods from the same .so and links the owned core below.
        target_link_libraries(droids2-core PRIVATE
            droids2-original
            PCSX2
            PCSX2_FLAGS
            common
            imgui
            libzip::zip
            SDL3::SDL3
            shaderc
            vixl
            adrenotools
            Zstd::Zstd
            libminiupnpc-static
            android
            EGL
            GLESv2
            log
        )

        set_target_properties(droids2-core PROPERTIES
            OUTPUT_NAME "droids2-core"
        )
    endfunction()

    # Schedule at the upstream top-level directory, after all its targets
    # (including PCSX2 and Android dependencies) have been declared.
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL droids2_attach_unified_core)
endif()
