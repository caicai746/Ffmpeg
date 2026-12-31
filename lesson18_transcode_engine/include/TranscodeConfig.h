#pragma once

#include <string>
#include <cstdint>

extern "C"
{
    // 视频像素格式与音频采样格式
#include <libavutil/pixfmt.h>
#include <libavutil/samplefmt.h>
}

//视频转码配置:用于后面初始化视频编码器和视频转换器
struct VideoConfig
{
    int width = 640;                //目标视频宽度
    int height = 360;               //目标视频高度
    int fps = 30;                  //目标视频帧率
    int64_t bitRate = 200000;        //目标视频码率
    int gopSize = 50;                //GOP大小
    int maxBFrames = 2;             //最大B帧数量

    AVPixelFormat pixelFormat = AV_PIX_FMT_YUV420P;//目标像素格式
    //目标视频编码器名称
    std::string encoderName = "libx264";
    //码率控制模式
    std::string rateMode = "abr";
    //编码质量因子
    int crf = 23;
    //编码速度预设
    std::string preset = "medium";
    //是否水平翻转
    bool horizontalFlip = false;
};
//音频转码配置：用于后面初始化音频编码器和音频重采样器
struct AudioConfig
{
    int sampleRate = 44100;                                 //目标采样率
    int channels = 2;                                       //目标声道数
    int64_t bitRate = 128000;                              //目标音频码率

    AVSampleFormat sampleFormat = AV_SAMPLE_FMT_FLTP;       //目标采样格式


    //目标音频编码器名称
    std::string encoderName = "aac";

};

//完整的转码任务配置
struct TranscodeConfig
{
    std::string inputPath; // 输入文件路径
    std::string outputPath; // 输出文件路径

    VideoConfig video; // 视频转码配置
    AudioConfig audio; // 音频转码配置
};

// 检查转码配置是否合法
bool validateConfig(const TranscodeConfig& config);