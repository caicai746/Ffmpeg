cmake_minimum_required(VERSION 3.20)
project(lesson07_video_decode LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

find_package(FFMPEG REQUIRED)

add_executable(video_decode main.cpp)
target_compile_features(video_decode PRIVATE cxx_std_20)
target_include_directories(video_decode PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(video_decode PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(video_decode PRIVATE ${FFMPEG_LIBRARIES})

if(MSVC)
    target_compile_options(video_decode PRIVATE /utf-8)
endif()
