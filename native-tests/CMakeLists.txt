cmake_minimum_required(VERSION 3.22)
project(droidsx2_native_tests LANGUAGES CXX)

include(CTest)
add_subdirectory(../app/src/main/cpp/core droidsx2-engine)

function(add_droidsx2_test target source)
    add_executable(\${target} \${source})
    target_link_libraries(\${target} PRIVATE droidsx2_engine)
    target_compile_features(\${target} PRIVATE cxx_std_17)
    target_compile_options(\${target} PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME \${target} COMMAND \${target})
endfunction()

add_droidsx2_test(droidsx2_ee_memory_tests ee_memory_tests.cpp)
add_droidsx2_test(droidsx2_ee_cop0_tests ee_cop0_tests.cpp)
add_droidsx2_test(droidsx2_ee_memory_bus_tests ee_memory_bus_tests.cpp)
