#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <iomanip>
extern "C"
{
    // 媒体文件解封装
#include <libavformat/avformat.h>

// 视频解码
#include <libavcodec/avcodec.h>

// 视频帧相关定义
#include <libavutil/frame.h>

// FFmpeg 错误信息处理
#include <libavutil/error.h>
}

//视频分析上下文
struct AnalysisContext {
    //输入封装上下文
    AVFormatContext* inputFmtCtx = nullptr;

    //视频解码器上下文
    AVCodecContext* videoDecoderCtx = nullptr;

    //输入视频流索引
    int videoStreamIndex = -1;

    //输入压缩数据包
    AVPacket* packet = nullptr;

    //解码后的视频帧
    AVFrame* frame = nullptr;
};

//关键帧信息
struct KeyFrameInfo {
    int64_t frameIndex = 0;//视频帧序号，从0开始
    int64_t pts = AV_NOPTS_VALUE;//关键帧时间戳
};

//GOP统计信息
struct GopInfo {
    int64_t startFrameIndex = 0;//起始关键帧序号
    int64_t nextFrameIndex = 0;//下一个关键帧序号
    int64_t frameCount = 0;//GOP包含的帧数
    double durationSeconds = -1.0;//GOP包含的时间间隔

};
//视频分析结果
struct AnalysisResult {
    int64_t totalFrames = 0;//视频帧总帧数
    int64_t iFrames = 0;//I帧数量
    int64_t pFrames = 0;//P帧数量
    int64_t bFrames = 0;//B帧数量
    int64_t otherFrames = 0;//其他帧数量

    //保存所有关键帧信息
    std::vector<KeyFrameInfo> keyFrames;

    //保存所有GOP统计信息
    std::vector<GopInfo> gops;

};

//打开输入媒体文件并查找数据流
bool openInput(const std::string& inputPath, AnalysisContext& ctx)
{
    // 打开输入媒体文件
    int ret = avformat_open_input(
        &ctx.inputFmtCtx,
        inputPath.c_str(),
        nullptr,
        nullptr
    );

    if (ret < 0)
    {
        std::cerr << "输入媒体文件打开失败" << std::endl;
        return false;
    }

    std::cout << "输入媒体文件打开成功" << std::endl;

    //获取输入媒体流信息
    ret = avformat_find_stream_info(ctx.inputFmtCtx, nullptr);
    if (ret < 0)
    {
        std::cerr << "获取媒体流信息失败" << std::endl;
        return false;
    }

    std::cout << "获取媒体流信息成功" << std::endl;
    //查找最合适的视频流
    ctx.videoStreamIndex = av_find_best_stream(
        ctx.inputFmtCtx,
        AVMEDIA_TYPE_VIDEO,
        -1,
        -1,
        nullptr,
        0
    );

    if (ctx.videoStreamIndex < 0)
    {
        std::cerr << "未找到视频流" << std::endl;
        return false;
    }

    std::cout << "视频流索引："
        << ctx.videoStreamIndex << std::endl;
    // 获取输入视频流
    AVStream* videoStream =
        ctx.inputFmtCtx->streams[ctx.videoStreamIndex];

    // 输出视频编码格式
    std::cout << "视频编码格式："
        << avcodec_get_name(videoStream->codecpar->codec_id)
        << std::endl;

    // 输出视频分辨率
    std::cout << "视频分辨率："
        << videoStream->codecpar->width << "x"
        << videoStream->codecpar->height << std::endl;

    // 输出视频平均帧率
    std::cout << "视频平均帧率："
        << av_q2d(videoStream->avg_frame_rate)
        << " FPS" << std::endl;

    return true;
}

