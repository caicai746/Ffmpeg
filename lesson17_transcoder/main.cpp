#include <iostream>
#include <string>
#include <charconv>
#include <filesystem>
#include <system_error>
extern "C"
{
    // 音视频解封装与封装
#include <libavformat/avformat.h>

// 音视频解码与编码
#include <libavcodec/avcodec.h>



// 音频重采样
#include <libswresample/swresample.h>

// 音频 FIFO 缓冲区
#include <libavutil/audio_fifo.h>

// 时间戳计算与时间基转换
#include <libavutil/mathematics.h>

// FFmpeg 错误信息处理
#include <libavutil/error.h>
    // FFmpeg 参数设置工具
#include <libavutil/opt.h>

    // 音频采样数据缓冲区管理
#include <libavutil/samplefmt.h>

// FFmpeg 内存管理
#include <libavutil/mem.h>
    // 滤镜图管理
#include <libavfilter/avfilter.h>

// 滤镜输入端
#include <libavfilter/buffersrc.h>

// 滤镜输出端
#include <libavfilter/buffersink.h>

// 像素格式描述工具
#include <libavutil/pixdesc.h>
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

//根据转码配置生成视频滤镜描述字符串
std::string buildVideoFilterDesc(const TranscodeConfig& config)
{
    //根据目标分辨率和帧率构造滤镜描述字符出
    std::string filterDesc =
        "scale=" + std::to_string(config.video.width) +
        ":" + std::to_string(config.video.height) +
        ",fps=" + std::to_string(config.video.fps);
    //根据配置决定是否添加水平翻转滤镜
    // 根据配置决定是否添加水平翻转滤镜
    if (config.video.horizontalFlip)
    {
        filterDesc += ",hflip";
    }
    // 获取目标像素格式名称
    const char* pixelFormatName =
        av_get_pix_fmt_name(config.video.pixelFormat);

    if (pixelFormatName == nullptr)
    {
        std::cerr << "目标视频像素格式无效" << std::endl;
        return {};
    }

    // 添加像素格式转换滤镜
    filterDesc += ",format=pix_fmts=";
    filterDesc += pixelFormatName;

    return filterDesc;

}

//转码任务运行上下文
struct TranscodeContext
{
    //输入和输出封装上下文
    AVFormatContext* inputFmtCtx = nullptr;
    AVFormatContext* outputFmtCtx = nullptr;

    //音视频解码器上下文
    AVCodecContext* videoDecoderCtx = nullptr;
    AVCodecContext* audioDecoderCtx = nullptr;

    //音视频编码器上下文
    AVCodecContext* videoEncoderCtx = nullptr;
    AVCodecContext* audioEncoderCtx = nullptr;



    //视频滤镜图
    AVFilterGraph* filterGraph = nullptr;

    //视频滤镜输入端
    AVFilterContext* bufferSrcCtx = nullptr;

    //视频滤镜输出端
    AVFilterContext* bufferSinkCtx = nullptr;

    //音频重采样上下文
    SwrContext* swrCtx = nullptr;

    //音频 FIFO 缓冲区
    AVAudioFifo* audioFifo = nullptr;

    //输入媒体流索引
    int videoStreamIndex = -1;
    int audioStreamIndex = -1;

    //输出媒体流
    AVStream* outVideoStream = nullptr;
    AVStream* outAudioStream = nullptr;

    //下一个音频编码帧的PTS
    int64_t audioPts = 0;

    //输入和输出编码数据包
    AVPacket* inputPacket = nullptr;
    AVPacket* encodedPacket = nullptr;

    //解码后的原始音视频帧
    AVFrame* decodedFrame = nullptr;

    //滤镜输出帧，同时作为视频编码输入帧
    AVFrame* videoFrame = nullptr;

    //音频编码输入帧
    AVFrame* audioFrame = nullptr;

    //每次向音频编码器发送的采样帧数量
    int audioFrameSize = 0;

    //标记音频起始时间戳是否已经初始化
    bool audioPtsInitialized = false;
};
//打开输入媒体文件并查找音视频流
bool openInput(const TranscodeConfig& config, TranscodeContext& ctx) {
    //打开输入媒体文件
    int ret = avformat_open_input(
        &ctx.inputFmtCtx,
        config.inputPath.c_str(),
        nullptr,
        nullptr
    );
    if (ret < 0) {
        std::cerr << "输入媒体文件打开失败" << std::endl;
        return false;
    }
    std::cout << "输入媒体文件打开成功" << std::endl;
    //获取输入媒体流信息
    ret = avformat_find_stream_info(ctx.inputFmtCtx, nullptr);
    if (ret < 0) {
        std::cerr << "获取媒体输入流信息失败" << std::endl;
        avformat_close_input(&ctx.inputFmtCtx);
        return false;
    }
    std::cout << "获取媒体输入流信息成功" << std::endl;
    std::cout << "输入媒体总时数：" << ctx.inputFmtCtx->nb_streams << std::endl;

    //遍历输入媒体流
    for (unsigned int i = 0;i < ctx.inputFmtCtx->nb_streams;++i) {
        AVStream* stream = ctx.inputFmtCtx->streams[i];
        //记录第一条视频流
        if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && ctx.videoStreamIndex == -1) {
            ctx.videoStreamIndex = i;
        }
        else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && ctx.audioStreamIndex == -1) {
            ctx.audioStreamIndex = i;
        }
    }
    // 检查是否成功找到视频流
    if (ctx.videoStreamIndex == -1)
    {
        std::cerr << "未找到视频流" << std::endl;
        avformat_close_input(&ctx.inputFmtCtx);
        return false;
    }

    // 检查是否成功找到音频流
    if (ctx.audioStreamIndex == -1)
    {
        std::cerr << "未找到音频流" << std::endl;
        avformat_close_input(&ctx.inputFmtCtx);
        return false;
    }

    std::cout << "视频流索引：" << ctx.videoStreamIndex << std::endl;
    std::cout << "音频流索引：" << ctx.audioStreamIndex << std::endl;

    // 输入媒体初始化成功
    return true;
}
//初始化视频解码器
bool initVideoDecoder(TranscodeContext& ctx) {
    //获取输入视频流
    AVStream* videoStream = ctx.inputFmtCtx->streams[ctx.videoStreamIndex];
    //根据输入视频流的的编码格式找到解码器
    const AVCodec* decoder =
        avcodec_find_decoder(videoStream->codecpar->codec_id);

    if (decoder == nullptr) {
        std::cerr << "未找到对应的视频解码器" << std::endl;
        return false;
    }

    std::cout << "视频解码器查找成功：" << decoder->name << std::endl;
    //分配解码器上下文
    ctx.videoDecoderCtx = avcodec_alloc_context3(decoder);
    if (ctx.videoDecoderCtx == nullptr) {
        std::cerr << "视频解码器上下文分配失败" << std::endl;
        return false;
    }
    //将输入视频流的编码参数复制到解码器上下文
    int ret = avcodec_parameters_to_context(
        ctx.videoDecoderCtx,
        videoStream->codecpar
    );
    if (ret < 0)
    {
        std::cerr << "视频解码器参数复制失败" << std::endl;
        avcodec_free_context(&ctx.videoDecoderCtx);
        return false;
    }
    //设置输入数据包的时间基
    ctx.videoDecoderCtx->pkt_timebase = videoStream->time_base;

    //打开视频解码器
    ret = avcodec_open2(ctx.videoDecoderCtx, decoder, nullptr);
    if (ret < 0)
    {
        std::cerr << "视频解码器打开失败" << std::endl;
        avcodec_free_context(&ctx.videoDecoderCtx);
        return false;
    }

    // 输出视频解码器信息
    std::cout << "视频解码器初始化成功" << std::endl;

    std::cout << "输入视频分辨率："
        << ctx.videoDecoderCtx->width << "x"
        << ctx.videoDecoderCtx->height << std::endl;

    return true;
}

