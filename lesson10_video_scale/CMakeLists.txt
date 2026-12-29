cmake_minimum_required(VERSION 3.20)
project(lesson10_video_scale LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

# 查找 vcpkg 安装的 FFmpeg 开发库。
find_package(FFMPEG REQUIRED)

add_executable(video_scale main.cpp)
target_compile_features(video_scale PRIVATE cxx_std_20)
target_include_directories(video_scale PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(video_scale PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(video_scale PRIVATE ${FFMPEG_LIBRARIES})

# 让 MSVC 按 UTF-8 读取中文注释和字符串。
if(MSVC)
    target_compile_options(video_scale PRIVATE /utf-8)
endif()
