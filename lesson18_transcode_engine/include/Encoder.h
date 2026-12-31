#pragma once

#include "FFmpegRAII.h"
#include "TranscodeConfig.h"

//通用音视频编码器
class Encoder {
public:
    Encoder() = default;
    ~Encoder() = default;

    //禁止复制编码器参数
    Encoder(const Encoder&) = delete;
    Encoder& operator=(const Encoder&) = delete;

    //初始化视频编码器
    bool openVideo(const VideoConfig& config,
        bool globalHeader
    );

    //初始化音频编码器
    bool openAudio(
        const AudioConfig& config,
        bool globalHeader
    );

    //释放编码器资源
    void close() noexcept;

    //向编码器发送原始音频帧
    int sendFrame(const AVFrame* frame);

    //接收编码后的数据包
    int receivePacket(AVPacket* packet);

    //获取编码器上下文
    const AVCodecContext* context() const noexcept;
private:
    //自动管理编码器上下文
    CodecContextPtr codecCtx_;


};