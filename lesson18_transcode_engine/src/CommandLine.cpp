#include "CommandLine.h"

#include <iostream>
#include <string>
#include <charconv>
#include <system_error>

//输出命令行使用帮助
void printUsage() {
    std::cout << "用法：" << std::endl;

    std::cout << "transcoder.exe --input <输入文件> "
        << "--output <输出文件> [其他参数]"
        << std::endl;
    //输出基本参数说明
    std::cout << "\n基本参数： " << std::endl;
    std::cout << "  --input           输入媒体文件路径" << std::endl;
    std::cout << "  --output          输出媒体文件路径" << std::endl;
    std::cout << "  --help            显示帮助信息" << std::endl;

    std::cout << "\n视频参数：" << std::endl;
    std::cout << "  --vcodec         视频编码器名称" << std::endl;
    std::cout << "  --width          目标视频宽度" << std::endl;
    std::cout << "  --height         目标视频高度" << std::endl;
    std::cout << "  --fps            目标视频帧率" << std::endl;
    std::cout << "  --bitrate        目标视频码率（bit/s）" << std::endl;
    std::cout << "  --rate-mode      码率控制模式（abr或crf）" << std::endl;
    std::cout << "  --crf            编码质量因子" << std::endl;
    std::cout << "  --preset         编码速度预设" << std::endl;
    std::cout << "  --gop            GOP大小" << std::endl;
    std::cout << "  --max-b-frames   最大连续B帧数量" << std::endl;
    std::cout << "  --hflip          开启水平翻转" << std::endl;
    std::cout << "\n音频参数：" << std::endl;

    std::cout << "  --acodec         音频编码器名称" << std::endl;
    std::cout << "  --sample-rate    目标音频采样率" << std::endl;
    std::cout << "  --channels       目标音频声道数" << std::endl;
    std::cout << "  --audio-bitrate  目标音频码率（bit/s）" << std::endl;
}

//将完整的参数字符串转换为整数
template<typename T>
bool parseInteger(const std::string& value, T& result) {
    T number{};

    //执行字符串到整数的转换
    auto ret = std::from_chars(
        value.data(),
        value.data() + value.size(),
        number
    );
    //检查转换是否成功
    if (ret.ec != std::errc{} || ret.ptr != value.data() + value.size()) {
        return false;
    }
    result = number;
    return true;
}

//解析命令行参数
bool parseArguments(
    int argc,
    char* argv[],
    TranscodeConfig& config
)
{
    //遍历命令行参数，跳过程序名称
    for (int i = 1;i < argc;++i) {
        std::string arg = argv[i];
        //判断是否未输入或者输出文件参数
        if (arg == "--input" || arg == "--output" || arg == "--vcodec" || arg == "--acodec" || arg == "--rate-mode" || arg == "--preset") {
            //检查是否存在对应的参数值
            if (i + 1 >= argc || std::string(argv[i + 1]).starts_with("--"))
            {
                std::cerr << arg << " 缺少参数值" << std::endl;
                return false;
            }
            //获取参数值
            std::string value = argv[++i];
            // 根据参数名称设置对应的字符串配置
            if (arg == "--input")
            {
                config.inputPath = value;
            }
            else if (arg == "--output")
            {
                config.outputPath = value;
            }
            else if (arg == "--vcodec")
            {
                config.video.encoderName = value;
            }
            else if (arg == "--acodec")
            {
                config.audio.encoderName = value;
            }
            else if (arg == "--rate-mode")
            {
                config.video.rateMode = value;
            }
            else if (arg == "--preset")
            {
                config.video.preset = value;
            }
        }
        else if ((arg == "--width" ||
            arg == "--height" ||
            arg == "--fps" ||
            arg == "--bitrate" ||
            arg == "--gop" ||
            arg == "--max-b-frames" ||
            arg == "--crf") ||
            arg == "--sample-rate" ||
            arg == "--channels" ||
            arg == "--audio-bitrate") {
            //检查参数值是否存在
            if (i + 1 >= argc || std::string(argv[i + 1]).starts_with("--"))
            {
                std::cerr << arg << " 缺少参数值" << std::endl;
                return false;
            }
            //获取参数值
            std::string value = argv[++i];

            bool success = false;
            // 根据参数名称设置对应的配置成员
            if (arg == "--width")
            {
                success = parseInteger(value, config.video.width);
            }
            else if (arg == "--height")
            {
                success = parseInteger(value, config.video.height);
            }
            else if (arg == "--fps")
            {
                success = parseInteger(value, config.video.fps);
            }
            else if (arg == "--bitrate")
            {
                success = parseInteger(value, config.video.bitRate);
            }
            else if (arg == "--gop")
            {
                success = parseInteger(value, config.video.gopSize);
            }
            else if (arg == "--max-b-frames")
            {
                success = parseInteger(value, config.video.maxBFrames);
            }
            else if (arg == "--crf")
            {
                success = parseInteger(value, config.video.crf);
            }
            //解析音频采样率
            else if (arg == "--sample-rate")
            {
                success = parseInteger(value, config.audio.sampleRate);
            }
            //解析音频声道数
            else if (arg == "--channels")
            {
                success = parseInteger(value, config.audio.channels);
            }
            //解析音频码率
            else if (arg == "--audio-bitrate")
            {
                success = parseInteger(value, config.audio.bitRate);
            }

            if (!success)
            {
                std::cerr << "非法整数参数：" << arg
                    << " " << value << std::endl;
                return false;
            }
        }
        else if (arg == "--hflip") {
            config.video.horizontalFlip = true;
        }
        else {
            std::cerr << "未知参数：" << arg << std::endl;
            return false;
        }
    }
    std::cout << "命令行参数解析成功" << std::endl;

    return true;
}