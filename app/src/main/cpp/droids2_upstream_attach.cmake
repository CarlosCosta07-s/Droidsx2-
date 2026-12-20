# This file is loaded by CMake after the upstream Android project() call.
# The upstream Android CMake project remains the top-level source tree so its
# relative 3rdparty paths, generated resources and toolchain modules resolve
# exactly as intended. Droidsx2 is attached only after the upstream targets
# have been declared.

set(DROIDS2_CPP_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(droids2_attach_unified_core)
    foreach(required_target PCSX2 PCSX2_FLAGS common imgui libzip::zip SDL3::SDL3 shaderc vixl adrenotools Zstd::Zstd libminiupnpc-static)
        if(NOT TARGET ${required_target})
            message(FATAL_ERROR "Droidsx2 integration: required upstream target '${required_target}' was not created.")
        endif()
    endforeach()

    # Preserve every local implementation and its host-testable CMake target.
    # It is linked statically into the one Android runtime library below.
    add_subdirectory(
        "${DROIDS2_CPP_SOURCE_DIR}/core"
        "${CMAKE_BINARY_DIR}/droids2-original"
    )

    # The only native library selected by Gradle and loaded by NativeBridge.
    # The upstream emucore target is configured by its project but is not a
    # dependency of this target and is therefore not built or packaged.
    add_library(droids2-core SHARED
        "${DROIDS2_CPP_SOURCE_DIR}/droidsx2_jni.cpp"
    )

    target_include_directories(droids2-core PRIVATE
        "${DROIDS2_CPP_SOURCE_DIR}/core/include"
        "${ARMSX2_ROOT}"
        "${ARMSX2_ROOT}/pcsx2"
        "${ARMSX2_ROOT}/3rdparty/include"
    )

    target_compile_features(droids2-core PRIVATE cxx_std_17)
    target_compile_options(droids2-core PRIVATE -Wall -Wextra -Wpedantic)

    # Match the dependency surface used by the upstream Android native core.
    # Droidsx2 owns the exported JNI boundary; PCSX2/ARMSX2 supplies the PS2
    # hardware implementation inside this same shared library.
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

# The top-level Android CMakeLists creates PCSX2, its dependencies and the
# upstream Android targets after project() returns. Defer the Droidsx2 target
# attachment until those declarations are complete.
cmake_language(DEFER CALL droids2_attach_unified_core)