//初始化视频解码器
bool initVideoDecoder(AnalysisContext& ctx) {
    // 获取输入视频流
    AVStream* videoStream =
        ctx.inputFmtCtx->streams[ctx.videoStreamIndex];

    // 根据输入视频编码格式查找解码器
    const AVCodec* decoder =
        avcodec_find_decoder(videoStream->codecpar->codec_id);

    if (decoder == nullptr)
    {
        std::cerr << "未找到对应的视频解码器" << std::endl;
        return false;
    }

    std::cout << "视频解码器查找成功" << std::endl;
    std::cout << "视频解码器名称：" << decoder->name << std::endl;
    // 分配视频解码器上下文
    ctx.videoDecoderCtx = avcodec_alloc_context3(decoder);

    if (ctx.videoDecoderCtx == nullptr)
    {
        std::cerr << "视频解码器上下文分配失败" << std::endl;
        return false;
    }
    // 将输入视频流编码参数复制到解码器上下文
    int ret = avcodec_parameters_to_context(
        ctx.videoDecoderCtx,
        videoStream->codecpar
    );

    if (ret < 0)
    {
        std::cerr << "视频解码器参数复制失败" << std::endl;
        return false;
    }

    // 设置输入数据包的时间基
    ctx.videoDecoderCtx->pkt_timebase = videoStream->time_base;
    // 打开视频解码器
    ret = avcodec_open2(ctx.videoDecoderCtx, decoder, nullptr);

    if (ret < 0)
    {
        std::cerr << "视频解码器打开失败" << std::endl;
        return false;
    }

    std::cout << "视频解码器初始化成功" << std::endl;

    return true;
}

// 初始化数据包和视频帧
bool initBuffers(AnalysisContext& ctx)
{
    // 分配输入压缩数据包
    ctx.packet = av_packet_alloc();

    // 分配解码后的视频帧
    ctx.frame = av_frame_alloc();

    if (ctx.packet == nullptr || ctx.frame == nullptr)
    {
        std::cerr << "数据包或视频帧分配失败" << std::endl;
        return false;
    }

    std::cout << "数据包和视频帧分配成功" << std::endl;

    return true;
}


//分析解码后的视频帧
void analyzeFrame(const AVFrame* frame, AnalysisResult& result) {
    //记录当前视频帧序号
    int64_t frameIndex = result.totalFrames;

    switch (frame->pict_type)
    {
    case AV_PICTURE_TYPE_I:
        ++result.iFrames;
        break;

    case AV_PICTURE_TYPE_P:
        ++result.pFrames;
        break;

    case AV_PICTURE_TYPE_B:
        ++result.bFrames;
        break;

    default:
        ++result.otherFrames;
        break;
    }
    if (frame->flags & AV_FRAME_FLAG_KEY) {
        //创建关键帧信息对象
        KeyFrameInfo keyFrame;

        //保存当前关键帧序号
        keyFrame.frameIndex = frameIndex;

        //保存当前关键帧显示的时间戳
        keyFrame.pts = frame->best_effort_timestamp;

        //将关键帧信息添加到容器
        result.keyFrames.push_back(keyFrame);
    }
    //累加视频总帧数
    ++result.totalFrames;
}

//解码视频数据包并分析视频帧
bool decodeVideoPacket(
    AnalysisContext& ctx,
    AnalysisResult& result,
    const AVPacket* packet
) {
    //将视频数据包发送给解码器
    int ret = avcodec_send_packet(
        ctx.videoDecoderCtx,
        packet
    );

    if (ret < 0)
    {
        std::cerr << "视频数据包发送失败，错误码："
            << ret << std::endl;
        return false;
    }
    //循环接收解码后的视频帧
    while (true)
    {
        ret = avcodec_receive_frame(
            ctx.videoDecoderCtx,
            ctx.frame
        );
        //当前没有更多视频帧，需要继续数据数据包
        if (ret == AVERROR(EAGAIN)) {
            return true;
        }
        // 视频解码器冲刷完成
        if (ret == AVERROR_EOF)
        {
            return true;
        }
        // 处理视频解码错误
        if (ret < 0)
        {
            std::cerr << "视频帧解码失败，错误码："
                << ret << std::endl;
            return false;
        }
        // 分析当前视频帧
        analyzeFrame(ctx.frame, result);

        // 释放当前视频帧持有的数据引用
        av_frame_unref(ctx.frame);
    }

}

