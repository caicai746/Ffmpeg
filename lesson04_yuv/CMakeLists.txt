cmake_minimum_required(VERSION 3.20)
project(lesson04_yuv LANGUAGES CXX)

add_executable(yuv_demo main.cpp)
target_compile_features(yuv_demo PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(yuv_demo PRIVATE /utf-8)
endif()
