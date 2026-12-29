#include <iostream>
#include <fstream>
#include <vector>
#include <cerrno>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/samplefmt.h>
#include <libavutil/channel_layout.h>
#include <libavutil/mathematics.h>
#include <libswresample/swresample.h>
}
//对一个音频帧进行重采样并写入文件
int resampleAndWrite(SwrContext* swrCtx,
    AVFrame* frame,
    int outSampleRate,
    int outChannels,
    int outBytesPerSample,
    std::ofstream& output) {
    //获取重采样器内部延迟
    int64_t delay = swr_get_delay(swrCtx, frame->sample_rate);
    // 计算输出采样帧容量
    // 延迟与输入采样数采用输入采样率单位，向上取整得到输出容量。
    int outSamples = static_cast<int>(
        av_rescale_rnd(
            delay + frame->nb_samples,
            outSampleRate,
            frame->sample_rate,
            AV_ROUND_UP
        )
        );
    // 计算并分配输出缓冲区
    int outBufferSize = outSamples
        * outChannels
        * outBytesPerSample;

    std::vector<uint8_t> outBuffer(outBufferSize);

    // 目标 S16 为交错格式，只需要一个输出数据平面。
    uint8_t* outData[1] = { outBuffer.data() };
    // 执行音频重采样
    int convertedSamples = swr_convert(
        swrCtx,
        outData,
        outSamples,
        // 输入使用 extended_data，兼容平面和交错采样格式。
        const_cast<const uint8_t**>(frame->extended_data),
        frame->nb_samples
    );
    // 返回值为实际输出的每声道采样数，负值表示失败。
    if (convertedSamples < 0) {
        std::cerr << "音频重采样失败\n";
        return convertedSamples;
    }
    // 计算实际输出的PCM数据大小
    int convertedBytes = convertedSamples * outChannels * outBytesPerSample;
    // 写入有效PCM数据
    output.write(
        reinterpret_cast<const char*>(outBuffer.data()),
        convertedBytes
    );
    if (!output) {
        std::cerr << "写入PCM数据失败\n";
        return AVERROR(EIO);
    }
    // 返回实际转换得到的采样帧数量
    return convertedSamples;
}
int main() {
    // 打开媒体容器，准备解封装。
    AVFormatContext* formatCtx = nullptr;
    int ret = avformat_open_input(&formatCtx, "../lesson05_ffmpeg/test.mp4", nullptr, nullptr);
    if (ret < 0) {
        std::cerr << "Failed to open media file\n";
        return 1;
    }
    // 获取媒体流信息。
    ret = avformat_find_stream_info(formatCtx, nullptr);
    if (ret < 0) {
        std::cerr << "Failed to find stream imformation\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    // 查找第一条音频流并记录索引。
    int audioIndex = -1;
    for (unsigned int i = 0;i < formatCtx->nb_streams;++i) {
        if (formatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            audioIndex = i;
            break;
        }
    }

    if (audioIndex == -1) {
        std::cerr << "Audio stream not found\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    // 根据音频流编码参数查找对应解码器。
    AVCodecParameters* codecpar = formatCtx->streams[audioIndex]->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        std::cerr << "Audio decoder not found\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    // 分配解码器上下文，保存本次解码状态。
    AVCodecContext* codecCtx = avcodec_alloc_context3(decoder);
    if (!codecCtx) {
        avformat_close_input(&formatCtx);
        return 1;
    }
    // 把媒体流中的编码参数复制到解码器上下文。
    ret = avcodec_parameters_to_context(codecCtx, codecpar);
    if (ret < 0) {
        std::cerr << "Failed to copy codec Parameters\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    // 打开并初始化音频解码器。
    ret = avcodec_open2(codecCtx, decoder, nullptr);
    if (ret < 0) {
        std::cerr << "Failed to open decoder\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "Input sample rate: "
        << codecCtx->sample_rate << '\n';

    std::cout << "Input channels: "
        << codecCtx->ch_layout.nb_channels << '\n';

    std::cout << "Input sample format: "
        << av_get_sample_fmt_name(codecCtx->sample_fmt)
        << '\n';
    //定义输出音频参数
    const int outSampleRate = 44100;
    const AVSampleFormat outSampleFmt = AV_SAMPLE_FMT_S16;
    AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;
    //创建并配置重采样上下文
    SwrContext* swrCtx = nullptr;
    ret = swr_alloc_set_opts2(&swrCtx, &outLayout, outSampleFmt, outSampleRate,
        &codecCtx->ch_layout, codecCtx->sample_fmt, codecCtx->sample_rate, 0, nullptr);
    if (ret < 0) {
        std::cerr << "配置重采样上下文失败\n";

        swr_free(&swrCtx);
        av_channel_layout_uninit(&outLayout);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }
    //初始化采样器
    ret = swr_init(swrCtx);
    if (ret < 0) {
        std::cerr << "初始化重采样器失败\n";

        swr_free(&swrCtx);
        av_channel_layout_uninit(&outLayout);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }
    std::cout << "重采样器初始化成功\n";
    std::cout << "输出采样率：" << outSampleRate << " Hz\n";

    std::cout << "输出声道数：" << outLayout.nb_channels << '\n';

    std::cout << "输出采样格式："
        << av_get_sample_fmt_name(outSampleFmt) << '\n';
    //分配音频数据包和音频数据帧
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    // 检查内存分配是否成功
    if (!packet || !frame) {
        std::cerr << "分配音频数据包或音频帧失败\n";

        av_packet_free(&packet);
        av_frame_free(&frame);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&outLayout);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }

    std::cout << "音频数据包和音频帧分配成功\n";
    //定义计数器
    int audioPacketCount = 0;
    int frameCount = 0;
    //统计重采样前的采样帧总数
    int64_t totalInputSamples = 0;
    //获取输出音频的声道数
    int outChannels = outLayout.nb_channels;

    //获取每个输出采样值的字节数
    int outBytesPerSample = av_get_bytes_per_sample(outSampleFmt);
    //打印输出音频参数
    std::cout << "输出声道数：" << outChannels << '\n';
    std::cout << "每个输出采样值大小："
        << outBytesPerSample << " 字节\n";
    //统计重采样之后的实际采样帧总数
    int64_t totalOutputSamples = 0;
    //创建重采样后的PCM输出文件
    std::ofstream output("output.pcm", std::ios::binary);
    // 检查文件是否创建成功
    if (!output) {
        std::cerr << "创建PCM输出文件失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&outLayout);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }

    std::cout << "PCM输出文件创建成功\n";
    //循环读取数据包
    while ((ret = av_read_frame(formatCtx, packet)) >= 0) {
        if (packet->stream_index == audioIndex) {
            ++audioPacketCount;
            // 将当前音频数据包送入解码器。
            ret = avcodec_send_packet(codecCtx, packet);
            if (ret < 0) {
                std::cerr << "发送音频数据包失败\n";
                av_packet_unref(packet);
                break;
            }
            // 循环接收解码帧，每帧都需要进行重采样。
            while (true) {
                ret = avcodec_receive_frame(codecCtx, frame);
                // 当前没有更多输出帧
                if (ret == AVERROR(EAGAIN) ||
                    ret == AVERROR_EOF) {
                    break;
                }
                // 检查解码是否失败
                if (ret < 0) {
                    std::cerr << "音频解码失败\n";

                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    swr_free(&swrCtx);
                    av_channel_layout_uninit(&outLayout);
                    avcodec_free_context(&codecCtx);
                    avformat_close_input(&formatCtx);

                    return 1;
                }
                ++frameCount;
                totalInputSamples += frame->nb_samples;
                std::cout << "解码帧：" << frameCount
                    << "，采样帧数量：" << frame->nb_samples
                    << "，采样率：" << frame->sample_rate
                    << '\n';
                int convertedSamples = resampleAndWrite(
                    swrCtx,
                    frame,
                    outSampleRate,
                    outChannels,
                    outBytesPerSample,
                    output
                );
                if (convertedSamples < 0) {
                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    swr_free(&swrCtx);
                    av_channel_layout_uninit(&outLayout);
                    avcodec_free_context(&codecCtx);
                    avformat_close_input(&formatCtx);

                    return 1;
                }
                //计算本次实际重采样产生的有效PCM字节数
                int convertedBytes = convertedSamples * outChannels * outBytesPerSample;
                totalOutputSamples += convertedSamples;
                std::cout << "实际输出采样帧数量："
                    << convertedSamples << '\n';

                std::cout << "实际输出PCM大小："
                    << convertedBytes << " 字节\n";
                // 释放已处理音频帧的引用。
                av_frame_unref(frame);
            }
        }
        // 释放数据包引用，继续解封装。
        av_packet_unref(packet);
    }
    // 检查媒体文件是否正常读取结束
    if (ret != AVERROR_EOF) {
        std::cerr << "音频数据包读取或发送失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&outLayout);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }
    std::cout << "媒体文件读取结束，开始冲刷音频解码器\n";
    // 先冲刷解码器，确保剩余音频帧也经过重采样。
    ret = avcodec_send_packet(codecCtx, nullptr);

    if (ret < 0) {
        std::cerr << "冲刷音频解码器失败\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&outLayout);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }

    // 接收解码器内部剩余的音频帧
    while (true) {

        ret = avcodec_receive_frame(codecCtx, frame);

        // 解码器冲刷完成
        if (ret == AVERROR_EOF) {
            break;
        }

        if (ret < 0) {
            std::cerr << "接收剩余音频帧失败\n";
            break;
        }

        ++frameCount;
        totalInputSamples += frame->nb_samples;

        // 对剩余音频帧继续进行重采样
        int convertedSamples = resampleAndWrite(
            swrCtx,
            frame,
            outSampleRate,
            outChannels,
            outBytesPerSample,
            output
        );

        av_frame_unref(frame);

        if (convertedSamples < 0) {
            ret = convertedSamples;
            break;
        }

        totalOutputSamples += convertedSamples;

        std::cout << "冲刷得到音频帧：" << frameCount << '\n';
    }

    if (ret != AVERROR_EOF) {
        av_frame_free(&frame);
        av_packet_free(&packet);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&outLayout);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }
    // 解码器排空后，再提取重采样器内部残留的采样数据。
    std::cout << "开始冲刷重采样器\n";
    // 分配冲刷阶段使用的输出缓冲区
    constexpr int flushSamples = 1024;

    std::vector<uint8_t> flushBuffer(
        flushSamples * outChannels * outBytesPerSample
    );

    uint8_t* flushData[1] = { flushBuffer.data() };
    while (true) {

        // 不再提供输入数据，只接收内部剩余数据
        int convertedSamples = swr_convert(
            swrCtx,
            flushData,
            flushSamples,
            nullptr,
            0
        );

        // 检查冲刷结果
        if (convertedSamples < 0) {
            std::cerr << "冲刷重采样器失败\n";
            ret = convertedSamples;
            break;
        }

        // 没有剩余数据，冲刷完成
        if (convertedSamples == 0) {
            ret = 0;
            break;
        }

        // 计算剩余PCM数据的字节数
        int convertedBytes = convertedSamples
            * outChannels
            * outBytesPerSample;

        // 写入剩余PCM数据
        output.write(
            reinterpret_cast<const char*>(flushBuffer.data()),
            convertedBytes
        );

        if (!output) {
            std::cerr << "写入剩余PCM数据失败\n";
            ret = AVERROR(EIO);
            break;
        }

        totalOutputSamples += convertedSamples;

        std::cout << "冲刷输出采样帧数量："
            << convertedSamples << '\n';
    }
    std::cout << "重采样前采样帧总数："
        << totalInputSamples << '\n';

    std::cout << "重采样后采样帧总数："
        << totalOutputSamples << '\n';


    std::cout << "音频数据包总数：" << audioPacketCount << '\n';
    std::cout << "解码音频帧总数：" << frameCount << '\n';
    std::cout << "输入采样帧总数：" << totalInputSamples << '\n';


    output.close();

    std::cout << "PCM文件写入完成\n";
    // 输出最终统计结果
    std::cout << "重采样前采样帧总数："
        << totalInputSamples << '\n';

    std::cout << "重采样后采样帧总数："
        << totalOutputSamples << '\n';
    // 释放音视频数据对象
    av_frame_free(&frame);
    av_packet_free(&packet);

    // 释放重采样器
    swr_free(&swrCtx);
    av_channel_layout_uninit(&outLayout);

    // 释放解码器和解封装上下文
    avcodec_free_context(&codecCtx);
    avformat_close_input(&formatCtx);

    return 0;
}