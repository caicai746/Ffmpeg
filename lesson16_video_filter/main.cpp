#include <iostream>
#include <string>
#include <fstream>
#include <cstdio>

extern "C"
{
    // 媒体文件解封装
#include <libavformat/avformat.h>

// 视频解码
#include <libavcodec/avcodec.h>

// 滤镜图管理
#include <libavfilter/avfilter.h>

// 滤镜输入端
#include <libavfilter/buffersrc.h>

// 滤镜输出端
#include <libavfilter/buffersink.h>

// FFmpeg 错误信息处理
#include <libavutil/error.h>

    // 像素格式描述工具
#include <libavutil/pixdesc.h>
}
//视频滤镜处理上下文
struct FilterContext {
    //输入封装上下文
    AVFormatContext* inputFmtCtx = nullptr;

    //视频解码器上下文
    AVCodecContext* videoDecoderCtx = nullptr;

    //输入视频流索引
    int videoStreamIndex = -1;

    //输入视频数据包
    AVPacket* packet = nullptr;

    //解码后的原始视频帧
    AVFrame* decodedFrame = nullptr;

    //滤镜处理后的视频帧
    AVFrame* filteredFrame = nullptr;

    //滤镜图
    AVFilterGraph* filterGraph = nullptr;

    //滤镜输入端上下文
    AVFilterContext* bufferSrcCtx = nullptr;

