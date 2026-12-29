cmake_minimum_required(VERSION 3.20)
project(lesson12_audio_encode LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

# 查找 vcpkg 安装的 FFmpeg 开发库。
find_package(FFMPEG REQUIRED)

add_executable(audio_encode main.cpp)
target_compile_features(audio_encode PRIVATE cxx_std_20)
target_include_directories(audio_encode PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(audio_encode PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(audio_encode PRIVATE ${FFMPEG_LIBRARIES})

# 使用 UTF-8 编译中文注释和输出字符串。
if(MSVC)
    target_compile_options(audio_encode PRIVATE /utf-8)
endif()
