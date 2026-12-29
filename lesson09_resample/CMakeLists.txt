cmake_minimum_required(VERSION 3.20)
project(lesson09_resample LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

find_package(FFMPEG REQUIRED)

add_executable(audio_resample main.cpp)
target_compile_features(audio_resample PRIVATE cxx_std_20)
target_include_directories(audio_resample PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(audio_resample PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(audio_resample PRIVATE ${FFMPEG_LIBRARIES})

if(MSVC)
    target_compile_options(audio_resample PRIVATE /utf-8)
endif()
