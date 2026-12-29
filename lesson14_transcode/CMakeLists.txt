cmake_minimum_required(VERSION 3.20)
project(lesson14_transcode LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

# 查找 vcpkg 安装的 FFmpeg 开发库。
find_package(FFMPEG REQUIRED)

add_executable(transcode_demo main.cpp)
target_compile_features(transcode_demo PRIVATE cxx_std_20)
target_include_directories(transcode_demo PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(transcode_demo PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(transcode_demo PRIVATE ${FFMPEG_LIBRARIES})

# 使用 UTF-8 编译中文注释和输出字符串。
if(MSVC)
    target_compile_options(transcode_demo PRIVATE /utf-8)
endif()
