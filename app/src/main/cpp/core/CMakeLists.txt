add_library(droidsx2_engine STATIC
    src/ps2/ee_memory.cpp
    src/ps2/iop_memory.cpp
    src/ps2/iop_memory_bus.cpp
    src/ps2/iop_sif.cpp
    src/ps2/iop_sif_dma.cpp
    src/ps2/iop_intc.cpp
    src/ps2/iop_timers.cpp
    src/ps2/iop_interpreter.cpp
    src/ps2/ee_cop0.cpp
    src/ps2/ee_tlb.cpp
    src/ps2/ee_memory_bus.cpp
    src/ps2/ee_dmac.cpp
    src/ps2/ee_intc.cpp
    src/ps2/gif_unit.cpp
    src/ps2/gs_local_memory.cpp
    src/ps2/gs_clut.cpp
    src/ps2/ee_timers.cpp
    src/ps2/ee_interpreter.cpp
    src/ps2/ps2_system.cpp
    src/ps2/ee_arm64_block_compiler.cpp
    src/ps2/ee_arm64_executable_cache.cpp
)

target_include_directories(droidsx2_engine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(droidsx2_engine PUBLIC cxx_std_17)
target_compile_options(droidsx2_engine PRIVATE -Wall -Wextra -Wpedantic)
