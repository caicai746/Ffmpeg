#include <iostream>
#include <fstream>
#include <cerrno>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}
//将一帧RGB24图像逐行写入文件
bool writeRGB24(std::ofstream& output, AVFrame* frame) {
    //计算每行有效像素的字节数
    int rowBytes = frame->width * 3;
    //逐行写入RGB图像数据
    for (int y = 0;y < frame->height;++y) {
        output.write(
            reinterpret_cast<const char*>(
                frame->data[0] + y * frame->linesize[0]
                ),
            rowBytes
        );
    }
    return static_cast<bool>(output);
}
int main() {
    AVFormatContext* formatCtx = nullptr;
    int ret = avformat_open_input(
        &formatCtx,
        "../lesson05_ffmpeg/test.mp4",
        nullptr,
        nullptr
    );
    if (ret < 0) {
        std::cerr << "打开媒体文件失败\n";
        return 1;
    }
    ret = avformat_find_stream_info(formatCtx, nullptr);
    if (ret < 0) {
        std::cerr << "获取媒体流信息失败\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    //遍历媒体流，查找视频流
    int videoIndex = -1;
    for (unsigned int i = 0;i < formatCtx->nb_streams;++i) {

        if (formatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            videoIndex = i;
            break;
        }
    }
    if (videoIndex == -1) {
        std::cerr << "未找到视频流\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "视频流索引:" << videoIndex << '\n';
    //获取视频编码参数
    AVCodecParameters* codecpar =
        formatCtx->streams[videoIndex]->codecpar;
    //根据编码格式查找解码器
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        std::cerr << "未找到视频解码器\n";
        avformat_close_input(&formatCtx);
        return 1;
    }

    std::cout << "视频解码器:" << decoder->name << '\n';
    //创建解码器上下文并复制参数
    AVCodecContext* codecCtx = avcodec_alloc_context3(decoder);
    if (!codecCtx) {
        std::cerr << "分配解码器上下文失败\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    //将视频编码参数复制到解码器上下文
    ret = avcodec_parameters_to_context(codecCtx, codecpar);
    if (ret < 0) {
        std::cerr << "复制视频编码参数失败\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    //初始化并打开视频解码器
    ret = avcodec_open2(codecCtx, decoder, nullptr);
    if (ret < 0) {
        std::cerr << "打开视频解码器失败\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    // 输出输入视频的分辨率和像素格式
    std::cout << "输入视频宽度：" << codecCtx->width << '\n';
    std::cout << "输入视频高度：" << codecCtx->height << '\n';

    const char* pixelFormatName =
        av_get_pix_fmt_name(codecCtx->pix_fmt);

    std::cout << "输入像素格式："
        << (pixelFormatName ? pixelFormatName : "未知")
        << '\n';
    //获取输入视频参数
    const int srcWidth = codecCtx->width;
    const int srcHeight = codecCtx->height;
    const AVPixelFormat srcPixFmt = codecCtx->pix_fmt;
    //设置输出视频的分辨率和像素格式
    const int dstWidth = 320;
    const int dstHeight = 240;
    const AVPixelFormat dstFormat = AV_PIX_FMT_RGB24;
    //创建视频像素格式转换与图像缩放上下文
    SwsContext* swsCtx = sws_getContext(
        srcWidth,
        srcHeight,
        srcPixFmt,

        dstWidth,
        dstHeight,
        dstFormat,

        SWS_BILINEAR,
        nullptr,
        nullptr,
        nullptr
    );
    // 检查视频转换上下文是否创建成功
    if (!swsCtx) {
        std::cerr << "创建视频转换上下文失败\n";

        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }

    std::cout << "视频转换上下文创建成功\n";
    // 输出目标视频参数
    std::cout << "输出视频宽度：" << dstWidth << '\n';
    std::cout << "输出视频高度：" << dstHeight << '\n';

    std::cout << "输出像素格式："
        << av_get_pix_fmt_name(dstFormat) << '\n';
    AVFrame* dstFrame = av_frame_alloc();
    if (!dstFrame) {
        std::cerr << "分配输出视频帧失败\n";

        sws_freeContext(swsCtx);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }
    // 设置输出视频帧的宽度、高度和像素格式
    dstFrame->width = dstWidth;
    dstFrame->height = dstHeight;
    dstFrame->format = dstFormat;
    // 分配图像缓冲区，采用32字节内存对齐
    ret = av_frame_get_buffer(dstFrame, 32);
    if (ret < 0) {
        std::cerr << "分配输出图像缓冲区失败\n";

        av_frame_free(&dstFrame);
        sws_freeContext(swsCtx);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }

    std::cout << "输出图像缓冲区分配成功\n";

    //计算RGB24图像的有效数据大小
    int imageSize = dstWidth * dstHeight * 3;
    //输出图像缓冲区信息
    std::cout << "输出图像有效数据大小："
        << imageSize << " 字节\n";

    std::cout << "输出图像行跨度："
        << dstFrame->linesize[0] << " 字节\n";
    //分配编码数据包和解码视频帧
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    if (!packet || !frame) {
        std::cerr << "分配数据包或视频帧失败\n";

        av_packet_free(&packet);
        av_frame_free(&frame);
        av_frame_free(&dstFrame);
        sws_freeContext(swsCtx);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }
    std::cout << "数据包和视频帧分配成功\n";

    //统计视频数据包和解码帧数量
    int videoPacketCount = 0;
    int frameCount = 0;
    //统计成功转换的视频帧数量
    int cnvertedFrameCount = 0;
    // 创建RGB视频输出文件
    std::ofstream output("output.rgb", std::ios::binary);
    if (!output) {
        std::cerr << "创建RGB输出文件失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        av_frame_free(&dstFrame);
        sws_freeContext(swsCtx);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }

    std::cout << "RGB输出文件创建成功\n";
    //循环读取媒体数据包
    while ((ret = av_read_frame(formatCtx, packet)) >= 0) {
        //筛选视频数据包
        if (packet->stream_index == videoIndex) {
            ++videoPacketCount;
            ret = avcodec_send_packet(codecCtx, packet);
            if (ret < 0) {
                std::cerr << "发送视频数据包失败\n";
                av_packet_unref(packet);
                break;
            }
            while (true) {
                ret = avcodec_receive_frame(codecCtx, frame);
                // 当前没有更多可接收的视频帧
                if (ret == AVERROR(EAGAIN) ||
                    ret == AVERROR_EOF) {
                    break;
                }
                if (ret < 0) {
                    std::cerr << "视频解码失败\n";

                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    av_frame_free(&dstFrame);
                    sws_freeContext(swsCtx);
                    avcodec_free_context(&codecCtx);
                    avformat_close_input(&formatCtx);

                    return 1;
                }
                ++frameCount;

                std::cout << "解码视频帧：" << frameCount
                    << "，宽度：" << frame->width
                    << "，高度：" << frame->height
                    << '\n';
                //确保输出视频帧的缓冲区可写
                ret = av_frame_make_writable(dstFrame);
                if (ret < 0) {
                    std::cerr << "输出视频帧缓冲区不可写\n";

                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    av_frame_free(&dstFrame);
                    sws_freeContext(swsCtx);
                    avcodec_free_context(&codecCtx);
                    avformat_close_input(&formatCtx);

                    return 1;
                }
                //执行视频像素格式转换与图像缩放
                ret = sws_scale(
                    swsCtx,
                    frame->data,
                    frame->linesize,
                    0,
                    frame->height,
                    dstFrame->data,
                    dstFrame->linesize
                );
                // 检查输出图像是否完整
                if (ret != dstHeight) {
                    std::cerr << "视频转换失败或输出图像不完整\n";

                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    av_frame_free(&dstFrame);
                    sws_freeContext(swsCtx);
                    avcodec_free_context(&codecCtx);
                    avformat_close_input(&formatCtx);

                    return 1;
                }
                ++cnvertedFrameCount;
                if (!writeRGB24(output, dstFrame)) {
                    std::cerr << "写入RGB视频帧失败\n";

                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    av_frame_free(&dstFrame);
                    sws_freeContext(swsCtx);
                    avcodec_free_context(&codecCtx);
                    avformat_close_input(&formatCtx);

                    return 1;
                }
                std::cout << "转换成功，第：" << cnvertedFrameCount
                    << " 帧，输出行数：" << ret
                    << '\n';
                av_frame_unref(frame);
            }
        }
        av_packet_unref(packet);
    }
    // 判断媒体文件是否正常读取结束
    if (ret == AVERROR_EOF) {

        std::cout << "媒体文件读取结束，开始冲刷视频解码器\n";
        ret = avcodec_send_packet(codecCtx, nullptr);
        if (ret < 0) {
            std::cerr << "冲刷视频解码器失败\n";

            av_frame_free(&frame);
            av_packet_free(&packet);
            av_frame_free(&dstFrame);
            sws_freeContext(swsCtx);
            avcodec_free_context(&codecCtx);
            avformat_close_input(&formatCtx);

            return 1;
        }
        while (true) {
            ret = avcodec_receive_frame(codecCtx, frame);
            // 解码器冲刷完成
            if (ret == AVERROR_EOF) {
                break;
            }
            if (ret < 0) {
                std::cerr << "接收剩余视频帧失败\n";
                break;
            }
            ++frameCount;
            // 确保输出视频帧缓冲区可写
            ret = av_frame_make_writable(dstFrame);

            if (ret < 0) {
                std::cerr << "输出视频帧缓冲区不可写\n";
                break;
            }

            // 执行像素格式转换与图像缩放
            ret = sws_scale(
                swsCtx,
                frame->data,
                frame->linesize,
                0,
                frame->height,
                dstFrame->data,
                dstFrame->linesize
            );

            // 检查转换结果
            if (ret != dstHeight) {
                std::cerr << "剩余视频帧转换失败\n";
                ret = AVERROR(EIO);
                break;
            }
            // 将转换后的RGB数据写入文件
            if (!writeRGB24(output, dstFrame)) {
                std::cerr << "写入剩余视频帧失败\n";
                ret = AVERROR(EIO);
                break;
            }
            ++cnvertedFrameCount;
            std::cout << "冲刷并转换视频帧："
                << cnvertedFrameCount << '\n';

            // 释放当前视频帧的引用
            av_frame_unref(frame);
        }

    }
    std::cout << "视频数据包总数：" << videoPacketCount << '\n';
    std::cout << "解码视频帧总数：" << frameCount << '\n';
    std::cout << "成功转换视频帧总数："
        << cnvertedFrameCount << '\n';
    // 关闭RGB输出文件
    output.close();

    // 检查文件关闭及写入状态
    bool writeSuccess = static_cast<bool>(output);

    if (writeSuccess) {
        std::cout << "RGB文件写入完成\n";
    }
    else {
        std::cerr << "RGB文件写入失败\n";
    }
    // 释放所有资源
    av_frame_free(&frame);
    av_packet_free(&packet);
    av_frame_free(&dstFrame);
    sws_freeContext(swsCtx);
    avcodec_free_context(&codecCtx);
    avformat_close_input(&formatCtx);

    return ret == AVERROR_EOF && writeSuccess ? 0 : 1;

}