//分析整个视频文件
bool analyzeVideo(AnalysisContext& ctx, AnalysisResult& result) {
    int ret = 0;
    //循环读取输入媒体数据包
    while ((ret = av_read_frame(ctx.inputFmtCtx, ctx.packet)) >= 0)
    {
        //判断当前数据包属于视频流
        if (ctx.packet->stream_index == ctx.videoStreamIndex)
        {
            //解码视频数据包并统计视频帧信息
            if (!decodeVideoPacket(ctx, result, ctx.packet)) {
                av_packet_unref(ctx.packet);

                std::cerr << "视频数据包分析失败" << std::endl;
                return false;
            }
        }
        // 释放当前数据包持有的数据引用
        av_packet_unref(ctx.packet);
    }
    // 判断是否正常读取到文件末尾
    if (ret != AVERROR_EOF)
    {
        std::cerr << "读取媒体数据包失败，错误码："
            << ret << std::endl;
        return false;
    }

    std::cout << "输入媒体文件读取完成" << std::endl;
    // 记录冲刷前的视频帧数量
    int64_t framesBeforeFlush = result.totalFrames;

    std::cout << "开始冲刷视频解码器" << std::endl;

    // 发送空数据包，取出解码器内部剩余的视频帧
    if (!decodeVideoPacket(ctx, result, nullptr))
    {
        std::cerr << "视频解码器冲刷失败" << std::endl;
        return false;
    }

    // 输出冲刷得到的视频帧数量
    std::cout << "冲刷得到的视频帧数量："
        << result.totalFrames - framesBeforeFlush
        << std::endl;

    std::cout << "视频解码器冲刷完成" << std::endl;
    return true;

}

//分析GOP结构
void analyzeGop(const AnalysisContext& ctx, AnalysisResult& result) {
    //获取输入视频流
    AVStream* videoStream =
        ctx.inputFmtCtx->streams[ctx.videoStreamIndex];

    //获取视频流时间基
    AVRational timeBase = videoStream->time_base;

    //清空之前的GOP统计结果
    result.gops.clear();

    //遍历相邻的2个关键帧
    for (std::size_t i = 1;i < result.keyFrames.size();++i) {
        //获取前一个关键帧和当前关键帧
        const KeyFrameInfo& previous = result.keyFrames[i - 1];
        const KeyFrameInfo& current = result.keyFrames[i];

        //创建GOP信息对象
        GopInfo gop;

        //保存2个关键帧的序号
        gop.startFrameIndex = previous.frameIndex;
        gop.nextFrameIndex = current.frameIndex;

        //计算GOP包含的帧数
        gop.frameCount = current.frameIndex - previous.frameIndex;

        //检查2个关键帧的时间戳是否有效
        if (previous.pts != AV_NOPTS_VALUE && current.pts != AV_NOPTS_VALUE) {
            //计算GOP时间间隔，单位是秒
            gop.durationSeconds = (current.pts - previous.pts) * av_q2d(timeBase);
        }
        result.gops.push_back(gop);
    }
    std::cout << "GOP 结构分析完成" << std::endl;

    std::cout << "已统计关键帧间隔数量："
        << result.gops.size() << std::endl;
}