//初始化音频解码器
bool initAudioDecoder(TranscodeContext& ctx)
{
    //获取输入音频流
    AVStream* audioStream = ctx.inputFmtCtx->streams[ctx.audioStreamIndex];

    //根据输入音频流的编码格式查找解码器
    const AVCodec* decoder =
        avcodec_find_decoder(audioStream->codecpar->codec_id);
    if (decoder == nullptr)
    {
        std::cerr << "未找到对应的音频解码器" << std::endl;
        return false;
    }

    std::cout << "音频解码器查找成功" << std::endl;
    std::cout << "音频解码器名称：" << decoder->name << std::endl;

    //分配解码器上下文
    ctx.audioDecoderCtx = avcodec_alloc_context3(decoder);
    if (ctx.audioDecoderCtx == nullptr)
    {
        std::cerr << "音频解码器上下文分配失败" << std::endl;
        return false;
    }
    //复制音频编码参数
    int ret = avcodec_parameters_to_context(ctx.audioDecoderCtx, audioStream->codecpar);
    if (ret < 0)
    {
        std::cerr << "音频解码器参数复制失败" << std::endl;
        avcodec_free_context(&ctx.audioDecoderCtx);
        return false;
    }
    //设置输入音频数据包的时间基
    ctx.audioDecoderCtx->pkt_timebase = audioStream->time_base;

    //打开音频解码器
    ret = avcodec_open2(ctx.audioDecoderCtx, decoder, nullptr);
    if (ret < 0)
    {
        std::cerr << "音频解码器打开失败" << std::endl;
        avcodec_free_context(&ctx.audioDecoderCtx);
        return false;
    }

    std::cout << "音频解码器初始化成功" << std::endl;

    // 输出输入音频参数
    std::cout << "输入音频采样率："
        << ctx.audioDecoderCtx->sample_rate << " Hz" << std::endl;

    std::cout << "输入音频声道数："
        << ctx.audioDecoderCtx->ch_layout.nb_channels << std::endl;

    return true;
}

//初始化输出封装上下文
bool initOutput(const TranscodeConfig& config, TranscodeContext& ctx) {
    int ret = avformat_alloc_output_context2(
        &ctx.outputFmtCtx,
        nullptr,
        nullptr,
        config.outputPath.c_str()
    );
    if (ret < 0 || ctx.outputFmtCtx == nullptr)
    {
        std::cerr << "输出封装上下文创建失败" << std::endl;
        return false;
    }

    std::cout << "输出封装上下文创建成功" << std::endl;

    std::cout << "输出封装格式："
        << ctx.outputFmtCtx->oformat->name << std::endl;

    //判断输出封装格式是否要求全局头信息
    if (ctx.outputFmtCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        std::cout << "输出封装格式要求全局头信息" << std::endl;
    }
    else {
        std::cout << "输出封装格式不要求全局头信息" << std::endl;
    }
    return true;
}

