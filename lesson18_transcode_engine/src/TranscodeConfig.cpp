#include "TranscodeConfig.h"

#include <iostream>
#include <filesystem>
#include <system_error>

extern "C"
{
    // 编码器查找
#include <libavcodec/avcodec.h>
}
//检查转码配置是否合法
bool validateConfig(const TranscodeConfig& config) {
    //检查是否指定输入和输出
    if (config.inputPath.empty() || config.outputPath.empty()) {
        std::cerr << "必须指定输入文件和输出文件" << std::endl;
        return false;
    }
    //检查输入文件是否存在
    std::error_code ec;
    if (!std::filesystem::is_regular_file(config.inputPath, ec)) {
        std::cerr << "输入文件不存在或无法访问" << std::endl;
        return false;
    }
    //防止输出文件覆盖输入文件
    if (std::filesystem::equivalent(
        config.inputPath, config.outputPath, ec))
    {
        std::cerr << "输入文件和输出文件不能是同一个文件"
            << std::endl;
        return false;
    }
    //检查目标视频分辨率
    if (config.video.width <= 0 ||
        config.video.height <= 0 ||
        config.video.width % 2 != 0 ||
        config.video.height % 2 != 0)
    {
        std::cerr << "目标视频宽度和高度必须为正偶数" << std::endl;
        return false;
    }
    //检查目标视频帧率
    if (config.video.fps <= 0) {
        std::cerr << "目标视频帧率必须大于0" << std::endl;
        return false;
    }
    //检查GOP大小和B帧数量
    if (config.video.gopSize <= 0 ||
        config.video.maxBFrames < 0)
    {
        std::cerr << "GOP大小或B帧数量不合法" << std::endl;
        return false;
    }
    //检查码率控制模式
    if (config.video.rateMode != "abr" &&
        config.video.rateMode != "crf")
    {
        std::cerr << "码率控制模式必须为abr或crf" << std::endl;
        return false;
    }
    //检查ABR模式下的目标码率
    if (config.video.rateMode == "abr" &&
        config.video.bitRate <= 0)
    {
        std::cerr << "目标视频码率必须大于0" << std::endl;
        return false;
    }
    //检查CRF参数
    if (config.video.rateMode == "crf" &&
        (config.video.crf < 0 || config.video.crf>51))
    {
        std::cerr << "CRF数值必须在0到51之间" << std::endl;
        return false;
    }
    //检查音频采样率、声道数和码率
    if (config.audio.sampleRate <= 0 ||
        config.audio.channels <= 0 ||
        config.audio.bitRate <= 0)
    {
        std::cerr << "音频采样率、声道数和码率必须大于0"
            << std::endl;
        return false;
    }
    //查找并检查视频编码器
    const AVCodec* videoEncoder =
        avcodec_find_encoder_by_name(config.video.encoderName.c_str());
    if (videoEncoder == nullptr ||
        videoEncoder->type != AVMEDIA_TYPE_VIDEO)
    {
        std::cerr << "视频编码器无效："
            << config.video.encoderName << std::endl;
        return false;
    }
    // 查找并检查音频编码器
    const AVCodec* audioEncoder =
        avcodec_find_encoder_by_name(config.audio.encoderName.c_str());

    if (audioEncoder == nullptr ||
        audioEncoder->type != AVMEDIA_TYPE_AUDIO)
    {
        std::cerr << "音频编码器无效："
            << config.audio.encoderName << std::endl;
        return false;
    }
    // 检查编码速度预设是否为空
    if (config.video.preset.empty())
    {
        std::cerr << "编码速度预设不能为空" << std::endl;
        return false;
    }

    std::cout << "转码配置合法性检查通过" << std::endl;

    return true;

}