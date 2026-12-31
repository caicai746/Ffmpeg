cmake_minimum_required(VERSION 3.20)
project(lesson18_transcode_engine LANGUAGES CXX)

if(POLICY CMP0174)
    cmake_policy(SET CMP0174 NEW)
endif()

# 查找 vcpkg 安装的 FFmpeg 开发库。
find_package(FFMPEG REQUIRED)

add_executable(transcoder
    main.cpp
    src/TranscodeConfig.cpp
    src/CommandLine.cpp
    src/Demuxer.cpp
    src/Decoder.cpp
    src/FFmpegRAII.cpp
    src/Encoder.cpp
)
target_compile_features(transcoder PRIVATE cxx_std_20)
target_include_directories(transcoder PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${FFMPEG_INCLUDE_DIRS}
)
target_link_directories(transcoder PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(transcoder PRIVATE ${FFMPEG_LIBRARIES})

# 使用 UTF-8 编译中文注释和输出字符串。
if(MSVC)
    target_compile_options(transcoder PRIVATE /utf-8)
endif()
