#pragma once

#include <string>

extern "C"
{
    // 媒体文件解封装
#include <libavformat/avformat.h>
}

//媒体文件解封装器
class Demuxer
{
public:
    Demuxer() = default;
    ~Demuxer() noexcept;

    //禁止复制解封装器对象
    Demuxer(const Demuxer&) = delete;
    Demuxer& operator=(const Demuxer&) = delete;

    //打开和关闭输入媒体文件
    bool open(const std::string& inputPath);
    void close() noexcept;

    //读取媒体数据包
    int readPacket(AVPacket* packet);

    //获取音视频流索引
    int videoStreamIndex() const;
    int audioStreamIndex() const;

    //获取音视频流信息
    const AVStream* videoStream() const;
    const AVStream* audioStream() const;

    //获取视频像素宽高比
    AVRational videoSampleAspectRatio() const;
private:
    //输入封装上下文
    AVFormatContext* formatCtx_ = nullptr;

    //音视频流索引
    int videoStreamIndex_ = -1;
    int audioStreamIndex_ = -1;
};