//输出视频帧与GOP统计报告
void printReport(const AnalysisResult& result) {
    std::cout << "\n===== 视频帧统计报告 =====" << std::endl;

    // 计算每帧对应的百分比，避免总帧数为0时发生除零错误
    double percent = 0.0;

    if (result.totalFrames > 0)
    {
        percent = 100.0 / result.totalFrames;
    }

    // 设置小数输出精度为两位
    std::cout << std::fixed << std::setprecision(2);

    std::cout << "视频总帧数：" << result.totalFrames << std::endl;

    std::cout << "I帧数量：" << result.iFrames
        << "，占比：" << result.iFrames * percent
        << "%" << std::endl;

    std::cout << "P帧数量：" << result.pFrames
        << "，占比：" << result.pFrames * percent
        << "%" << std::endl;

    std::cout << "B帧数量：" << result.bFrames
        << "，占比：" << result.bFrames * percent
        << "%" << std::endl;

    std::cout << "其他帧数量：" << result.otherFrames << std::endl;

    std::cout << "关键帧数量：" << result.keyFrames.size() << std::endl;
    std::cout << "\n===== GOP 统计报告 =====" << std::endl;

    // 计算末尾 GOP 的帧数，兼顾只有一个关键帧的情况
    if (!result.keyFrames.empty())
    {
        int64_t lastGopFrames =
            result.totalFrames - result.keyFrames.back().frameIndex;

        std::cout << "末尾 GOP 大小："
            << lastGopFrames << " 帧" << std::endl;
    }

    // 检查是否存在相邻关键帧间隔
    if (result.gops.empty())
    {
        std::cout << "没有可统计的关键帧间隔" << std::endl;
        return;
    }

    // 初始化 GOP 统计变量
    int64_t minGop = result.gops.front().frameCount;
    int64_t maxGop = result.gops.front().frameCount;
    int64_t totalGopFrames = 0;

    // 用于计算 GOP 平均时间间隔
    double totalDuration = 0.0;
    int validDurationCount = 0;
    // 遍历 GOP 统计结果
    for (const GopInfo& gop : result.gops)
    {
        // 更新最小和最大 GOP 大小
        minGop = std::min(minGop, gop.frameCount);
        maxGop = std::max(maxGop, gop.frameCount);

        // 累加 GOP 帧数
        totalGopFrames += gop.frameCount;

        // 统计具有有效时间间隔的 GOP
        if (gop.durationSeconds >= 0.0)
        {
            totalDuration += gop.durationSeconds;
            ++validDurationCount;
        }
    }
    // 计算平均 GOP 大小
    double avgGop =
        static_cast<double>(totalGopFrames) / result.gops.size();

    std::cout << "关键帧间隔数量：" << result.gops.size() << std::endl;
    std::cout << "最小 GOP 大小：" << minGop << " 帧" << std::endl;
    std::cout << "最大 GOP 大小：" << maxGop << " 帧" << std::endl;
    std::cout << "平均 GOP 大小：" << avgGop << " 帧" << std::endl;

    // 计算平均 GOP 时间间隔
    if (validDurationCount > 0)
    {
        double avgDuration = totalDuration / validDurationCount;

        std::cout << "平均 GOP 时间间隔："
            << avgDuration << " 秒" << std::endl;
    }

}
// 统一释放视频分析资源
void cleanup(AnalysisContext& ctx)
{
    // 释放视频帧
    av_frame_free(&ctx.frame);

    // 释放数据包
    av_packet_free(&ctx.packet);

    // 释放视频解码器上下文
    avcodec_free_context(&ctx.videoDecoderCtx);

    // 关闭输入媒体文件
    avformat_close_input(&ctx.inputFmtCtx);

    std::cout << "视频分析资源释放完成" << std::endl;
}
int main() {
    std::cout << "视频帧与GOP分析程序启动成功" << std::endl;
    //设置输入媒体文件路径
    std::string inputPath = "../lesson14_transcode/test_output.mp4";

    //创建视频分析上下文
    AnalysisContext ctx;

    //创建视频分析结果对象
    AnalysisResult result;

    std::cout << "输入文件：" << inputPath << std::endl;
    std::cout << "视频流索引：" << ctx.videoStreamIndex << std::endl;
    std::cout << "当前统计帧数：" << result.totalFrames << std::endl;
    std::cout << "视频分析上下文初始化完成" << std::endl;


    // 初始化输入媒体
    if (!openInput(inputPath, ctx))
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

    // 初始化数据包和视频帧
    if (!initBuffers(ctx))
    {
        cleanup(ctx);
        return -1;
    }
    // 执行视频分析
    if (!analyzeVideo(ctx, result))
    {
        cleanup(ctx);
        return -1;
    }
    // 分析 GOP 结构
    analyzeGop(ctx, result);

    // 输出完整统计报告
    printReport(result);

    // 统一释放资源
    cleanup(ctx);

    return 0;
}
