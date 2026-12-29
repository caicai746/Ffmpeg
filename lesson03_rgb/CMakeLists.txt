cmake_minimum_required(VERSION 3.20)
project(lesson03_rgb LANGUAGES CXX)

add_executable(rgb_demo main.cpp)
target_compile_features(rgb_demo PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(rgb_demo PRIVATE /utf-8)
endif()
