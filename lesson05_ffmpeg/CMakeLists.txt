cmake_minimum_required(VERSION 3.20)
project(lesson05_ffmpeg LANGUAGES CXX)

# 兼容新版 CMake 对空参数的处理规则。
if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

find_package(FFMPEG REQUIRED)

add_executable(media_info main.cpp)
target_compile_features(media_info PRIVATE cxx_std_20)

# 使用 vcpkg 提供的 FFmpeg 头文件及 Debug/Release 链接库。
target_include_directories(media_info PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(media_info PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(media_info PRIVATE ${FFMPEG_LIBRARIES})

if(MSVC)
    target_compile_options(media_info PRIVATE /utf-8)
endif()
