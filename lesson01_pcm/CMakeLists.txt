cmake_minimum_required(VERSION 3.20)
project(lesson01_pcm LANGUAGES CXX)

add_executable(pcm_demo main.cpp)
target_compile_features(pcm_demo PRIVATE cxx_std_20)

# MSVC 按 UTF-8 读取源文件，确保中文注释可以正确编译。
if(MSVC)
    target_compile_options(pcm_demo PRIVATE /utf-8)
endif()
