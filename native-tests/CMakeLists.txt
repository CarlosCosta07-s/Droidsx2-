cmake_minimum_required(VERSION 3.22)
project(droidsx2_native_tests LANGUAGES CXX)

include(CTest)
add_subdirectory(../app/src/main/cpp/core droidsx2-engine)

add_executable(droidsx2_ee_memory_tests ee_memory_tests.cpp)
target_link_libraries(droidsx2_ee_memory_tests PRIVATE droidsx2_engine)
target_compile_features(droidsx2_ee_memory_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_memory_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_memory_tests COMMAND droidsx2_ee_memory_tests)

add_executable(droidsx2_ee_cop0_tests ee_cop0_tests.cpp)
target_link_libraries(droidsx2_ee_cop0_tests PRIVATE droidsx2_engine)
target_compile_features(droidsx2_ee_cop0_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_cop0_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_cop0_tests COMMAND droidsx2_ee_cop0_tests)

add_executable(droidsx2_ee_memory_bus_tests ee_memory_bus_tests.cpp)
target_link_libraries(droidsx2_ee_memory_bus_tests PRIVATE droidsx2_engine)
target_compile_features(droidsx2_ee_memory_bus_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_memory_bus_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_memory_bus_tests COMMAND droidsx2_ee_memory_bus_tests)

add_executable(droidsx2_ee_interpreter_tests
    ee_interpreter_tests.cpp
)
target_link_libraries(droidsx2_ee_interpreter_tests PRIVATE droidsx2_engine)
target_compile_features(droidsx2_ee_interpreter_tests PRIVATE cxx_std_17)
target_compile_options(droidsx2_ee_interpreter_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME droidsx2_ee_interpreter_tests COMMAND droidsx2_ee_interpreter_tests)

# Optional host-side diagnostic for tracing a user-supplied PS2 BIOS.
add_executable(droidsx2_bios_trace ee_bios_trace.cpp)
target_link_libraries(droidsx2_bios_trace PRIVATE droidsx2_engine)
target_compile_features(droidsx2_bios_trace PRIVATE cxx_std_17)
target_compile_options(droidsx2_bios_trace PRIVATE -Wall -Wextra -Wpedantic)