    //滤镜输出端上下文
    AVFilterContext* bufferSinkCtx = nullptr;
};
// 打开输入媒体文件并查找视频流
bool openInput(const std::string& inputPath, FilterContext& ctx)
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
    // 获取输入媒体流信息
    ret = avformat_find_stream_info(ctx.inputFmtCtx, nullptr);

    if (ret < 0)
    {
        std::cerr << "获取媒体流信息失败" << std::endl;
        return false;
    }

    std::cout << "获取媒体流信息成功" << std::endl;
    // 查找最合适的视频流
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

    // 输出输入视频分辨率
    std::cout << "输入视频分辨率："
        << videoStream->codecpar->width << "x"
        << videoStream->codecpar->height << std::endl;

    // 输出输入视频平均帧率
    std::cout << "输入视频帧率："
        << av_q2d(videoStream->avg_frame_rate)
        << " FPS" << std::endl;

    // 输出输入视频流时间基
    std::cout << "输入视频流时间基："
        << videoStream->time_base.num << "/"
        << videoStream->time_base.den << std::endl;

    return true;
}
// 初始化视频解码器
bool initVideoDecoder(FilterContext& ctx)
{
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

    // 设置输入视频数据包的时间基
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

//初始化视频滤镜图
bool initFilterGraph(FilterContext& ctx, const std::string filterDesc) {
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

//初始化视频处理缓冲区
bool initBuffers(FilterContext& ctx) {
    //分配输入视频数据包
    ctx.packet = av_packet_alloc();

    //分配解码后的视频帧
    ctx.decodedFrame = av_frame_alloc();

    //分配滤镜处理后的视频帧
    ctx.filteredFrame = av_frame_alloc();

    if (ctx.packet == nullptr ||
        ctx.decodedFrame == nullptr ||
        ctx.filteredFrame == nullptr)
    {
        std::cerr << "数据包或视频帧分配失败" << std::endl;
        return false;
    }

    std::cout << "视频处理缓冲区分配成功" << std::endl;

    return true;
}


//将滤镜处理后的视频帧写入文件
bool processFilteredFrame(FilterContext& ctx, std::ofstream& outFile) {
    //获取滤镜处理后的视频帧
    const AVFrame* frame = ctx.filteredFrame;
    // 检查输出像素格式
    if (frame->format != AV_PIX_FMT_YUV420P)
    {
        std::cerr << "视频帧像素格式不是YUV420P" << std::endl;
        return false;
    }

    // 获取实际图像宽度和高度
    int width = frame->width;
    int height = frame->height;
    //设置Y、U、V三个平面的宽度
    int planeWidths[3] = {
        width,
        (width + 1) / 2,
        (width + 1) / 2,
    };
    //设置Y、U、V三个平面的高度
    int planeHeights[3] = {
        height,
        (height + 1) / 2,
        (height + 1) / 2,
    };
    // 依次写入 Y、U、V 三个平面
    for (int plane = 0; plane < 3; ++plane)
    {
        // 遍历当前平面的每一行
        for (int y = 0; y < planeHeights[plane]; ++y)
        {
            // 获取当前行的起始地址
            const uint8_t* row =
                frame->data[plane] + y * frame->linesize[plane];

            // 写入当前行的有效像素数据
            outFile.write(
                reinterpret_cast<const char*>(row),
                planeWidths[plane]
            );
        }
    }

    // 检查文件写入状态
    if (!outFile)
    {
        std::cerr << "视频帧写入文件失败" << std::endl;
        return false;
    }

    return true;
}

//对视频进行滤镜处理并保存输出数据
bool filterVideoFrame(
    FilterContext& ctx,
    std::ofstream& outFile,
    AVFrame* inputFrame
) {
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
            ctx.filteredFrame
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

        // 将滤镜处理后的视频帧写入YUV文件
        bool success = processFilteredFrame(ctx, outFile);

        //释放当前滤镜输出帧持有的数据引用
        av_frame_unref(ctx.filteredFrame);

        if (!success)
        {
            std::cerr << "滤镜输出帧处理失败" << std::endl;
            return false;
        }
    }

}

//解码视频数据包并进行滤镜处理
bool decodeVideoPacket(
    FilterContext& ctx,
    std::ofstream& outFile,
    const AVPacket* packet
)
{
    //将视频数据包发送给解码器
    int ret = avcodec_send_packet(ctx.videoDecoderCtx, packet);
    if (ret < 0)
    {
        std::cerr << "视频数据包发送失败，错误码："
            << ret << std::endl;
        return false;
    }
    //循环接收解码后的视频帧
    while (true) {
        ret = avcodec_receive_frame(ctx.videoDecoderCtx, ctx.decodedFrame);
        // 当前没有更多视频帧，需要继续输入数据包
        if (ret == AVERROR(EAGAIN))
        {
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
        //将解码后的视频进行滤镜处理
        bool success = filterVideoFrame(ctx, outFile, ctx.decodedFrame);
        //释放当前解码帧持有的数据引用
        av_frame_unref(ctx.decodedFrame);
        if (!success)
        {
            std::cerr << "视频帧滤镜处理失败" << std::endl;
            return false;
        }
    }
}

//执行完整的视频滤镜处理循环
bool processVideo(FilterContext& ctx, const std::string& outputPath) {
    // 以二进制模式打开输出文件
    std::ofstream outFile(outputPath, std::ios::binary);

    if (!outFile.is_open())
    {
        std::cerr << "输出YUV文件打开失败" << std::endl;
        return false;
    }

    std::cout << "输出YUV文件打开成功" << std::endl;

    // 统计已处理的视频数据包数量
    int64_t videoPacketCount = 0;

    int ret = 0;

    //循环读取输入媒体数据包
    while ((ret = av_read_frame(ctx.inputFmtCtx, ctx.packet)) >= 0) {
        //判断是否属于视频流
        if (ctx.packet->stream_index == ctx.videoStreamIndex) {
            //执行视频解码
            if (!decodeVideoPacket(ctx, outFile, ctx.packet))
            {
                av_packet_unref(ctx.packet);

                std::cerr << "视频数据包处理失败" << std::endl;
                return false;
            }
            ++videoPacketCount;
        }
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

    std::cout << "已处理视频数据包数量："
        << videoPacketCount << std::endl;

    std::cout << "开始冲刷视频解码器" << std::endl;

    // 发送空数据包，取出解码器内部剩余的视频帧
    if (!decodeVideoPacket(ctx, outFile, nullptr))
    {
        std::cerr << "视频解码器冲刷失败" << std::endl;
        return false;
    }

    std::cout << "视频解码器冲刷完成" << std::endl;
    std::cout << "开始冲刷视频滤镜图" << std::endl;

    // 发送空视频帧，取出滤镜图内部剩余的数据
    if (!filterVideoFrame(ctx, outFile, nullptr))
    {
        std::cerr << "视频滤镜图冲刷失败" << std::endl;
        return false;
    }

    std::cout << "视频滤镜图冲刷完成" << std::endl;
    // 关闭输出文件
    outFile.close();

    if (!outFile)
    {
        std::cerr << "关闭输出文件失败" << std::endl;
        return false;
    }

    std::cout << "输出YUV文件写入完成" << std::endl;

    return true;
}
// 统一释放视频滤镜处理资源
void cleanup(FilterContext& ctx)
{
    // 释放视频帧
    av_frame_free(&ctx.filteredFrame);
    av_frame_free(&ctx.decodedFrame);

    // 释放数据包
    av_packet_free(&ctx.packet);

    // 释放滤镜图及其管理的滤镜实例
    avfilter_graph_free(&ctx.filterGraph);

    // 清空滤镜输入端和输出端指针
    ctx.bufferSrcCtx = nullptr;
    ctx.bufferSinkCtx = nullptr;

    // 释放视频解码器上下文
    avcodec_free_context(&ctx.videoDecoderCtx);

    // 关闭输入媒体文件
    avformat_close_input(&ctx.inputFmtCtx);

    std::cout << "视频滤镜处理资源释放完成" << std::endl;
}
int main()
{
    // 设置输出YUV文件路径
    std::string outputPath = "output.yuv";
    std::cout << "视频滤镜处理程序启动成功" << std::endl;

    //设置输入视频文件路径
    std::string inputPath =
        "../lesson14_transcode/test_output.mp4";
    //设置滤镜描述字符串
    std::string filterDesc =
        "scale=320:180,fps=15,hflip";
    //创建视频滤镜处理上下文
    FilterContext ctx;


    std::cout << "输入文件：" << inputPath << std::endl;
    std::cout << "滤镜配置：" << filterDesc << std::endl;
    std::cout << "视频滤镜处理上下文初始化完成" << std::endl;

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

    // 初始化视频滤镜图
    if (!initFilterGraph(ctx, filterDesc))
    {
        cleanup(ctx);
        return -1;
    }

    // 初始化视频处理缓冲区
    if (!initBuffers(ctx))
    {
        cleanup(ctx);
        return -1;
    }
    // 执行视频滤镜处理
    if (!processVideo(ctx, outputPath))
    {
        cleanup(ctx);
        return -1;
    }

    std::cout << "视频滤镜处理循环执行完成" << std::endl;
    std::cout << "所有视频滤镜处理模块初始化成功" << std::endl;

    // 统一释放资源
    cleanup(ctx);

    return 0;
}