cmake_minimum_required(VERSION 3.20)
project(lesson06_demux LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

find_package(FFMPEG REQUIRED)

add_executable(demux_demo main.cpp)
target_compile_features(demux_demo PRIVATE cxx_std_20)
target_include_directories(demux_demo PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(demux_demo PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(demux_demo PRIVATE ${FFMPEG_LIBRARIES})

if(MSVC)
    target_compile_options(demux_demo PRIVATE /utf-8)
endif()
