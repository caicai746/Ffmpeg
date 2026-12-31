#include "Decoder.h"
#include <iostream>
#include <utility>
#include <cerrno>
extern "C"
{
    // FFmpeg 错误码
#include <libavutil/error.h>
}


//释放当前解码器上下文
void Decoder::close() noexcept {
    codecCtx_.reset();
}

//初始化视频解码器
bool Decoder::open(const AVStream* stream) {
    //释放之前解码器上下文
    close();
    // 检查输入媒体流及编码参数
    if (stream == nullptr || stream->codecpar == nullptr)
    {
        std::cerr << "输入媒体流或编码参数无效" << std::endl;
        return false;
    }
    //根据输入视频流的的编码格式找到解码器
    const AVCodec* decoder =
        avcodec_find_decoder(stream->codecpar->codec_id);

    if (decoder == nullptr) {
        std::cerr << "未找到对应的解码器" << std::endl;
        return false;
    }

    std::cout << "解码器查找成功：" << decoder->name << std::endl;
    //分配解码器上下文并交给局部智能指针管理
    CodecContextPtr decoderCtx(
        avcodec_alloc_context3(decoder)
    );
    if (!decoderCtx)
    {
        std::cerr << "解码器上下文分配失败" << std::endl;
        return false;
    }
    //将输入视频流的编码参数复制到解码器上下文
    int ret = avcodec_parameters_to_context(
        decoderCtx.get(),
        stream->codecpar
    );
    if (ret < 0)
    {
        std::cerr << "解码器参数复制失败" << std::endl;
        return false;
    }

    //设置输入数据包的时间基
    decoderCtx->pkt_timebase = stream->time_base;

    //打开视频解码器
    ret = avcodec_open2(decoderCtx.get(), decoder, nullptr);
    if (ret < 0)
    {
        std::cerr << "解码器打开失败" << std::endl;
        return false;
    }



    //初始化成功之后，将资源所有权转移给类的成员变量
    codecCtx_ = std::move(decoderCtx);

    std::cout << "解码器初始化成功" << std::endl;

    return true;
}

//向解码器发送压缩数据包
int Decoder::sendPacket(const AVPacket* packet) {
    //检查解码器是否已经初始化
    if (!codecCtx_) {
        std::cerr << "解码器尚未初始化" << std::endl;
        return AVERROR(EINVAL);
    }
    return avcodec_send_packet(
        codecCtx_.get(),
        packet
    );
}

//接收解码后的原始音视频帧
int Decoder::receiveFrame(AVFrame* frame) {
    //检查解码器和输出数据帧是否有效
    if (!codecCtx_ || frame == nullptr) {
        std::cerr << "解码器未初始化或输出数据帧无效"
            << std::endl;

        return AVERROR(EINVAL);
    }
    return avcodec_receive_frame(
        codecCtx_.get(),
        frame
    );
}

//获取解码器上下文信息
const AVCodecContext* Decoder::context() const noexcept {
    return codecCtx_.get();
}