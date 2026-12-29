cmake_minimum_required(VERSION 3.20)
project(lesson02_wav LANGUAGES CXX)

add_executable(wav_parser main.cpp)
target_compile_features(wav_parser PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(wav_parser PRIVATE /utf-8)
endif()
