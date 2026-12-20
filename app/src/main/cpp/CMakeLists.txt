cmake_minimum_required(VERSION 3.22.1)
project(droids2_android_fallback LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(core)

add_library(droids2-core SHARED
    droidsx2_jni.cpp
)

find_library(ANDROID_LOG_LIB log REQUIRED)

target_compile_features(droids2-core PRIVATE cxx_std_17)
target_compile_options(droids2-core PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(droids2-core PRIVATE droids2-original ${ANDROID_LOG_LIB})
