
#include "Encoder.h"
#include <iostream>
#include <utility>
#include <cerrno>
// FFmpeg 错误码
#include <libavutil/error.h>
extern "C"
{
    // FFmpeg 参数设置工具
#include <libavutil/opt.h>
}

//释放当前编码器上下文
void Encoder::close() noexcept {
    codecCtx_.reset();
}

bool Encoder::openVideo(const VideoConfig& config, bool globalHeader) {
    //释放之前的编码器资源
    close();
    //根据视频编码格式查找编码器
    const AVCodec* encoder = avcodec_find_encoder_by_name(config.encoderName.c_str());
    if (encoder == nullptr || encoder->type != AVMEDIA_TYPE_VIDEO) {
        std::cerr << "视频编码器不可用："
            << config.encoderName << std::endl;
        return false;
    }
    std::cout << "视频编码器查找成功" << std::endl;
    std::cout << "视频编码器名称：" << encoder->name << std::endl;
    //分配视频编码器上下文并交给局部指针管理
    CodecContextPtr encoderCtx(avcodec_alloc_context3(encoder));

    if (!encoderCtx)
    {
        std::cerr << "视频编码器上下文分配失败" << std::endl;
        return false;
    }
    // 设置目标视频分辨率
    encoderCtx->width = config.width;
    encoderCtx->height = config.height;

    // 设置目标像素格式
    encoderCtx->pix_fmt = config.pixelFormat;

    if (config.rateMode == "abr")
    {
        //设置目标平均视频码率
        encoderCtx->bit_rate = config.bitRate;

        std::cout << "编码模式：ABR" << std::endl;
        std::cout << "目标视频码率："
            << config.bitRate << " bit/s" << std::endl;
    }
    else if (config.rateMode == "crf") {
        //清楚目标平均码率设置
        encoderCtx->bit_rate = 0;

        //设置编码质量因子
        int ret = av_opt_set(
            encoderCtx.get(),
            "crf",
            std::to_string(config.crf).c_str(),
            AV_OPT_SEARCH_CHILDREN
        );
        if (ret < 0)
        {
            std::cerr << "CRF参数设置失败，错误码："
                << ret << std::endl;
            return false;
        }

        std::cout << "编码模式：CRF" << std::endl;
        std::cout << "编码质量因子：" << config.crf << std::endl;
    }

    // 设置视频编码器时间基
    encoderCtx->time_base = AVRational{ 1, config.fps };

    // 设置视频帧率
    encoderCtx->framerate = AVRational{ config.fps, 1 };

    // 设置 GOP 大小
    encoderCtx->gop_size = config.gopSize;

    // 设置最大连续 B 帧数量
    encoderCtx->max_b_frames = config.maxBFrames;

    // 根据输出封装格式设置全局头信息标志
    if (globalHeader)
    {
        encoderCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    // 检查当前编码器是否支持编码速度预设
    if (av_opt_find(
        encoderCtx.get(),
        "preset",
        nullptr,
        0,
        AV_OPT_SEARCH_CHILDREN) != nullptr)
    {
        // 设置用户指定的编码速度预设
        int ret = av_opt_set(
            encoderCtx.get(),
            "preset",
            config.preset.c_str(),
            AV_OPT_SEARCH_CHILDREN
        );

        if (ret < 0)
        {
            std::cerr << "编码速度预设设置失败，错误码："
                << ret << std::endl;
            return false;
        }

        std::cout << "编码速度预设："
            << config.preset << std::endl;
    }
    else
    {
        std::cout << "当前编码器无preset选项，使用默认编码设置"
            << std::endl;
    }
    // 打开视频编码器
    int ret = avcodec_open2(encoderCtx.get(), encoder, nullptr);

    if (ret < 0)
    {
        std::cerr << "视频编码器打开失败" << std::endl;
        return false;
    }

    std::cout << "视频编码器初始化成功" << std::endl;

    std::cout << "输出视频分辨率："
        << encoderCtx->width << "x"
        << encoderCtx->height << std::endl;

    std::cout << "视频编码器时间基："
        << encoderCtx->time_base.num << "/"
        << encoderCtx->time_base.den << std::endl;

    // 初始化成功，将编码器资源所有权转移给类成员
    codecCtx_ = std::move(encoderCtx);

    return true;
}

//初始化音频编码器
bool Encoder::openAudio(const AudioConfig& config, bool globalHeader) {
    //释放之前的编码器资源
    close();
    //根据目标音频编码格式查找编码器
    const AVCodec* encoder =
        avcodec_find_encoder_by_name(config.encoderName.c_str());

    if (encoder == nullptr || encoder->type != AVMEDIA_TYPE_AUDIO)
    {
        std::cerr << "音频编码器不可用："
            << config.encoderName << std::endl;
        return false;
    }

    std::cout << "音频编码器查找成功" << std::endl;
    std::cout << "音频编码器名称：" << encoder->name << std::endl;


    //分配音频编码器上下文并交给局部指针管理
    CodecContextPtr encoderCtx(avcodec_alloc_context3(encoder));
    if (encoderCtx == nullptr)
    {
        std::cerr << "音频编码器上下文分配失败" << std::endl;
        return false;
    }
    // 设置目标音频采样率
    encoderCtx->sample_rate = config.sampleRate;

    // 设置目标音频采样格式
    const void* supportedConfigs = nullptr;
    int numFormats = 0;

    int ret = avcodec_get_supported_config(
        encoderCtx.get(),
        encoder,
        AV_CODEC_CONFIG_SAMPLE_FORMAT,
        0,
        &supportedConfigs,
        &numFormats
    );
    if (ret < 0)
    {
        std::cerr << "查询音频编码器采样格式失败" << std::endl;
        return false;
    }
    //优先使用配置中的采样格式
    AVSampleFormat targetFormat = config.sampleFormat;
    //如果编码器提供了支持的采样格式
    if (supportedConfigs != nullptr) {
        if (numFormats <= 0) {
            std::cerr << "音频编码器没有可用的采样格式" << std::endl;
            return false;
        }
        //将查询结果转换为采样格式数组
        const AVSampleFormat* format =
            static_cast<const AVSampleFormat*>(supportedConfigs);

        //默认使用编码器支持的第一种采样格式
        targetFormat = format[0];
        //优先选择配置中的采样格式
        for (int i = 0;i < numFormats;++i) {
            if (format[i] == config.sampleFormat) {
                targetFormat = format[i];
                break;
            }
        }
    }
    //设置最终选定的采样格式
    encoderCtx->sample_fmt = targetFormat;
    std::cout << "选定的音频采样格式："
        << av_get_sample_fmt_name(targetFormat)
        << std::endl;

    // 设置目标音频码率
    encoderCtx->bit_rate = config.bitRate;

    // 设置目标音频声道布局
    av_channel_layout_default(
        &encoderCtx->ch_layout,
        config.channels
    );

    // 设置音频编码器时间基
    encoderCtx->time_base =
        AVRational{ 1, config.sampleRate };

    // 根据输出封装格式设置全局头信息标志
    if (globalHeader)
    {
        encoderCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    ret = avcodec_open2(encoderCtx.get(), encoder, nullptr);
    if (ret < 0)
    {
        std::cerr << "音频编码器打开失败" << std::endl;
        return false;
    }

    std::cout << "音频编码器初始化成功" << std::endl;

    // 检查音频编码器的帧大小是否有效
    if (encoderCtx->frame_size <= 0 &&
        !(encoder->capabilities & AV_CODEC_CAP_VARIABLE_FRAME_SIZE))
    {
        std::cerr << "音频编码器帧大小无效" << std::endl;
        return false;
    }

    // 输出目标音频参数
    std::cout << "输出音频采样率："
        << encoderCtx->sample_rate << " Hz" << std::endl;

    std::cout << "输出音频声道数："
        << encoderCtx->ch_layout.nb_channels << std::endl;

    std::cout << "音频编码器时间基："
        << encoderCtx->time_base.num << "/"
        << encoderCtx->time_base.den << std::endl;

    // 获取编码器要求的音频帧大小
    std::cout << "音频编码器帧大小："
        << encoderCtx->frame_size << std::endl;

    // 初始化成功，将编码器资源所有权转移给类成员
    codecCtx_ = std::move(encoderCtx);

    return true;
}

int Encoder::sendFrame(const AVFrame* frame) {
    //检查编码器是否已经初始化
    if (!codecCtx_) {
        std::cerr << "编码器尚未初始化" << std::endl;
        return AVERROR(EINVAL);
    }
    //向编码器发送音视频帧
    return avcodec_send_frame(
        codecCtx_.get(),
        frame
    );

}

//接收编码后的音视频数据包
int Encoder::receivePacket(AVPacket* packet) {
    //检查编码器和输出数据包是否有效
    if (!codecCtx_ || packet == nullptr) {
        std::cerr << "编码器未初始化或输出数据包无效"
            << std::endl;

        return AVERROR(EINVAL);
    }
    //从编码器中获取数据包
    return avcodec_receive_packet(
        codecCtx_.get(),
        packet
    );

}

//获取编码器上下文信息
const AVCodecContext* Encoder::context() const noexcept {
    return codecCtx_.get();
}


