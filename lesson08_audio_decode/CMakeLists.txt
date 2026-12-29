cmake_minimum_required(VERSION 3.20)
project(lesson08_audio_decode LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

find_package(FFMPEG REQUIRED)

add_executable(audio_decode main.cpp)
target_compile_features(audio_decode PRIVATE cxx_std_20)
target_include_directories(audio_decode PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(audio_decode PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(audio_decode PRIVATE ${FFMPEG_LIBRARIES})

if(MSVC)
    target_compile_options(audio_decode PRIVATE /utf-8)
endif()
