#include "Demuxer.h"
#include <iostream>
#include <cerrno>

extern "C"
{
#include <libavutil/error.h>
}
//关闭输入媒体文件并重置状态
void Demuxer::close() noexcept
{
    //释放输入封装上下文
    avformat_close_input(&formatCtx_);

    //重置音视频流索引
    videoStreamIndex_ = -1;
    audioStreamIndex_ = -1;
}
//析构时自动释放解封装资源
Demuxer::~Demuxer() noexcept
{
    close();
}
//打开输入媒体文件并查找音视频流
bool Demuxer::open(const std::string& inputPath) {
    // 释放之前打开的媒体文件并重置状态
    close();
    //打开输入媒体文件
    int ret = avformat_open_input(
        &formatCtx_,
        inputPath.c_str(),
        nullptr,
        nullptr
    );
    if (ret < 0) {
        std::cerr << "输入媒体文件打开失败" << std::endl;
        return false;
    }
    std::cout << "输入媒体文件打开成功" << std::endl;
    //获取输入媒体流信息
    ret = avformat_find_stream_info(formatCtx_, nullptr);
    if (ret < 0) {
        std::cerr << "获取媒体输入流信息失败" << std::endl;
        close();
        return false;
    }
    std::cout << "获取媒体输入流信息成功" << std::endl;
    std::cout << "输入媒体总时数：" << formatCtx_->nb_streams << std::endl;

    //遍历输入媒体流
    for (unsigned int i = 0;i < formatCtx_->nb_streams;++i) {
        AVStream* stream = formatCtx_->streams[i];
        //记录第一条视频流
        if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && videoStreamIndex_ == -1) {
            videoStreamIndex_ = i;
        }
        else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && audioStreamIndex_ == -1) {
            audioStreamIndex_ = i;
        }
    }
    // 检查是否成功找到视频流
    if (videoStreamIndex_ == -1)
    {
        std::cerr << "未找到视频流" << std::endl;
        close();
        return false;
    }

    // 检查是否成功找到音频流
    if (audioStreamIndex_ == -1)
    {
        std::cerr << "未找到音频流" << std::endl;
        close();
        return false;
    }

    std::cout << "视频流索引：" << videoStreamIndex_ << std::endl;
    std::cout << "音频流索引：" << audioStreamIndex_ << std::endl;

    // 输入媒体初始化成功
    return true;
}

int Demuxer::readPacket(AVPacket* packet)
{
    //检查输入封装上下文是否有效
    if (formatCtx_ == nullptr || packet == nullptr) {
        std::cerr << "解封装器未打开或数据包无效" << std::endl;
        return AVERROR(EINVAL);
    }
    return av_read_frame(formatCtx_, packet);
}

//获取视频流索引
int Demuxer::videoStreamIndex() const {
    return videoStreamIndex_;
}
//获取音频流索引
int Demuxer::audioStreamIndex() const {
    return audioStreamIndex_;
}

//获取输入视频流
const AVStream* Demuxer::videoStream() const {
    //检查输入封装上下文和视频流索引
    if (formatCtx_ == nullptr || videoStreamIndex_ < 0 || static_cast<unsigned int>(videoStreamIndex_) >= formatCtx_->nb_streams) {
        return nullptr;
    }
    return formatCtx_->streams[videoStreamIndex_];
}
//获取输入音频流
const AVStream* Demuxer::audioStream() const {
    //检查输入封装上下文和视频流索引
    if (formatCtx_ == nullptr || audioStreamIndex_ < 0 || static_cast<unsigned int>(audioStreamIndex_) >= formatCtx_->nb_streams) {
        return nullptr;
    }
    return formatCtx_->streams[audioStreamIndex_];
}
//获取输入视频的像素宽高比
AVRational Demuxer::videoSampleAspectRatio() const {
    //检查是否存在有效的视频流
    if (videoStream() == nullptr) {
        return AVRational(0, 1);
    }
    //获取视频流并计算合理的像素宽高比
    return av_guess_sample_aspect_ratio(
        formatCtx_,
        formatCtx_->streams[videoStreamIndex_],
        nullptr
    );
}