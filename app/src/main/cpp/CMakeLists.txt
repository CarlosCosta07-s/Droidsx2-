cmake_minimum_required(VERSION 3.22.1)
project(droidsx2_android LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(core)

add_library(droidsx2_core SHARED
    droidsx2_jni.cpp
)

find_library(ANDROID_LOG_LIB log REQUIRED)

target_compile_features(droidsx2_core PRIVATE cxx_std_17)
target_compile_options(droidsx2_core PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(droidsx2_core PRIVATE droidsx2_engine ${ANDROID_LOG_LIB})
