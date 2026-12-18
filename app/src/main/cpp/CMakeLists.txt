cmake_minimum_required(VERSION 3.22.1)

project(droidsx2_android LANGUAGES CXX)

add_library(
    droidsx2_android
    SHARED
    droidsx2_jni.cpp
)

target_compile_features(droidsx2_android PRIVATE cxx_std_17)
target_compile_options(droidsx2_android PRIVATE -Wall -Wextra -Wpedantic)
