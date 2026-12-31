#pragma once

#include "FFmpegRAII.h"

extern "C"
{
    // 音视频编解码
#include <libavcodec/avcodec.h>

// 媒体流相关定义
#include <libavformat/avformat.h>
}





//通用音视频解码器
class Decoder {
public:
    Decoder() = default;
    ~Decoder() = default;

    //禁止复制解码器参数
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;

    //初始化解码器
    bool open(const AVStream* stream);

    //释放解码器资源
    void close() noexcept;

    //发送压缩数据包
    int sendPacket(const AVPacket* packet);

    //接收解码后的音视频帧
    int receiveFrame(AVFrame* frame);

    //获取解码器上下文
    const AVCodecContext* context() const noexcept;
private:
    //自动管理解码器上下文
    CodecContextPtr codecCtx_;

};