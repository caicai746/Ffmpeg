#include <iostream>
#include <fstream>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/opt.h>
}
bool readYUV420P(std::ifstream& input, AVFrame* frame) {
    //逐行读取Y平面
    for (int y = 0;y < frame->height;++y) {
        input.read(
            reinterpret_cast<char*>(
                frame->data[0] + y * frame->linesize[0]
                ),
            frame->width
        );
        if (!input) {
            return false;
        }
    }
    //逐行读取U、V平面
    for (int plane = 1;plane <= 2;++plane) {
        for (int y = 0;y < frame->height / 2;++y) {
            input.read(reinterpret_cast<char*>(frame->data[plane] + y * frame->linesize[plane]), frame->width / 2);
            if (!input) {
                return false;
            }
        }
    }

    return true;
}
int main() {
    const AVCodec* encoder =
        avcodec_find_encoder_by_name("libx264");
    //检查是否找到编码器
    if (!encoder) {
        std::cerr << "未找到libx264视频编码器\n";
        return 1;
    }
    std::cout << "视频编码器查找成功\n";
    std::cout << "编码器名称：" << encoder->name << '\n';
    std::cout << "编码器描述：" << encoder->long_name << '\n';
    std::cout << "编码格式：" << avcodec_get_name(encoder->id) << '\n';
    //分配视频编码器上下文
    AVCodecContext* codecCtx =
        avcodec_alloc_context3(encoder);
    //检查上下文是否分配成功
    if (!codecCtx) {
        std::cerr << "分配视频编码器上下文失败\n";
        return 1;
    }
    std::cout << "视频编码器上下文分配成功\n";
    //设置输入图像参数
    codecCtx->width = 640;
    codecCtx->height = 480;
    codecCtx->pix_fmt = AV_PIX_FMT_YUV420P;
    //设置目标视频编码码率
    codecCtx->bit_rate = 400000;
    //设置视频帧率为25fps
    codecCtx->framerate = AVRational(25, 1);
    //设置编码器时间基为1/25
    codecCtx->time_base = AVRational(1, 25);
    //设置GOP大小
    codecCtx->gop_size = 50;
    //设置最大连续B帧数量
    codecCtx->max_b_frames = 2;
    // 输出视频编码参数
    std::cout << "编码分辨率："
        << codecCtx->width << "x"
        << codecCtx->height << '\n';

    std::cout << "目标码率："
        << codecCtx->bit_rate << " bit/s\n";

    std::cout << "视频帧率："
        << av_q2d(codecCtx->framerate) << " FPS\n";

    std::cout << "编码器时间基："
        << codecCtx->time_base.num << "/"
        << codecCtx->time_base.den << '\n';

    std::cout << "GOP大小："
        << codecCtx->gop_size << '\n';

    std::cout << "最大连续B帧数量："
        << codecCtx->max_b_frames << '\n';

    //设置libx264编码速度预设
    int ret = av_opt_set(
        codecCtx->priv_data,
        "preset",
        "medium",
        0
    );
    //检查编码速度预设是否设置成功
    if (ret < 0) {
        std::cerr << "设置编码速度预设失败\n";
        avcodec_free_context(&codecCtx);
        return 1;
    }

    std::cout << "编码速度预设：medium\n";
    //打开视频编码器
    ret = avcodec_open2(codecCtx, encoder, nullptr);
    // 检查编码器是否打开成功
    if (ret < 0) {
        std::cerr << "打开视频编码器失败\n";
        avcodec_free_context(&codecCtx);
        return 1;
    }

    std::cout << "视频编码器初始化成功\n";

    //分配编码输入视频帧
    AVFrame* frame = av_frame_alloc();
    if (!frame) {
        std::cerr << "分配输入视频帧失败\n";
        avcodec_free_context(&codecCtx);
        return 1;
    }
    //设置输入视频帧的分辨率核像素格式
    frame->width = codecCtx->width;
    frame->height = codecCtx->height;
    frame->format = codecCtx->pix_fmt;
    //分配视频帧的像素缓冲区
    ret = av_frame_get_buffer(frame, 32);
    if (ret < 0) {
        std::cerr << "分配视频帧像素缓冲区失败\n";

        av_frame_free(&frame);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "视频帧像素缓冲区分配成功\n";
    //分配输出数据包
    AVPacket* packet = av_packet_alloc();
    if (!packet) {
        std::cerr << "分配编码输出数据包失败\n";

        av_frame_free(&frame);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "编码输出数据包分配成功\n";
    //释放视频编码器上下文
    // 输出YUV三个平面的行跨度
    std::cout << "Y平面行跨度：" << frame->linesize[0] << '\n';
    std::cout << "U平面行跨度：" << frame->linesize[1] << '\n';
    std::cout << "V平面行跨度：" << frame->linesize[2] << '\n';

    std::ifstream input(
        "../lesson07_video_decode/output.yuv",
        std::ios::binary
    );
    // 检查文件是否打开成功
    if (!input) {
        std::cerr << "打开YUV文件失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "YUV文件打开成功\n";
    //统计成功读取的视频帧数量
    int frameCount = 0;
    //记录当前视频帧的时间戳
    int64_t frameIndex = 0;
    //创建H.264编码输出文件
    std::ofstream output("output.h264", std::ios::binary);
    if (!output) {
        std::cerr << "创建H.264输出文件失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }// 创建视频编码时间戳记录文件
    std::ofstream timestampFile("timestamps.txt");

    if (!timestampFile) {
        std::cerr << "创建视频时间戳文件失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    // 保存编码器时间基
    timestampFile << codecCtx->time_base.num << ' '
        << codecCtx->time_base.den << '\n';
    // 统计编码数据包数量和总字节数
    int packetCount = 0;
    int64_t totalBytes = 0;std::cout << "H.264输出文件创建成功\n";

    while (true) {
        //确保输入视频帧缓冲区可写
        ret = av_frame_make_writable(frame);

        if (ret < 0) {
            std::cerr << "输入视频帧缓冲区不可写\n";

            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }
        //从YUV文件读取一帧图像
        if (!readYUV420P(input, frame)) {
            break;
        }
        ++frameCount;
        std::cout << "成功读取第"
            << frameCount << "帧YUV图像\n";

        // 后续在这里设置PTS并进行视频编码
            //设置当前视频帧的显示时间戳
        frame->pts = frameIndex++;
        //将原始的视频帧发送给编码器
        ret = avcodec_send_frame(codecCtx, frame);
        // 检查视频帧发送结果
        if (ret < 0) {
            std::cerr << "发送视频帧失败，返回值："
                << ret << '\n';
            break;
        }

        std::cout << "视频帧发送成功，PTS："
            << frame->pts << '\n';

        while ((true))
        {
            ret = avcodec_receive_packet(codecCtx, packet);
            // 当前没有更多可接收的数据包
            if (ret == AVERROR(EAGAIN) ||
                ret == AVERROR_EOF) {
                break;
            }
            // 检查编码结果
            if (ret < 0) {
                std::cerr << "接收编码数据包失败\n";

                av_frame_free(&frame);
                av_packet_free(&packet);
                avcodec_free_context(&codecCtx);

                return 1;
            }
            //将编码数据包写入H.264文件
            output.write(
                reinterpret_cast<const char*>(packet->data),
                packet->size
            );
            // 检查文件写入状态
            if (!output) {
                std::cerr << "写入H.264数据失败\n";

                av_frame_free(&frame);
                av_packet_free(&packet);
                avcodec_free_context(&codecCtx);

                return 1;
            }
            // 统计编码数据包数量和总字节数
            ++packetCount;
            totalBytes += packet->size;

            // 输出编码数据包信息
            std::cout << "编码数据包：" << packetCount
                << "，大小：" << packet->size << " 字节"
                << "，PTS：" << packet->pts
                << "，DTS：" << packet->dts
                << '\n';
            // 保存当前编码数据包的时间戳
            timestampFile << packet->pts << ' '
                << packet->dts << ' '
                << packet->duration << '\n';
            av_packet_unref(packet);
        }

    }
    //开始冲刷视频解码器
    std::cout << "开始冲刷视频解码器";
    ret = avcodec_send_frame(codecCtx, nullptr);
    if (ret < 0) {
        std::cerr << "冲刷视频编码器失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }
    while (true)
    {
        ret = avcodec_receive_packet(codecCtx, packet);
        if (ret == AVERROR_EOF) {
            std::cout << "编码器冲刷完毕\n";
            break;
        }
        if (ret < 0) {
            std::cerr << "接收剩余编码数据包失败\n";

            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }
        output.write(
            reinterpret_cast<const char*>(packet->data),
            packet->size
        );

        if (!output) {
            std::cerr << "写入剩余H.264数据失败\n";

            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }
        // 更新编码统计信息
        ++packetCount;
        totalBytes += packet->size;

        std::cout << "冲刷得到数据包：" << packetCount
            << "，大小：" << packet->size << " 字节"
            << "，PTS：" << packet->pts
            << "，DTS：" << packet->dts
            << '\n';
        // 保存当前编码数据包的时间戳
        timestampFile << packet->pts << ' '
            << packet->dts << ' '
            << packet->duration << '\n';
        // 释放当前数据包的引用
        av_packet_unref(packet);
    }

    // 输出编码统计信息
    std::cout << "编码数据包总数：" << packetCount << '\n';

    std::cout << "H.264数据总大小："
        << totalBytes << " 字节\n";

    // 关闭H.264输出文件
    output.close();
    // 输出读取的视频帧总数
    std::cout << "读取视频帧总数："
        << frameCount << '\n';

    // 关闭输入文件
    input.close();
    // 释放输入视频帧和输出数据包
    // 关闭视频时间戳文件
    timestampFile.close();
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codecCtx);

    return 0;
}