//检查编码器与目标封装格式的兼容性
bool checkCodecCompatibility(
    const AVOutputFormat* outputFormat,
    const AVCodec* encoder
) {
    //查询目标封装格式是否支持指定的编码格式
    int ret = avformat_query_codec(
        outputFormat,
        encoder->id,
        FF_COMPLIANCE_NORMAL
    );
    // 目标封装格式明确不支持当前编码格式
    if (ret == 0)
    {
        std::cerr << "封装格式 " << outputFormat->name
            << " 不支持编码格式 "
            << avcodec_get_name(encoder->id)
            << std::endl;

        return false;
    }
    // 无法提前确认兼容性
    if (ret < 0)
    {
        std::cout << "暂时无法确认编码与封装格式的兼容性"
            << "，将在封装初始化时继续检查"
            << std::endl;

        return true;
    }

    std::cout << "编码与封装格式兼容性检查通过："
        << encoder->name << " -> "
        << outputFormat->name << std::endl;

    return true;
}
//初始化视频编码器
bool initVideoEncoder(const TranscodeConfig& config, TranscodeContext& ctx) {
    //根据视频编码格式查找编码器
    const AVCodec* encoder = avcodec_find_encoder_by_name(config.video.encoderName.c_str());
    if (encoder == nullptr || encoder->type != AVMEDIA_TYPE_VIDEO) {
        std::cerr << "视频编码器不可用："
            << config.video.encoderName << std::endl;
        return false;
    }
    std::cout << "视频编码器查找成功" << std::endl;
    std::cout << "视频编码器名称：" << encoder->name << std::endl;
    // 检查视频编码格式与目标封装格式的兼容性
    if (!checkCodecCompatibility(
        ctx.outputFmtCtx->oformat,
        encoder))
    {
        return false;
    }
    //分配视频编码器上下文
    ctx.videoEncoderCtx = avcodec_alloc_context3(encoder);

    if (ctx.videoEncoderCtx == nullptr)
    {
        std::cerr << "视频编码器上下文分配失败" << std::endl;
        return false;
    }
    // 设置目标视频分辨率
    ctx.videoEncoderCtx->width = config.video.width;
    ctx.videoEncoderCtx->height = config.video.height;

    // 设置目标像素格式
    ctx.videoEncoderCtx->pix_fmt = config.video.pixelFormat;

    // 设置目标视频码率
    //ctx.videoEncoderCtx->bit_rate = config.video.bitRate;
    if (config.video.rateMode == "abr")
    {
        //设置目标平均视频码率
        ctx.videoEncoderCtx->bit_rate = config.video.bitRate;

        std::cout << "编码模式：ABR" << std::endl;
        std::cout << "目标视频码率："
            << config.video.bitRate << " bit/s" << std::endl;
    }
    else if (config.video.rateMode == "crf") {
        //清楚目标平均码率设置
        ctx.videoEncoderCtx->bit_rate = 0;

        //设置编码质量因子
        int ret = av_opt_set(
            ctx.videoEncoderCtx,
            "crf",
            std::to_string(config.video.crf).c_str(),
            AV_OPT_SEARCH_CHILDREN
        );
        if (ret < 0)
        {
            std::cerr << "CRF参数设置失败，错误码："
                << ret << std::endl;
            return false;
        }

        std::cout << "编码模式：CRF" << std::endl;
        std::cout << "编码质量因子：" << config.video.crf << std::endl;
    }

    // 设置视频编码器时间基
    ctx.videoEncoderCtx->time_base = AVRational{ 1, config.video.fps };

    // 设置视频帧率
    ctx.videoEncoderCtx->framerate = AVRational{ config.video.fps, 1 };

    // 设置 GOP 大小
    ctx.videoEncoderCtx->gop_size = config.video.gopSize;

    // 设置最大连续 B 帧数量
    ctx.videoEncoderCtx->max_b_frames = config.video.maxBFrames;

    // 根据输出封装格式设置全局头信息标志
    if (ctx.outputFmtCtx->oformat->flags & AVFMT_GLOBALHEADER)
    {
        ctx.videoEncoderCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    // 检查当前编码器是否支持编码速度预设
    if (av_opt_find(
        ctx.videoEncoderCtx,
        "preset",
        nullptr,
        0,
        AV_OPT_SEARCH_CHILDREN) != nullptr)
    {
        // 设置用户指定的编码速度预设
        int ret = av_opt_set(
            ctx.videoEncoderCtx,
            "preset",
            config.video.preset.c_str(),
            AV_OPT_SEARCH_CHILDREN
        );

        if (ret < 0)
        {
            std::cerr << "编码速度预设设置失败，错误码："
                << ret << std::endl;
            return false;
        }

        std::cout << "编码速度预设："
            << config.video.preset << std::endl;
    }
    else
    {
        std::cout << "当前编码器无preset选项，使用默认编码设置"
            << std::endl;
    }
    // 打开视频编码器
    int ret = avcodec_open2(ctx.videoEncoderCtx, encoder, nullptr);

    if (ret < 0)
    {
        std::cerr << "视频编码器打开失败" << std::endl;
        avcodec_free_context(&ctx.videoEncoderCtx);
        return false;
    }

    std::cout << "视频编码器初始化成功" << std::endl;

    std::cout << "输出视频分辨率："
        << ctx.videoEncoderCtx->width << "x"
        << ctx.videoEncoderCtx->height << std::endl;

    std::cout << "视频编码器时间基："
        << ctx.videoEncoderCtx->time_base.num << "/"
        << ctx.videoEncoderCtx->time_base.den << std::endl;

    return true;
}

//初始化音频编码器
bool initAudioEncoder(const TranscodeConfig& config, TranscodeContext& ctx) {
    //根据目标音频编码格式查找编码器
    const AVCodec* encoder =
        avcodec_find_encoder_by_name(config.audio.encoderName.c_str());

    if (encoder == nullptr || encoder->type != AVMEDIA_TYPE_AUDIO)
    {
        std::cerr << "音频编码器不可用："
            << config.audio.encoderName << std::endl;
        return false;
    }

    std::cout << "音频编码器查找成功" << std::endl;
    std::cout << "音频编码器名称：" << encoder->name << std::endl;
    // 检查音频编码格式与目标封装格式的兼容性
    if (!checkCodecCompatibility(
        ctx.outputFmtCtx->oformat,
        encoder))
    {
        return false;
    }

    //分配音频编码器上下文
    ctx.audioEncoderCtx = avcodec_alloc_context3(encoder);
    if (ctx.audioEncoderCtx == nullptr)
    {
        std::cerr << "音频编码器上下文分配失败" << std::endl;
        return false;
    }
    // 设置目标音频采样率
    ctx.audioEncoderCtx->sample_rate = config.audio.sampleRate;

    // 设置目标音频采样格式
    const void* supportedConfigs = nullptr;
    int numFormats = 0;

    int ret = avcodec_get_supported_config(
        ctx.audioEncoderCtx,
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
    AVSampleFormat targetFormat = config.audio.sampleFormat;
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
            if (format[i] == config.audio.sampleFormat) {
                targetFormat = format[i];
                break;
            }
        }
    }
    //设置最终选定的采样格式
    ctx.audioEncoderCtx->sample_fmt = targetFormat;
    std::cout << "选定的音频采样格式："
        << av_get_sample_fmt_name(targetFormat)
        << std::endl;

    // 设置目标音频码率
    ctx.audioEncoderCtx->bit_rate = config.audio.bitRate;

    // 设置目标音频声道布局
    av_channel_layout_default(
        &ctx.audioEncoderCtx->ch_layout,
        config.audio.channels
    );

    // 设置音频编码器时间基
    ctx.audioEncoderCtx->time_base =
        AVRational{ 1, config.audio.sampleRate };

    // 根据输出封装格式设置全局头信息标志
    if (ctx.outputFmtCtx->oformat->flags & AVFMT_GLOBALHEADER)
    {
        ctx.audioEncoderCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    ret = avcodec_open2(ctx.audioEncoderCtx, encoder, nullptr);
    if (ret < 0)
    {
        std::cerr << "音频编码器打开失败" << std::endl;
        avcodec_free_context(&ctx.audioEncoderCtx);
        return false;
    }

    std::cout << "音频编码器初始化成功" << std::endl;
    //获取音频编码器要求的帧大小
    ctx.audioFrameSize = ctx.audioEncoderCtx->frame_size;
    //为可变大小的编码器设置本程序的处理批次
    if (ctx.audioFrameSize <= 0) {
        if (!(encoder->capabilities & AV_CODEC_CAP_VARIABLE_FRAME_SIZE)) {
            std::cerr << "音频编码器帧大小无效" << std::endl;
            return false;
        }
        ctx.audioFrameSize = 1024;
    }
    std::cout << "实际音频编码处理批次："
        << ctx.audioFrameSize << std::endl;
    // 输出目标音频参数
    std::cout << "输出音频采样率："
        << ctx.audioEncoderCtx->sample_rate << " Hz" << std::endl;

    std::cout << "输出音频声道数："
        << ctx.audioEncoderCtx->ch_layout.nb_channels << std::endl;

    std::cout << "音频编码器时间基："
        << ctx.audioEncoderCtx->time_base.num << "/"
        << ctx.audioEncoderCtx->time_base.den << std::endl;

    // 获取编码器要求的音频帧大小
    std::cout << "音频编码器帧大小："
        << ctx.audioEncoderCtx->frame_size << std::endl;

    return true;
}

//初始化视频滤镜图
bool initFilterGraph(TranscodeContext& ctx, const std::string filterDesc) {
    //分配视频滤镜图
    ctx.filterGraph = avfilter_graph_alloc();
    if (ctx.filterGraph == nullptr)
    {
        std::cerr << "视频滤镜图分配失败" << std::endl;
        return false;
    }

    std::cout << "视频滤镜图分配成功" << std::endl;
    //查找视频输入滤镜端
    const AVFilter* bufferSrc =
        avfilter_get_by_name("buffer");
    if (bufferSrc == nullptr)
    {
        std::cerr << "未找到视频输入端滤镜" << std::endl;
        return false;
    }

    std::cout << "视频输入端滤镜查找成功："
        << bufferSrc->name << std::endl;

    //查找视频输出滤镜端
    const AVFilter* bufferSink =
        avfilter_get_by_name("buffersink");
    if (bufferSink == nullptr)
    {
        std::cerr << "未找到视频输出端滤镜" << std::endl;
        return false;
    }

    std::cout << "视频输出端滤镜查找成功："
        << bufferSink->name << std::endl;

    //获取输入视频流
    AVStream* videoStream =
        ctx.inputFmtCtx->streams[ctx.videoStreamIndex];
    //获取输入视频流的时间基
    AVRational timeBase = videoStream->time_base;

    //获取输入视频的像素宽高比
    AVRational sar = av_guess_sample_aspect_ratio(
        ctx.inputFmtCtx,
        videoStream,
        nullptr
    );
    // 如果像素宽高比无效，默认使用正方形像素
    if (sar.num <= 0 || sar.den <= 0)
    {
        sar = AVRational{ 1, 1 };
    }
    //保存滤镜输入参数字符串
    char args[512];
    //根据输入视频参数构造字符串
    int length = std::snprintf(
        args,
        sizeof(args),
        "video_size=%dx%d:pix_fmt=%d:time_base=%d/%d:"
        "pixel_aspect=%d/%d",

        ctx.videoDecoderCtx->width,
        ctx.videoDecoderCtx->height,
        ctx.videoDecoderCtx->pix_fmt,

        timeBase.num,
        timeBase.den,

        sar.num,
        sar.den
    );

    // 检查参数字符串是否构造成功
    if (length < 0 || length >= static_cast<int>(sizeof(args)))
    {
        std::cerr << "滤镜输入参数构造失败" << std::endl;
        return false;
    }

    std::cout << "滤镜输入参数：" << args << std::endl;

    //创建并初始化视频输入端滤镜实例
    int ret = avfilter_graph_create_filter(
        &ctx.bufferSrcCtx,
        bufferSrc,
        "in",
        args,
        nullptr,
        ctx.filterGraph
    );
    if (ret < 0)
    {
        std::cerr << "视频滤镜输入端创建失败，错误码："
            << ret << std::endl;
        return false;
    }

    std::cout << "视频滤镜输入端创建成功" << std::endl;

    //创建并初始化视频输出端滤镜实例
    ret = avfilter_graph_create_filter(
        &ctx.bufferSinkCtx,
        bufferSink,
        "out",
        nullptr,
        nullptr,
        ctx.filterGraph
    );
    if (ret < 0)
    {
        std::cerr << "视频滤镜输出端创建失败，错误码："
            << ret << std::endl;
        return false;
    }

    std::cout << "视频滤镜输出端创建成功" << std::endl;

    //分配滤镜连接描述结点
    AVFilterInOut* outputs = avfilter_inout_alloc();
    AVFilterInOut* inputs = avfilter_inout_alloc();

    if (outputs == nullptr || inputs == nullptr)
    {
        std::cerr << "滤镜连接描述节点分配失败" << std::endl;

        avfilter_inout_free(&outputs);
        avfilter_inout_free(&inputs);

        return false;
    }

    std::cout << "滤镜连接描述节点分配成功" << std::endl;
    //描述buffer滤镜的输出端口
    outputs->name = av_strdup("in");
    outputs->filter_ctx = ctx.bufferSrcCtx;
    outputs->pad_idx = 0;
    outputs->next = nullptr;
    //描述buffer滤镜的输入端口
    inputs->name = av_strdup("out");
    inputs->filter_ctx = ctx.bufferSinkCtx;
    inputs->pad_idx = 0;
    inputs->next = nullptr;
    // 检查连接名称是否分配成功
    if (outputs->name == nullptr || inputs->name == nullptr)
    {
        std::cerr << "滤镜连接名称分配失败" << std::endl;

        avfilter_inout_free(&outputs);
        avfilter_inout_free(&inputs);

        return false;
    }

    std::cout << "滤镜连接描述节点设置成功" << std::endl;
    //解析滤镜描述字符串并连接所有的滤镜
    ret = avfilter_graph_parse_ptr(
        ctx.filterGraph,
        filterDesc.c_str(),
        &inputs,
        &outputs,
        nullptr
    );
    // 暂时释放滤镜连接描述节点
    avfilter_inout_free(&outputs);
    avfilter_inout_free(&inputs);

    if (ret < 0)
    {
        std::cerr << "滤镜图解析失败，错误码："
            << ret << std::endl;
        return false;
    }

    std::cout << "滤镜图解析与连接成功" << std::endl;

    //完成滤镜图的格式协商与配置
    ret = avfilter_graph_config(ctx.filterGraph, nullptr);
    if (ret < 0)
    {
        std::cerr << "滤镜图配置失败，错误码："
            << ret << std::endl;
        return false;
    }

    std::cout << "滤镜图配置成功" << std::endl;
    // 获取滤镜输出端的视频分辨率
    int width = av_buffersink_get_w(ctx.bufferSinkCtx);
    int height = av_buffersink_get_h(ctx.bufferSinkCtx);

    std::cout << "滤镜输出视频分辨率："
        << width << "x" << height << std::endl;

    //获取滤镜输出端的视频像素格式
    AVPixelFormat pixelFormat = static_cast<AVPixelFormat>(
        av_buffersink_get_format(ctx.bufferSinkCtx)
        );
    //获取像素格式名称
    const char* pixelFormatName =
        av_get_pix_fmt_name(pixelFormat);
    std::cout << "滤镜输出视频像素格式："
        << (pixelFormatName ? pixelFormatName : "未知")
        << std::endl;
    // 获取滤镜输出端的视频帧率
    AVRational frameRate =
        av_buffersink_get_frame_rate(ctx.bufferSinkCtx);

    // 获取滤镜输出端的时间基
    AVRational timeBaseOut =
        av_buffersink_get_time_base(ctx.bufferSinkCtx);

    std::cout << "滤镜输出视频帧率："
        << av_q2d(frameRate) << " FPS" << std::endl;

    std::cout << "滤镜输出视频时间基："
        << timeBaseOut.num << "/"
        << timeBaseOut.den << std::endl;
    return true;
}


//初始化音频重采样上下文
bool initAudioResampler(TranscodeContext& ctx) {
    //分配音频重采样上下文并设置参数
// 分配音频重采样上下文并设置转换参数
    int ret = swr_alloc_set_opts2(
        &ctx.swrCtx,

        // 输出音频参数
        &ctx.audioEncoderCtx->ch_layout,
        ctx.audioEncoderCtx->sample_fmt,
        ctx.audioEncoderCtx->sample_rate,

        // 输入音频参数
        &ctx.audioDecoderCtx->ch_layout,
        ctx.audioDecoderCtx->sample_fmt,
        ctx.audioDecoderCtx->sample_rate,

        0,
        nullptr
    );
    if (ret < 0)
    {
        std::cerr << "音频重采样上下文分配失败" << std::endl;
        swr_free(&ctx.swrCtx);
        return false;
    }

    //初始化重采样器上下文
    ret = swr_init(ctx.swrCtx);
    if (ret < 0)
    {
        std::cerr << "音频重采样上下文初始化失败" << std::endl;
        swr_free(&ctx.swrCtx);
        return false;
    }

    std::cout << "音频重采样上下文初始化成功" << std::endl;

    // 输出重采样前的音频参数
    std::cout << "重采样前采样率："
        << ctx.audioDecoderCtx->sample_rate << " Hz" << std::endl;

    std::cout << "重采样前声道数："
        << ctx.audioDecoderCtx->ch_layout.nb_channels << std::endl;

    // 输出重采样后的音频参数
    std::cout << "重采样后采样率："
        << ctx.audioEncoderCtx->sample_rate << " Hz" << std::endl;

    std::cout << "重采样后声道数："
        << ctx.audioEncoderCtx->ch_layout.nb_channels << std::endl;

    return true;

}

//初始化音频FIFO缓冲区
bool initAudioFifo(TranscodeContext& ctx) {
    //根据音频编码器的输入参数创建FIFO
    ctx.audioFifo = av_audio_fifo_alloc(
        ctx.audioEncoderCtx->sample_fmt,
        ctx.audioEncoderCtx->ch_layout.nb_channels,
        ctx.audioFrameSize
    );
    if (ctx.audioFifo == nullptr)
    {
        std::cerr << "音频 FIFO 缓冲区创建失败" << std::endl;
        return false;
    }

    std::cout << "音频 FIFO 缓冲区创建成功" << std::endl;
    // 输出 FIFO 初始状态
    std::cout << "音频 FIFO 初始容量："
        << ctx.audioEncoderCtx->frame_size << std::endl;

    std::cout << "音频 FIFO 当前采样帧数量："
        << av_audio_fifo_size(ctx.audioFifo) << std::endl;

    std::cout << "音频 FIFO 当前剩余空间："
        << av_audio_fifo_space(ctx.audioFifo) << std::endl;

    return true;
}

//创建输出音视频流
bool createOutputStreams(TranscodeContext& ctx) {
    //创建输出视频流
    ctx.outVideoStream = avformat_new_stream(
        ctx.outputFmtCtx,
        nullptr
    );

    if (ctx.outVideoStream == nullptr)
    {
        std::cerr << "输出视频流创建失败" << std::endl;
        return false;
    }

    std::cout << "输出视频流创建成功" << std::endl;

    // 将视频编码器参数复制到输出视频流
    int ret = avcodec_parameters_from_context(
        ctx.outVideoStream->codecpar,
        ctx.videoEncoderCtx
    );

    if (ret < 0)
    {
        std::cerr << "输出视频流参数复制失败" << std::endl;
        return false;
    }

    // 设置输出视频流的初始时间基
    ctx.outVideoStream->time_base =
        ctx.videoEncoderCtx->time_base;

    std::cout << "输出视频流参数复制成功" << std::endl;
    // 创建输出音频流
    ctx.outAudioStream = avformat_new_stream(
        ctx.outputFmtCtx,
        nullptr
    );

    if (ctx.outAudioStream == nullptr)
    {
        std::cerr << "输出音频流创建失败" << std::endl;
        return false;
    }

    std::cout << "输出音频流创建成功" << std::endl;
    // 将音频编码器参数复制到输出音频流
    ret = avcodec_parameters_from_context(
        ctx.outAudioStream->codecpar,
        ctx.audioEncoderCtx
    );

    if (ret < 0)
    {
        std::cerr << "输出音频流参数复制失败" << std::endl;
        return false;
    }

    // 设置输出音频流的初始时间基
    ctx.outAudioStream->time_base =
        ctx.audioEncoderCtx->time_base;

    std::cout << "输出音频流参数复制成功" << std::endl;
    // 输出媒体流信息
    std::cout << "输出媒体流总数："
        << ctx.outputFmtCtx->nb_streams << std::endl;

    std::cout << "输出视频流索引："
        << ctx.outVideoStream->index << std::endl;

    std::cout << "输出音频流索引："
        << ctx.outAudioStream->index << std::endl;

    return true;
}
//统一释放转码任务使用的资源

//打开输出文件并初始化封装器
bool openOutput(const TranscodeConfig& config, TranscodeContext& ctx) {
    //判断输出封装格式是否需要打开文件
    if (!(ctx.outputFmtCtx->oformat->flags & AVFMT_NOFILE)) {
        // 以写入模式打开输出文件
        int ret = avio_open(
            &ctx.outputFmtCtx->pb,
            config.outputPath.c_str(),
            AVIO_FLAG_WRITE
        );

        if (ret < 0)
        {
            std::cerr << "输出文件打开失败" << std::endl;
            return false;
        }

        std::cout << "输出文件打开成功" << std::endl;
    }
    //初始化输出封装并写入文件头
    int ret = avformat_write_header(
        ctx.outputFmtCtx,
        nullptr
    );
    if (ret < 0)
    {
        std::cerr << "输出封装文件头写入失败" << std::endl;
        return false;
    }

    std::cout << "输出封装文件头写入成功" << std::endl;
    // 输出封装器确定的视频流时间基
    std::cout << "输出视频流时间基："
        << ctx.outVideoStream->time_base.num << "/"
        << ctx.outVideoStream->time_base.den << std::endl;

    // 输出封装器确定的音频流时间基
    std::cout << "输出音频流时间基："
        << ctx.outAudioStream->time_base.num << "/"
        << ctx.outAudioStream->time_base.den << std::endl;

    return true;
}

//初始化转码数据包和数据帧缓冲区
bool initBuffers(TranscodeContext& ctx) {
    //分配输入和输出数据包
    ctx.inputPacket = av_packet_alloc();
    ctx.encodedPacket = av_packet_alloc();

    //分配原始音视频帧
    ctx.decodedFrame = av_frame_alloc();

    //分配视频和音频编码输入帧
    ctx.videoFrame = av_frame_alloc();
    ctx.audioFrame = av_frame_alloc();

    // 检查所有资源是否分配成功
    if (ctx.inputPacket == nullptr ||
        ctx.encodedPacket == nullptr ||
        ctx.decodedFrame == nullptr ||
        ctx.videoFrame == nullptr ||
        ctx.audioFrame == nullptr)
    {
        std::cerr << "音视频数据包或数据帧分配失败" << std::endl;
        return false;
    }

    std::cout << "AVPacket 和 AVFrame 分配成功" << std::endl;


    // 设置音频编码输入帧参数
    ctx.audioFrame->format = ctx.audioEncoderCtx->sample_fmt;
    ctx.audioFrame->sample_rate = ctx.audioEncoderCtx->sample_rate;
    ctx.audioFrame->nb_samples = ctx.audioFrameSize;

    // 复制音频声道布局
    int ret = av_channel_layout_copy(
        &ctx.audioFrame->ch_layout,
        &ctx.audioEncoderCtx->ch_layout
    );

    if (ret < 0)
    {
        std::cerr << "音频帧声道布局复制失败" << std::endl;
        return false;
    }

    // 分配音频数据缓冲区
    ret = av_frame_get_buffer(ctx.audioFrame, 0);

    if (ret < 0)
    {
        std::cerr << "音频帧缓冲区分配失败" << std::endl;
        return false;
    }

    std::cout << "音频帧缓冲区分配成功" << std::endl;

    return true;
}

//取出编码器当前可用数据包，并写入对应的输出流
bool writeEncodedPackets(
    TranscodeContext& ctx,
    AVCodecContext* encoderCtx,
    AVStream* outputStream
)
{
    while (true)
    {
        int ret = avcodec_receive_packet(encoderCtx, ctx.encodedPacket);
        // 当前可用的数据包已取完，等待后续输入帧
        if (ret == AVERROR(EAGAIN))
        {
            return true;
        }

        // 编码器冲刷完毕，所有数据包均已取出
        if (ret == AVERROR_EOF)
        {
            return true;
        }

        if (ret < 0)
        {
            std::cerr << "接收编码数据包失败，错误码：" << ret << '\n';
            return false;
        }
        // 为缺少持续时间的视频数据包补充持续时间
        if (encoderCtx->codec_type == AVMEDIA_TYPE_VIDEO
            && ctx.encodedPacket->duration <= 0)
        {
            ctx.encodedPacket->duration = 1;
        }
        //在这里补充时间戳转换.将数据包时间戳从编码器时间基转换成输出流时间基
        av_packet_rescale_ts(
            ctx.encodedPacket,
            encoderCtx->time_base,
            outputStream->time_base
        );
        //指定数据包在输出MP4中所属的轨道
        ctx.encodedPacket->stream_index = outputStream->index;
        //将编码数据包交给封装器进行交错写入
        ret = av_interleaved_write_frame(ctx.outputFmtCtx, ctx.encodedPacket);

        if (ret < 0)
        {
            std::cerr << "写入编码数据包失败，输出流索引："
                << outputStream->index << "，错误码：" << ret << '\n';
            return false;
        }
    }


}

//处理解码后的视频帧
bool encodeVideoFrame(TranscodeContext& ctx) {
    // 获取滤镜输出端的时间基
    AVRational filterTimeBase =
        av_buffersink_get_time_base(ctx.bufferSinkCtx);

    // 检查滤镜输出帧的时间戳
    if (ctx.videoFrame->pts == AV_NOPTS_VALUE)
    {
        std::cerr << "滤镜输出视频帧缺少有效时间戳" << std::endl;
        return false;
    }

    // 将滤镜输出帧的PTS转换为编码器时间基
    ctx.videoFrame->pts = av_rescale_q(
        ctx.videoFrame->pts,
        filterTimeBase,
        ctx.videoEncoderCtx->time_base
    );

    // 转换视频帧持续时间
    ctx.videoFrame->duration = av_rescale_q(
        ctx.videoFrame->duration,
        filterTimeBase,
        ctx.videoEncoderCtx->time_base
    );

    // 设置视频帧的时间基
    ctx.videoFrame->time_base = ctx.videoEncoderCtx->time_base;
    //将转换后的视频帧发送给视频编码器
    int ret = avcodec_send_frame(
        ctx.videoEncoderCtx,
        ctx.videoFrame
    );
    if (ret < 0)
    {
        std::cerr << "视频帧发送失败，错误码："
            << ret << std::endl;
        return false;
    }
    //接收编码数据包并写入输出视频流
    if (!writeEncodedPackets(ctx, ctx.videoEncoderCtx, ctx.outVideoStream)) {
        return false;
    }
    return true;
}

//对视频进行滤镜处理并保存输出数据
bool processVideoFrame(
    TranscodeContext& ctx,
    AVFrame* inputFrame
) {
    // 设置解码帧的显示时间戳
    if (inputFrame != nullptr)
    {
        if (inputFrame->best_effort_timestamp != AV_NOPTS_VALUE)
        {
            inputFrame->pts = inputFrame->best_effort_timestamp;
        }

        if (inputFrame->pts == AV_NOPTS_VALUE)
        {
            std::cerr << "输入视频帧缺少有效时间戳" << std::endl;
            return false;
        }
    }
    //将视频发送给滤镜输入端
    int ret = av_buffersrc_add_frame_flags(
        ctx.bufferSrcCtx,
        inputFrame,
        inputFrame != nullptr ? AV_BUFFERSRC_FLAG_KEEP_REF : 0
    );
    if (ret < 0)
    {
        std::cerr << "向滤镜图发送视频帧失败，错误码："
            << ret << std::endl;
        return false;
    }

    //循环接收滤镜处理后的视频帧
    while (true)
    {
        ret = av_buffersink_get_frame(
            ctx.bufferSinkCtx,
            ctx.videoFrame
        );
        // 暂时没有更多输出帧，需要继续输入数据
        if (ret == AVERROR(EAGAIN))
        {
            return true;
        }

        // 滤镜图冲刷完成
        if (ret == AVERROR_EOF)
        {
            return true;
        }

        // 处理滤镜输出错误
        if (ret < 0)
        {
            std::cerr << "接收滤镜输出帧失败，错误码："
                << ret << std::endl;
            return false;
        }

        // 对滤镜输出帧进行编码和封装
        bool success = encodeVideoFrame(ctx);

        // 释放当前滤镜输出帧持有的数据引用
        av_frame_unref(ctx.videoFrame);

        if (!success)
        {
            std::cerr << "滤镜输出帧编码失败" << std::endl;
            return false;
        }
    }

}

//处理输入视频数据包
bool processVideoPacket(TranscodeContext& ctx) {
    //将输入视频视频数据包发送给视频解码器
    int ret = avcodec_send_packet(
        ctx.videoDecoderCtx,
        ctx.inputPacket
    );
    if (ret < 0)
    {
        std::cerr << "视频数据包发送失败，错误码："
            << ret << std::endl;
        return false;
    }
    //循环接收解码后的视频帧
    while (true) {
        ret = avcodec_receive_frame(
            ctx.videoDecoderCtx,
            ctx.decodedFrame
        );
        //当前没有更多视频帧
        if (ret == AVERROR(EAGAIN)) {
            return true;
        }
        //视频解码器冲刷完毕
        if (ret == AVERROR_EOF) {
            return true;
        }
        //处理解码错误
        if (ret < 0)
        {
            std::cerr << "视频帧解码失败，错误码："
                << ret << std::endl;
            return false;
        }

        //执行视频转换、编码和封装
        bool success = processVideoFrame(ctx, ctx.decodedFrame);
        //释放当前解码帧持有的数据引用
        av_frame_unref(ctx.decodedFrame);

        if (!success)
        {
            std::cerr << "视频帧处理失败" << std::endl;
            return false;
        }
    }
}

//处理解码后的音频帧：音频重采样和FIFO写入
bool processAudioFrame(TranscodeContext& ctx) {
    //根据第一个解码音频初始化音频PTS
    if (!ctx.audioPtsInitialized) {
        //获取输入音频流
        AVStream* audioStream = ctx.inputFmtCtx->streams[ctx.audioStreamIndex];

        //获取第一个音频帧的显示时间戳
        int64_t pts = ctx.decodedFrame->best_effort_timestamp;

        //尝试使用原始pts
        if (pts == AV_NOPTS_VALUE) {
            pts = ctx.decodedFrame->pts;
        }
        if (pts == AV_NOPTS_VALUE)
        {
            std::cerr << "首个音频帧缺少有效时间戳" << std::endl;
            return false;
        }
        //将输入音频时间戳转换成编码器时间基
        ctx.audioPts = av_rescale_q(
            pts,
            audioStream->time_base,
            ctx.audioEncoderCtx->time_base
        );
        ctx.audioPtsInitialized = true;
        std::cout << "音频编码起始PTS："
            << ctx.audioPts << std::endl;
    }
    //获取输入和输出采样率
    int inSampleRate = ctx.audioDecoderCtx->sample_rate;
    int outSampleRate = ctx.audioEncoderCtx->sample_rate;

    //获取重采样器内部延迟
    int64_t delay = swr_get_delay(ctx.swrCtx, inSampleRate);

    //计算重采样输出缓冲区所需的帧容量
    int outSamples = static_cast<int>(
        av_rescale_rnd(
            delay + ctx.decodedFrame->nb_samples,
            outSampleRate,
            inSampleRate,
            AV_ROUND_UP
        )
        );
    //重采样输出缓冲区
    uint8_t** outData = nullptr;
    int outLineSize = 0;

    //根据目标音频参数分配输出缓冲区
    int ret = av_samples_alloc_array_and_samples(
        &outData,
        &outLineSize,
        ctx.audioEncoderCtx->ch_layout.nb_channels,
        outSamples,
        ctx.audioEncoderCtx->sample_fmt,
        0
    );
    if (ret < 0)
    {
        std::cerr << "重采样输出缓冲区分配失败" << std::endl;
        return false;
    }
    //执行音频重采样
    int convertedSamples = swr_convert(
        ctx.swrCtx,
        outData,
        outSamples,
        const_cast<const uint8_t**>(ctx.decodedFrame->extended_data),
        ctx.decodedFrame->nb_samples
    );
    if (convertedSamples < 0)
    {
        std::cerr << "音频重采样失败" << std::endl;

        av_freep(&outData[0]);
        av_freep(&outData);

        return false;
    }
    //将重采样的数据写入FIFO
    int writtenSamples = av_audio_fifo_write(
        ctx.audioFifo,
        reinterpret_cast<void**>(outData),
        convertedSamples
    );

    //释放临时重采样输出缓冲区
    av_freep(&outData[0]);
    av_freep(&outData);

    // 检查 FIFO 写入结果
    if (writtenSamples != convertedSamples)
    {
        std::cerr << "音频 FIFO 数据写入失败" << std::endl;
        return false;
    }

    return true;
}

//从音频FIFO中读取完整的音频帧并进行编码
bool encodeAudioFromFifo(TranscodeContext& ctx) {
    //获取音频编码器要求的帧大小
    int frameSize = ctx.audioFrameSize;

    //当FIFO中存在完整的音频帧的时候，持续进行编码
    while (av_audio_fifo_size(ctx.audioFifo) >= frameSize) {
        //确保音频编码输入帧可写
        int ret = av_frame_make_writable(ctx.audioFrame);
        if (ret < 0)
        {
            std::cerr << "音频帧缓冲区不可写" << std::endl;
            return false;
        }
        //从FIFO中读取一个完整的音频帧
        int readSamples = av_audio_fifo_read(
            ctx.audioFifo,
            reinterpret_cast<void**>(ctx.audioFrame->extended_data),
            frameSize
        );
        if (readSamples != frameSize)
        {
            std::cerr << "从音频 FIFO 读取数据失败" << std::endl;
            return false;
        }
        //设置当前音频帧的采样数量
        ctx.audioFrame->nb_samples = readSamples;

        //设置当前音频帧的显示时间戳
        ctx.audioFrame->pts = ctx.audioPts;

        //将完整的音频帧发送给音频编码器
        ret = avcodec_send_frame(
            ctx.audioEncoderCtx,
            ctx.audioFrame
        );

        if (ret < 0)
        {
            std::cerr << "音频帧发送失败，错误码："
                << ret << std::endl;
            return false;
        }
        //成功发送后更新下一帧的pts
        ctx.audioPts += ctx.audioFrame->nb_samples;

        //接收音频编码数据包并写入音频流
        // 接收音频编码数据包并写入输出音频流
        if (!writeEncodedPackets(
            ctx,
            ctx.audioEncoderCtx,
            ctx.outAudioStream))
        {
            return false;
        }

    }

    return true;
}

//处理输入音频数据包
bool processAudioPacket(TranscodeContext& ctx) {
    //将输入音频数据包发送给音频解码器
    int ret = avcodec_send_packet(
        ctx.audioDecoderCtx,
        ctx.inputPacket
    );
    if (ret < 0)
    {
        std::cerr << "音频数据包发送失败，错误码："
            << ret << std::endl;
        return false;
    }
    //循环接收解码后的音频帧
    while (true) {
        ret = avcodec_receive_frame(
            ctx.audioDecoderCtx,
            ctx.decodedFrame
        );

        //当前没有更多音频帧，需要继续输入数据包
        if (ret == AVERROR(EAGAIN)) {
            return true;
        }
        //音频解码器冲刷完成
        if (ret == AVERROR_EOF) {
            return true;
        }
        // 处理音频解码错误
        if (ret < 0)
        {
            std::cerr << "音频帧解码失败，错误码："
                << ret << std::endl;
            return false;
        }
        //对解码后的音频帧进行重采样并写入fifo
        bool success = processAudioFrame(ctx);
        //释放当前解码帧持有的数据引用
        av_frame_unref(ctx.decodedFrame);
        if (!success)
        {
            std::cerr << "原始音频帧处理失败" << std::endl;
            return false;
        }
        //从FIFO中读取完整的音频帧并进行编码
        if (!encodeAudioFromFifo(ctx)) {
            std::cerr << "音频编码处理失败" << std::endl;
            return false;
        }

    }
}

//执行音视频转码主循环
bool transcode(TranscodeContext& ctx) {
    //统计已处理的音视频数据包数量
    int64_t videoPacketCount = 0;
    int64_t audioPacketCount = 0;

    //保存Ffmpeg函数返回值
    int ret = 0;
    std::cout << "开始执行音视频转码" << std::endl;

    //循环读取输入媒体数据包
    while ((ret = av_read_frame(
        ctx.inputFmtCtx,
        ctx.inputPacket
    )) >= 0)
    {
        //判断是否为视频数据包
        if (ctx.inputPacket->stream_index == ctx.videoStreamIndex) {
            //执行视频转码流程
            if (!processVideoPacket(ctx)) {
                std::cerr << "视频数据包处理失败" << std::endl;
                av_packet_unref(ctx.inputPacket);
                return false;
            }
            ++videoPacketCount;
        }
        //判断是否为音频数据包
        else if (ctx.inputPacket->stream_index == ctx.audioStreamIndex) {
            //执行音频转码流程
            if (!processAudioPacket(ctx)) {
                std::cerr << "音频数据包处理失败" << std::endl;
                av_packet_unref(ctx.inputPacket);
                return false;
            }
            ++audioPacketCount;
        }
        av_packet_unref(ctx.inputPacket);
    }
    // 检查是否正常读取到文件末尾
    if (ret != AVERROR_EOF)
    {
        std::cerr << "读取输入媒体数据包失败，错误码："
            << ret << std::endl;
        return false;
    }

    std::cout << "输入媒体文件读取完成" << std::endl;

    std::cout << "已处理视频数据包数量："
        << videoPacketCount << std::endl;

    std::cout << "已处理音频数据包数量："
        << audioPacketCount << std::endl;

    return true;
}

//冲刷完整的视频转码流水线
bool flushVideoPipeline(TranscodeContext& ctx) {
    std::cout << "开始冲刷视频解码器" << std::endl;
    //向视频解码器发送空数据包
    int ret = avcodec_send_packet(
        ctx.videoDecoderCtx,
        nullptr
    );
    if (ret < 0)
    {
        std::cerr << "发送视频解码器冲刷信号失败，错误码："
            << ret << std::endl;
        return false;
    }
    //循环接收视频解码器内部剩余的视频帧
    while (true) {
        ret = avcodec_receive_frame(
            ctx.videoDecoderCtx,
            ctx.decodedFrame
        );
        //视频解码器冲刷完成
        if (ret == AVERROR_EOF) {
            break;
        }
        // 处理解码器冲刷错误
        if (ret < 0)
        {
            std::cerr << "视频解码器冲刷失败，错误码："
                << ret << std::endl;
            return false;
        }
        //对剩余视频执行转换、编码和封装
        bool success = processVideoFrame(ctx, ctx.decodedFrame);

        //释放当前解码帧的数据引用
        av_frame_unref(ctx.decodedFrame);

        if (!success)
        {
            std::cerr << "剩余视频帧处理失败" << std::endl;
            return false;
        }

        std::cout << "剩余视频帧处理成功" << std::endl;
    }
    std::cout << "视频解码器冲刷完成" << std::endl;
    std::cout << "开始冲刷视频滤镜图：" << std::endl;

    //发送空视频帧，取出滤镜图内部的视频帧
    if (!processVideoFrame(ctx, nullptr)) {
        std::cerr << "视频滤镜图冲刷失败:" << std::endl;
        return false;
    }

    std::cout << "视频滤镜图冲刷成功：" << std::endl;
    std::cout << "开始冲刷视频编码器" << std::endl;
    //向视频编码器发送空视频帧
    ret = avcodec_send_frame(
        ctx.videoEncoderCtx,
        nullptr
    );
    if (ret < 0)
    {
        std::cerr << "发送视频编码器冲刷信号失败，错误码："
            << ret << std::endl;
        return false;
    }
    //接收视频编码器内部剩余的数据包并写入MP4
    if (!writeEncodedPackets(
        ctx,
        ctx.videoEncoderCtx,
        ctx.outVideoStream)) {
        std::cerr << "视频编码器冲刷失败" << std::endl;
        return false;
    }
    std::cout << "视频编码器冲刷完成" << std::endl;
    std::cout << "视频流水线冲刷完成" << std::endl;

    return true;
}

//冲刷音频解码器
bool flushAudioPipeline(TranscodeContext& ctx) {
    std::cout << "开始冲刷音频编码器" << std::endl;
    //向音频解码器发送空数据包
    int ret = avcodec_send_packet(
        ctx.audioDecoderCtx,
        nullptr
    );
    if (ret < 0)
    {
        std::cerr << "发送音频解码器冲刷信号失败" << std::endl;
        return false;
    }
    //循环接收剩余音频帧
    while (true) {
        ret = avcodec_receive_frame(
            ctx.audioDecoderCtx,
            ctx.decodedFrame
        );
        // 音频解码器冲刷完成
        if (ret == AVERROR_EOF)
        {
            break;
        }

        if (ret < 0)
        {
            std::cerr << "音频解码器冲刷失败" << std::endl;
            return false;
        }
        //对剩余音视频进程重采样并写入FIFO
        bool success = processAudioFrame(ctx);

        av_frame_unref(ctx.decodedFrame);
        if (!success)
        {
            return false;
        }

        //编码FIFO中的完整音频帧
        if (!encodeAudioFromFifo(ctx)) {
            return false;
        }
        std::cout << "音频解码器冲刷完成" << std::endl;
    }

    //开始冲刷音频采样器
    std::cout << "开始冲刷音频采样器" << std::endl;
    //获取输入和输出采样率
    int inSampleRate = ctx.audioDecoderCtx->sample_rate;
    int outSampleRate = ctx.audioEncoderCtx->sample_rate;

    while (true) {
        //计算剩余采样数据所需的输出缓冲区容量
        int outSamples = static_cast<int>(
            av_rescale_rnd(
                swr_get_delay(ctx.swrCtx, inSampleRate),
                outSampleRate,
                inSampleRate,
                AV_ROUND_UP
            )
            );
        if (outSamples <= 0) {
            break;
        }
        //分配重采样输出缓冲区
        uint8_t** outData = nullptr;
        int outLineSize = 0;

        ret = av_samples_alloc_array_and_samples(
            &outData,
            &outLineSize,
            ctx.audioEncoderCtx->ch_layout.nb_channels,
            outSamples,
            ctx.audioEncoderCtx->sample_fmt,
            0
        );
        if (ret < 0)
        {
            std::cerr << "重采样冲刷缓冲区分配失败" << std::endl;
            return false;
        }
        //传入空采样数据，取出重采样器内部剩余数据
        int convertedSamples = swr_convert(
            ctx.swrCtx,
            outData,
            outSamples,
            nullptr,
            0
        );
        if (convertedSamples < 0)
        {
            av_freep(&outData[0]);
            av_freep(&outData);

            std::cerr << "音频重采样器冲刷失败" << std::endl;
            return false;
        }
        // 没有更多可输出的采样数据
        if (convertedSamples == 0)
        {
            av_freep(&outData[0]);
            av_freep(&outData);
            break;
        }
        //将冲刷得到的数据写入FIFO
        int writtenSamples = av_audio_fifo_write(
            ctx.audioFifo,
            reinterpret_cast<void**>(outData),
            convertedSamples
        );
        av_freep(&outData[0]);
        av_freep(&outData);
        if (writtenSamples != convertedSamples)
        {
            std::cerr << "重采样剩余数据写入 FIFO 失败" << std::endl;
            return false;
        }

        std::cout << "重采样器冲刷采样帧数量："
            << convertedSamples << std::endl;
    }
    std::cout << "音频重采样器冲刷完成" << std::endl;
    //编码FIFO中剩余的完整音频帧
    if (!encodeAudioFromFifo(ctx)) {
        return false;
    }
    //获取不足一个完整编码帧的剩余采样数量
    int remainingSamples = av_audio_fifo_size(ctx.audioFifo);
    std::cout << "FIFO 剩余采样帧数量："
        << remainingSamples << std::endl;

    //处理不足一个完整编码帧的剩余采样数据
    if (remainingSamples > 0) {
        //确保音频帧缓冲区可写
        int ret = av_frame_make_writable(ctx.audioFrame);
        if (ret < 0) {
            std::cerr << "剩余音频帧缓冲区不可写" << std::endl;
            return false;
        }
        //从FIFO中读取全部剩余采样数据
        int readSamples = av_audio_fifo_read(
            ctx.audioFifo,
            reinterpret_cast<void**>(ctx.audioFrame->extended_data),
            remainingSamples
        );
        if (readSamples != remainingSamples)
        {
            std::cerr << "FIFO 剩余采样数据读取失败" << std::endl;
            return false;
        }
        //这是最后一个音频帧的实际采样帧数量
        //获取音频编码器的能力标志
        int capabilities = ctx.audioEncoderCtx->codec->capabilities;
        //判断编码器是否支持较短的末尾帧
        bool supportsSmallFrame =
            capabilities & (AV_CODEC_CAP_SMALL_LAST_FRAME |
                AV_CODEC_CAP_VARIABLE_FRAME_SIZE);

        //默认使用实际读取的采样量
        int samplesToEncode = readSamples;
        //对要求完整帧大小的编码器补充静音
        if (!supportsSmallFrame) {
            int paddingSamples = ctx.audioFrameSize - readSamples;
            ret = av_samples_set_silence(
                ctx.audioFrame->extended_data,
                readSamples,
                paddingSamples,
                ctx.audioEncoderCtx->ch_layout.nb_channels,
                ctx.audioEncoderCtx->sample_fmt
            );
            if (ret < 0)
            {
                std::cerr << "末尾音频帧静音填充失败" << std::endl;
                return false;
            }

            samplesToEncode = ctx.audioFrameSize;
        }
        // 设置实际发送给编码器的采样数量
        ctx.audioFrame->nb_samples = samplesToEncode;

        //设置音频帧时间戳
        ctx.audioFrame->pts = ctx.audioPts;

        //将最后一个音频帧发送给编码器
        ret = avcodec_send_frame(
            ctx.audioEncoderCtx,
            ctx.audioFrame
        );
        if (ret < 0)
        {
            std::cerr << "剩余音频帧发送失败" << std::endl;
            return false;
        }
        //更新时间戳
        ctx.audioPts += ctx.audioFrame->nb_samples;
        // 接收编码数据包并写入 MP4
        if (!writeEncodedPackets(
            ctx,
            ctx.audioEncoderCtx,
            ctx.outAudioStream))
        {
            return false;
        }
    }
    std::cout << "音频 FIFO 处理完成" << std::endl;

    //冲刷音频编码器
    std::cout << "开始冲刷音频编码器" << std::endl;

    //向音频编码器发送空帧
    ret = avcodec_send_frame(
        ctx.audioEncoderCtx,
        nullptr
    );
    if (ret < 0)
    {
        std::cerr << "发送音频编码器冲刷信号失败" << std::endl;
        return false;
    }
    //接收剩余编码数据包并写入MP4
    if (!writeEncodedPackets(
        ctx,
        ctx.audioEncoderCtx,
        ctx.outAudioStream
    )) {
        std::cerr << "音频编码器冲刷失败" << std::endl;
        return false;
    }

    std::cout << "音频编码器冲刷完成" << std::endl;
    std::cout << "音频流水线冲刷完成" << std::endl;

    return true;
}

//完成输出媒体文件封装
bool finishOutput(TranscodeContext& ctx) {
    //写入输出封装文件尾
    int ret = av_write_trailer(ctx.outputFmtCtx);
    if (ret < 0)
    {
        std::cerr << "输出封装文件尾写入失败，错误码："
            << ret << std::endl;
        return false;
    }

    std::cout << "输出封装文件尾写入成功" << std::endl;

    return true;
}

void cleanup(TranscodeContext& ctx) {
    // 释放音视频数据帧
    av_frame_free(&ctx.audioFrame);
    av_frame_free(&ctx.videoFrame);
    av_frame_free(&ctx.decodedFrame);

    // 释放输入和输出数据包
    av_packet_free(&ctx.encodedPacket);
    av_packet_free(&ctx.inputPacket);
    //释放音频FIFO缓冲区
    if (ctx.audioFifo != nullptr) {
        av_audio_fifo_free(ctx.audioFifo);
        ctx.audioFifo = nullptr;
    }
    //释放音频重采样上下文
    swr_free(&ctx.swrCtx);
    // 释放音视频编码器上下文
    avcodec_free_context(&ctx.audioEncoderCtx);
    avcodec_free_context(&ctx.videoEncoderCtx);

    // 释放音视频解码器上下文
    avcodec_free_context(&ctx.audioDecoderCtx);
    avcodec_free_context(&ctx.videoDecoderCtx);
    // 释放视频滤镜图及其管理的滤镜实例
    avfilter_graph_free(&ctx.filterGraph);

    // 清空滤镜输入端和输出端指针
    ctx.bufferSrcCtx = nullptr;
    ctx.bufferSinkCtx = nullptr;
    // 释放输出封装上下文
    if (ctx.outputFmtCtx != nullptr)
    {
        // 关闭已经打开的输出文件
        if (!(ctx.outputFmtCtx->oformat->flags & AVFMT_NOFILE)
            && ctx.outputFmtCtx->pb != nullptr)
        {
            avio_closep(&ctx.outputFmtCtx->pb);
        }

        avformat_free_context(ctx.outputFmtCtx);
        ctx.outputFmtCtx = nullptr;
    }

    // 清空输出媒体流指针
    ctx.outVideoStream = nullptr;
    ctx.outAudioStream = nullptr;

    // 关闭输入媒体文件并释放输入封装上下文
    avformat_close_input(&ctx.inputFmtCtx);

    std::cout << "转码任务资源释放完成" << std::endl;
}



int main(int argc, char* argv[])
{
    //当用户未输入参数或者请求帮助时，输出帮助信息
    if (argc == 1 || (argc == 2 && std::string(argv[1]) == "--help"))
    {
        printUsage();
        return 0;
    }
    //创建转码任务配置
    TranscodeConfig config;

    // 解析用户输入的命令行参数
    if (!parseArguments(argc, argv, config))
    {
        printUsage();
        return -1;
    }
    // 验证转码配置
    if (!validateConfig(config))
    {
        return -1;
    }
    // 生成视频滤镜描述字符串
    std::string videoFilterDesc = buildVideoFilterDesc(config);

    if (videoFilterDesc.empty())
    {
        return -1;
    }

    std::cout << "视频滤镜配置："
        << videoFilterDesc << std::endl;
    //创建转码任务上下文
    TranscodeContext ctx;
    std::cout << "创建转码任务上下文初始化完成" << std::endl;

    //输出文件配置信息
    std::cout << "输入文件：" << config.inputPath << std::endl;
    std::cout << "输出文件：" << config.outputPath << std::endl;
    //输出视频配置信息
    std::cout << "目标视频宽度：" << config.video.width << std::endl;
    std::cout << "目标视频高度：" << config.video.height << std::endl;
    std::cout << "目标视频帧率：" << config.video.fps << std::endl;
    std::cout << "目标视频码率：" << config.video.bitRate << std::endl;
    std::cout << "GOP大小：" << config.video.gopSize << std::endl;
    std::cout << "最大B帧数量：" << config.video.maxBFrames << std::endl;
    std::cout << "编码质量因子：" << config.video.crf << std::endl;

    std::cout << "视频编码器：" << config.video.encoderName << std::endl;
    std::cout << "音频编码器：" << config.audio.encoderName << std::endl;
    std::cout << "码率控制模式：" << config.video.rateMode << std::endl;
    std::cout << "编码速度预设：" << config.video.preset << std::endl;

    std::cout << "水平翻转："
        << (config.video.horizontalFlip ? "开启" : "关闭")
        << std::endl;
    //输出音频配置信息
    std::cout << "目标音频采样率：" << config.audio.sampleRate << std::endl;
    std::cout << "目标音频声道数：" << config.audio.channels << std::endl;
    std::cout << "目标音频码率：" << config.audio.bitRate << std::endl;



    std::cout << "音视频转码程序启动成功" << std::endl;




    // 初始化输入媒体
    if (!openInput(config, ctx))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化视频解码器
    if (!initVideoDecoder(ctx))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化音频解码器
    if (!initAudioDecoder(ctx))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化输出封装上下文
    if (!initOutput(config, ctx))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化视频编码器
    if (!initVideoEncoder(config, ctx))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化音频编码器
    if (!initAudioEncoder(config, ctx))
    {
        cleanup(ctx);
        return -1;
    }
    // 初始化视频滤镜图
    if (!initFilterGraph(ctx, videoFilterDesc))
    {
        cleanup(ctx);
        return -1;
    }
    // 初始化转码数据缓冲区
    if (!initBuffers(ctx))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化音频重采样器
    if (!initAudioResampler(ctx))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化音频 FIFO
    if (!initAudioFifo(ctx))
    {
        cleanup(ctx);
        return -1;
    }
    // 创建输出音视频流
    if (!createOutputStreams(ctx))
    {
        cleanup(ctx);
        return -1;
    }
    std::cout << "所有转码模块初始化成功" << std::endl;
    // 打开输出文件并初始化封装器
    if (!openOutput(config, ctx))
    {
        cleanup(ctx);
        return -1;
    }


    //执行音视频转码主循环
    if (!transcode(ctx)) {
        std::cerr << "音视频转码执行失败" << std::endl;
        cleanup(ctx);
        return -1;
    }

    // 冲刷视频转码流水线
    if (!flushVideoPipeline(ctx))
    {
        cleanup(ctx);
        return -1;
    }
    // 冲刷音频转码流水线
    if (!flushAudioPipeline(ctx))
    {
        cleanup(ctx);
        return -1;
    }
    // 完成输出文件封装
    if (!finishOutput(ctx))
    {
        cleanup(ctx);
        return -1;
    }

    std::cout << "主转码循环执行完成" << std::endl;
    std::cout << "输出文件：" << config.outputPath << std::endl;
    // 统一释放所有资源
    cleanup(ctx);

    return 0;
}