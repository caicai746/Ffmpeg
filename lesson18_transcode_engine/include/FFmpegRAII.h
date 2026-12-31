#pragma once

#include <memory>

extern "C"
{
    // FFmpeg 音视频编解码
#include <libavcodec/avcodec.h>
}

//编解码器上下文自定义删除器
struct CodecContextDeleter {
    void operator()(AVCodecContext* ctx) const noexcept;
};
//编解码器上下文智能智能类型
using CodecContextPtr = std::unique_ptr<AVCodecContext, CodecContextDeleter>;