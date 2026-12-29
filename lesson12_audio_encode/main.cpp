#include <iostream>
#include <fstream>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/samplefmt.h>
#include <libavutil/channel_layout.h>
#include <libavutil/audio_fifo.h>
#include <libswresample/swresample.h>
}

int main() {
    const AVCodec* encoder =
        avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (!encoder) {
        std::cerr << "未找到acc音频编码器\n";
        return 1;
    }

    std::cout << "acc音频编码器查找成功\n";
    // 输出音频编码器的基本信息
    std::cout << "编码器名称："
        << encoder->name << '\n';

    std::cout << "编码器描述："
        << encoder->long_name << '\n';

    std::cout << "编码格式："
        << avcodec_get_name(encoder->id) << '\n';

    AVCodecContext* codecCtx =
        avcodec_alloc_context3(encoder);

    // 检查上下文是否分配成功
    if (!codecCtx) {
        std::cerr << "分配音频编码器上下文失败\n";
        return 1;
    }

    std::cout << "音频编码器上下文分配成功\n";

    //设置音频采样率
    codecCtx->sample_rate = 44100;
    //设置编码器要求的采样格式
    codecCtx->sample_fmt = AV_SAMPLE_FMT_FLTP;
    //设置双声道布局
    av_channel_layout_default(&codecCtx->ch_layout, 2);
    //设置码率、时间基和Profile
    codecCtx->bit_rate = 128000;
    codecCtx->time_base = AVRational(1, 44100);
    codecCtx->profile = AV_PROFILE_AAC_LOW;
    // 输出音频编码参数
    std::cout << "编码采样率："
        << codecCtx->sample_rate << " Hz\n";

    std::cout << "编码采样格式："
        << av_get_sample_fmt_name(codecCtx->sample_fmt)
        << '\n';

    std::cout << "编码声道数："
        << codecCtx->ch_layout.nb_channels << '\n';

    std::cout << "目标编码码率："
        << codecCtx->bit_rate << " bit/s\n";

    std::cout << "编码器时间基："
        << codecCtx->time_base.num << "/"
        << codecCtx->time_base.den << '\n';
    //打开编码器
    int ret = avcodec_open2(codecCtx, encoder, nullptr);
    // 检查编码器是否打开成功
    if (ret < 0) {
        std::cerr << "打开AAC音频编码器失败\n";
        avcodec_free_context(&codecCtx);
        return 1;
    }

    std::cout << "AAC音频编码器初始化成功\n";
    //获取编码器每次要求的输入帧的数量
    int frameSize = codecCtx->frame_size;
    std::cout << "编码器帧大小："
        << frameSize << '\n';
    //计算每个编码输入帧的大小
    int bytesPerSample =
        av_get_bytes_per_sample(codecCtx->sample_fmt);
    int frameBytes = frameSize * codecCtx->ch_layout.nb_channels * bytesPerSample;
    std::cout << "每个采样值大小："
        << bytesPerSample << " 字节\n";

    std::cout << "编码输入帧大小："
        << frameBytes << " 字节\n";
    //计算单个音频帧的时长
    double frameDuration =
        static_cast<double>(frameSize)
        / codecCtx->sample_rate;
    std::cout << "单帧音频时长："
        << frameDuration * 1000
        << " 毫秒\n";

    AVFrame* frame = av_frame_alloc();
    if (!frame) {
        std::cerr << "分配编码输入音频帧失败\n";
        avcodec_free_context(&codecCtx);
        return 1;
    }

    std::cout << "编码输入音频帧分配成功\n";

    frame->format = codecCtx->sample_fmt;
    frame->sample_rate = codecCtx->sample_rate;
    frame->nb_samples = codecCtx->frame_size;
    ret = av_channel_layout_copy(
        &frame->ch_layout,
        &codecCtx->ch_layout
    );
    if (ret < 0) {
        std::cerr << "复制音频声道布局失败\n";

        av_frame_free(&frame);
        avcodec_free_context(&codecCtx);

        return 1;
    }
    //分配音频帧的采样数据缓冲区
    ret = av_frame_get_buffer(frame, 0);
    if (ret < 0) {
        std::cerr << "分配音频采样缓冲区失败\n";

        av_frame_free(&frame);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "音频采样缓冲区分配成功\n";
    //分配编码输出数据包
    AVPacket* packet = av_packet_alloc();
    if (!packet) {
        std::cerr << "分配编码输出数据包失败\n";

        av_frame_free(&frame);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "编码输出数据包分配成功\n";
    //设置输入PCM音频的采样率和采样格式
    const int inSampleRate = 44100;
    const AVSampleFormat inSampleFmt = AV_SAMPLE_FMT_S16;
    //设置输入音频的声道布局
    AVChannelLayout inLayout = AV_CHANNEL_LAYOUT_STEREO;

    //定义重采样上下文
    SwrContext* swrCtx = nullptr;
    //配置重采样器的输入和输出参数
    ret = swr_alloc_set_opts2(
        &swrCtx,
        //输出音频参数
        &codecCtx->ch_layout,
        codecCtx->sample_fmt,
        codecCtx->sample_rate,
        //输入音频参数
        &inLayout,
        inSampleFmt,
        inSampleRate,

        0,
        nullptr
    );
    // 检查重采样上下文是否配置成功
    if (ret < 0) {
        std::cerr << "配置重采样上下文失败\n";

        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "重采样上下文配置成功\n";
    //初始化重采样器
    ret = swr_init(swrCtx);
    if (ret < 0) {
        std::cerr << "初始化重采样器失败\n";

        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "重采样器初始化成功\n";

    // 输出采样格式转换信息
    std::cout << "输入采样格式："
        << av_get_sample_fmt_name(inSampleFmt) << '\n';

    std::cout << "输出采样格式："
        << av_get_sample_fmt_name(codecCtx->sample_fmt)
        << '\n';
    //创建音频FIFO缓冲区
    AVAudioFifo* fifo = av_audio_fifo_alloc(
        codecCtx->sample_fmt,
        codecCtx->ch_layout.nb_channels,
        codecCtx->frame_size
    );
    // 检查音频FIFO是否创建成功
    if (!fifo) {
        std::cerr << "创建音频FIFO缓冲区失败\n";

        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "音频FIFO缓冲区创建成功\n";

    // 获取FIFO当前存储的采样帧数量
    std::cout << "FIFO当前采样帧数量："
        << av_audio_fifo_size(fifo) << '\n';

    // 获取FIFO剩余可用容量
    std::cout << "FIFO剩余可用容量："
        << av_audio_fifo_space(fifo) << '\n';

    //定义输出封装上下文
    AVFormatContext* outFormatCtx = nullptr;
    //创建ADTS格式的输出封装上下文
    ret = avformat_alloc_output_context2(
        &outFormatCtx,
        nullptr,
        "adts",
        "output.aac"
    );
    // 检查输出封装上下文是否创建成功
    if (ret < 0 || !outFormatCtx) {
        std::cerr << "创建ADTS输出封装上下文失败\n";

        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "ADTS输出封装上下文创建成功\n";
    //在输出封装上下文中创建音频流
    AVStream* outStream =
        avformat_new_stream(outFormatCtx, nullptr);
    if (!outStream) {
        std::cerr << "创建输出音频流失败\n";

        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "输出音频流创建成功\n";
    //将音频编码器参数复制到输出音频流
    ret = avcodec_parameters_from_context(
        outStream->codecpar,
        codecCtx
    );
    if (ret < 0) {
        std::cerr << "复制音频编码参数失败\n";

        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }
    //设置输出音频流的时间基
    outStream->time_base = codecCtx->time_base;
    // 输出封装格式和音频流信息
    std::cout << "输出封装格式："
        << outFormatCtx->oformat->name << '\n';

    std::cout << "输出音频流索引："
        << outStream->index << '\n';

    std::cout << "输出音频流时间基："
        << outStream->time_base.num << "/"
        << outStream->time_base.den << '\n';

    ret = avio_open(
        &outFormatCtx->pb,
        "output.aac",
        AVIO_FLAG_WRITE
    );
    // 检查输出文件是否打开成功
    if (ret < 0) {
        std::cerr << "打开AAC输出文件失败\n";

        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "AAC输出文件打开成功\n";

    //初始化ADTS输出封装
    ret = avformat_write_header(outFormatCtx, nullptr);
    if (ret < 0) {
        std::cerr << "初始化ADTS输出封装失败\n";

        avio_closep(&outFormatCtx->pb);
        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "ADTS输出封装初始化成功\n";

    //以二进制模式打开原始PCM文件
    std::ifstream input(
        "../lesson09_resample/output.pcm",
        std::ios::binary
    );
    // 检查PCM文件是否打开成功
    if (!input) {
        std::cerr << "打开原始PCM文件失败\n";

        avio_closep(&outFormatCtx->pb);
        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    std::cout << "原始PCM文件打开成功\n";

    //设置每批读取的采样帧数量
    const int inSample = 1024;
    //获取输入音频的声道数
    const int inChannels = inLayout.nb_channels;
    //获取每个输入采样值的字节数
    const int inBytesPerSample = av_get_bytes_per_sample(inSampleFmt);
    //计算每个输入采样帧占用的字节数
    const int inFrameBytes = inChannels * inBytesPerSample;
    //计算输入缓冲区大小
    const int inBufferSize = inSample * inFrameBytes;
    //分配输入音频缓冲区
    std::vector<uint8_t> inBuffer(inBufferSize);

    //统计读取的采样帧总数
    uint64_t totalInputSamples = 0;
    //统计格式转换后的采样帧总数
    int64_t totalConvertedSamples = 0;
    // 统计成功发送给编码器的采样帧总数
    int64_t totalEncodedSamples = 0;

    // 统计成功发送给编码器的AVFrame数量
    int encodedFrameCount = 0;
    // 统计成功写入的AAC编码数据包数量
    int packetCount = 0;

    // 统计AAC编码数据的总字节数
    int64_t totalBytes = 0;
    //循环读取PCM数据
    while (true) {
        //将pcm数据读取到缓冲区
        input.read(
            reinterpret_cast<char*>(inBuffer.data()),
            inBufferSize
        );
        //获取本次实际读取的字节数
        std::streamsize bytesRead = input.gcount();
        // 检查文件读取是否异常
        if (input.bad() || (input.fail() && !input.eof())) {
            std::cerr << "读取PCM数据失败\n";
            break;
        }
        // 没有剩余数据，结束读取
        if (bytesRead == 0) {
            break;
        }
        // 检查是否包含完整的采样帧
        if (bytesRead % inFrameBytes != 0) {
            std::cerr << "PCM文件存在不完整的采样帧\n";
            break;
        }
        // 计算本次实际读取的采样帧数量
        int samplesRead = static_cast<int>(
            bytesRead / inFrameBytes
            );
        // 累计输入采样帧数量
        totalInputSamples += samplesRead;

        std::cout << "本次读取字节数：" << bytesRead
            << "，采样帧数量：" << samplesRead
            << '\n';
        int64_t delay = swr_get_delay(swrCtx, inSampleRate);
        //计算输出缓冲区的采样帧容量
        int outSamples = static_cast<int>(
            av_rescale_rnd(
                delay + samplesRead,
                codecCtx->sample_rate,
                inSampleRate,
                AV_ROUND_UP
            )
            );
        //分配转换输出音频帧
        AVFrame* convertedFrame = av_frame_alloc();

        if (!convertedFrame) {
            std::cerr << "分配转换输出音频帧失败\n";
            break;
        }
        // 设置转换输出音频帧参数
        convertedFrame->format = codecCtx->sample_fmt;
        convertedFrame->sample_rate = codecCtx->sample_rate;
        convertedFrame->nb_samples = outSamples;
        // 复制输出声道布局
        ret = av_channel_layout_copy(
            &convertedFrame->ch_layout,
            &codecCtx->ch_layout
        );

        if (ret < 0) {
            std::cerr << "复制转换输出声道布局失败\n";
            av_frame_free(&convertedFrame);
            break;
        }

        // 分配转换输出采样缓冲区
        ret = av_frame_get_buffer(convertedFrame, 0);


        if (ret < 0) {
            std::cerr << "分配转换输出采样缓冲区失败\n";
            av_frame_free(&convertedFrame);
            break;
        }
        //输入为S16交错格式，只需要一个数据平面
        const uint8_t* inData[1] = { inBuffer.data() };
        //将S16音频转换为FLTP音频
        int convertedSamples = swr_convert(
            swrCtx,
            convertedFrame->extended_data,
            outSamples,
            inData,
            samplesRead
        );
        // 检查转换结果
        if (convertedSamples < 0) {
            std::cerr << "音频采样格式转换失败\n";
            av_frame_free(&convertedFrame);
            break;
        }

        // 更新实际输出的采样帧数量
        convertedFrame->nb_samples = convertedSamples;
        //将格式转换后的音频数据写入FIFO
        int written = av_audio_fifo_write(
            fifo,
            reinterpret_cast<void**>(convertedFrame->extended_data),
            convertedSamples
        );
        // 检查FIFO写入结果
        if (written != convertedSamples) {
            std::cerr << "写入音频FIFO失败\n";
            av_frame_free(&convertedFrame);
            break;
        }
        // 累计转换后的采样帧数量
        totalConvertedSamples += convertedSamples;
        std::cout << "本次转换采样帧数量："
            << convertedSamples << '\n';

        std::cout << "FIFO当前采样帧数量："
            << av_audio_fifo_size(fifo) << '\n';

        // 释放本次转换使用的音频帧
        av_frame_free(&convertedFrame);
        // 当FIFO中的数据足够时，取出完整的音频帧进行编码
        while (av_audio_fifo_size(fifo) >= frameSize) {

            // 确保编码输入帧缓冲区可写
            // 确保编码输入音频帧的缓冲区可写
            ret = av_frame_make_writable(frame);

            if (ret < 0) {
                std::cerr << "编码输入音频帧缓冲区不可写\n";

                avio_closep(&outFormatCtx->pb);
                avformat_free_context(outFormatCtx);
                av_audio_fifo_free(fifo);
                swr_free(&swrCtx);
                av_channel_layout_uninit(&inLayout);
                av_frame_free(&frame);
                av_packet_free(&packet);
                avcodec_free_context(&codecCtx);

                return 1;
            }
            // 从FIFO读取音频数据
            // 从FIFO读取一个完整的编码输入帧
            int fifoSamples = av_audio_fifo_read(
                fifo,
                reinterpret_cast<void**>(frame->extended_data),
                frameSize
            );

            // 检查是否读取了足够的采样帧
            if (fifoSamples != frameSize) {
                std::cerr << "从FIFO读取音频数据失败\n";

                avio_closep(&outFormatCtx->pb);
                avformat_free_context(outFormatCtx);
                av_audio_fifo_free(fifo);
                swr_free(&swrCtx);
                av_channel_layout_uninit(&inLayout);
                av_frame_free(&frame);
                av_packet_free(&packet);
                avcodec_free_context(&codecCtx);

                return 1;
            }
            // 设置PTS
            // 设置当前音频帧的显示时间戳
            frame->pts = totalEncodedSamples;
            // 将音频帧发送给编码器
            // 将原始音频帧发送给AAC编码器
            ret = avcodec_send_frame(codecCtx, frame);

            if (ret < 0) {
                std::cerr << "发送音频帧暂时失败，返回值："
                    << ret << '\n';

                avio_closep(&outFormatCtx->pb);
                avformat_free_context(outFormatCtx);
                av_audio_fifo_free(fifo);
                swr_free(&swrCtx);
                av_channel_layout_uninit(&inLayout);
                av_frame_free(&frame);
                av_packet_free(&packet);
                avcodec_free_context(&codecCtx);

                return 1;
            }

            // 更新成功发送的音频帧统计信息
            ++encodedFrameCount;
            totalEncodedSamples += frame->nb_samples;

            std::cout << "音频帧发送成功，第"
                << encodedFrameCount
                << "帧，PTS：" << frame->pts
                << '\n';

            // 下一步在这里接收AAC编码数据包
            // 循环接收编码器输出的AAC数据包
            while (true) {

                ret = avcodec_receive_packet(codecCtx, packet);

                // 当前没有更多可接收的数据包
                if (ret == AVERROR(EAGAIN) ||
                    ret == AVERROR_EOF) {
                    break;
                }

                // 检查编码数据包接收结果
                if (ret < 0) {
                    std::cerr << "接收AAC编码数据包失败\n";

                    avio_closep(&outFormatCtx->pb);
                    avformat_free_context(outFormatCtx);
                    av_audio_fifo_free(fifo);
                    swr_free(&swrCtx);
                    av_channel_layout_uninit(&inLayout);
                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    avcodec_free_context(&codecCtx);

                    return 1;
                }
                // 设置数据包所属的输出音频流
                packet->stream_index = outStream->index;
                // 将编码器时间基转换为输出媒体流时间基
                av_packet_rescale_ts(
                    packet,
                    codecCtx->time_base,
                    outStream->time_base
                );
                // 后续在这里进行ADTS封装
                // 提前记录数据包大小
                int packetBytes = packet->size;

                // 将AAC数据包写入ADTS封装器
                ret = av_interleaved_write_frame(
                    outFormatCtx,
                    packet
                );

                // 检查数据包写入结果
                if (ret < 0) {
                    std::cerr << "写入AAC数据包失败\n";

                    avio_closep(&outFormatCtx->pb);
                    avformat_free_context(outFormatCtx);
                    av_audio_fifo_free(fifo);
                    swr_free(&swrCtx);
                    av_channel_layout_uninit(&inLayout);
                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    avcodec_free_context(&codecCtx);

                    return 1;
                }

                // 更新编码统计信息
                ++packetCount;
                totalBytes += packetBytes;

                std::cout << "AAC数据包写入成功，第"
                    << packetCount
                    << "包，编码数据大小："
                    << packetBytes << " 字节\n";
            }
        }
    }
    // 设置重采样器冲刷缓冲区容量
    const int flushSamples = 1024;

    // 分配冲刷输出音频帧
    AVFrame* flushFrame = av_frame_alloc();

    if (!flushFrame) {
        std::cerr << "分配冲刷音频帧失败\n";

        avio_closep(&outFormatCtx->pb);
        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }

    // 设置冲刷输出音频参数
    flushFrame->format = codecCtx->sample_fmt;
    flushFrame->sample_rate = codecCtx->sample_rate;
    flushFrame->nb_samples = flushSamples;

    // 复制声道布局
    ret = av_channel_layout_copy(
        &flushFrame->ch_layout,
        &codecCtx->ch_layout
    );

    // 分配采样缓冲区
    if (ret >= 0) {
        ret = av_frame_get_buffer(flushFrame, 0);
    }

    if (ret < 0) {
        std::cerr << "分配冲刷采样缓冲区失败\n";

        av_frame_free(&flushFrame);
        avio_closep(&outFormatCtx->pb);
        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }
    std::cout << "开始冲刷重采样器\n";

    while (true) {

        // 不再提供输入数据，获取内部剩余采样数据
        int convertedSamples = swr_convert(
            swrCtx,
            flushFrame->extended_data,
            flushSamples,
            nullptr,
            0
        );

        // 判断是否冲刷完成
        if (convertedSamples == 0) {
            std::cout << "重采样器冲刷完成\n";
            ret = 0;
            break;
        }

        // 检查冲刷结果
        if (convertedSamples < 0) {
            std::cerr << "冲刷重采样器失败\n";
            ret = convertedSamples;
            break;
        }

        // 将剩余采样数据写入FIFO
        int written = av_audio_fifo_write(
            fifo,
            reinterpret_cast<void**>(
                flushFrame->extended_data
                ),
            convertedSamples
        );

        if (written != convertedSamples) {
            std::cerr << "写入剩余音频数据失败\n";
            ret = -1;
            break;
        }

        // 累计转换后的采样帧数量
        totalConvertedSamples += convertedSamples;

        std::cout << "冲刷得到采样帧数量："
            << convertedSamples << '\n';
    }

    // 释放冲刷输出音频帧
    av_frame_free(&flushFrame);
    if (ret < 0) {
        avio_closep(&outFormatCtx->pb);
        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }
    // 获取FIFO中剩余的采样帧数量
    int remainingSamples = av_audio_fifo_size(fifo);

    std::cout << "FIFO剩余采样帧数量："
        << remainingSamples << '\n';

    // 判断FIFO中是否还有剩余音频数据
    if (remainingSamples > 0 &&
        remainingSamples < frameSize) {

        // 确保编码输入音频帧缓冲区可写
        ret = av_frame_make_writable(frame);

        if (ret < 0) {
            std::cerr << "最后一个音频帧缓冲区不可写\n";

            avio_closep(&outFormatCtx->pb);
            avformat_free_context(outFormatCtx);
            av_audio_fifo_free(fifo);
            swr_free(&swrCtx);
            av_channel_layout_uninit(&inLayout);
            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }

        // 后续在这里处理剩余数据
        // 将整个音频帧初始化为静音
        ret = av_samples_set_silence(
            frame->extended_data,
            0,
            frameSize,
            codecCtx->ch_layout.nb_channels,
            codecCtx->sample_fmt
        );
        if (ret < 0) {
            std::cerr << "设置静音采样失败\n";

            avio_closep(&outFormatCtx->pb);
            avformat_free_context(outFormatCtx);
            av_audio_fifo_free(fifo);
            swr_free(&swrCtx);
            av_channel_layout_uninit(&inLayout);
            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }
        // 使用剩余音频数据覆盖音频帧的前部
        int samplesRead = av_audio_fifo_read(
            fifo,
            reinterpret_cast<void**>(frame->extended_data),
            remainingSamples
        );
        if (samplesRead != remainingSamples) {
            std::cerr << "读取FIFO剩余数据失败\n";

            avio_closep(&outFormatCtx->pb);
            avformat_free_context(outFormatCtx);
            av_audio_fifo_free(fifo);
            swr_free(&swrCtx);
            av_channel_layout_uninit(&inLayout);
            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }
        // 计算补充的静音采样帧数量
        int paddingSamples = frameSize - remainingSamples;

        std::cout << "有效采样帧数量："
            << remainingSamples << '\n';

        std::cout << "补充静音采样帧数量："
            << paddingSamples << '\n';
        // 设置最后一个音频帧的参数和时间戳
        frame->nb_samples = frameSize;
        frame->pts = totalEncodedSamples;

        // 将填充后的音频帧发送给AAC编码器
        ret = avcodec_send_frame(codecCtx, frame);
        if (ret < 0) {
            std::cerr << "发送最后一个音频帧失败\n";

            avio_closep(&outFormatCtx->pb);
            avformat_free_context(outFormatCtx);
            av_audio_fifo_free(fifo);
            swr_free(&swrCtx);
            av_channel_layout_uninit(&inLayout);
            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }
        // 更新编码统计信息
        ++encodedFrameCount;
        totalEncodedSamples += frame->nb_samples;

        std::cout << "最后一个音频帧发送成功，PTS："
            << frame->pts << '\n';
    }
    std::cout << "开始冲刷AAC音频编码器\n";

    // 通知编码器所有音频数据已经发送完毕
    ret = avcodec_send_frame(codecCtx, nullptr);

    if (ret < 0) {
        std::cerr << "冲刷AAC音频编码器失败\n";

        avio_closep(&outFormatCtx->pb);
        avformat_free_context(outFormatCtx);
        av_audio_fifo_free(fifo);
        swr_free(&swrCtx);
        av_channel_layout_uninit(&inLayout);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);

        return 1;
    }
    // 循环接收编码器内部剩余的AAC数据包
    while (true) {

        ret = avcodec_receive_packet(codecCtx, packet);

        // 判断编码器是否冲刷完成
        if (ret == AVERROR_EOF) {
            std::cout << "AAC音频编码器冲刷完成\n";
            break;
        }

        if (ret < 0) {
            std::cerr << "接收剩余AAC数据包失败\n";

            avio_closep(&outFormatCtx->pb);
            avformat_free_context(outFormatCtx);
            av_audio_fifo_free(fifo);
            swr_free(&swrCtx);
            av_channel_layout_uninit(&inLayout);
            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }

        // 后续在这里封装剩余的AAC数据包
        // 设置输出音频流索引
        packet->stream_index = outStream->index;

        // 转换数据包时间基
        av_packet_rescale_ts(
            packet,
            codecCtx->time_base,
            outStream->time_base
        );

        // 提前记录当前编码数据包的大小
        int packetBytes = packet->size;

        // 将剩余AAC数据包写入ADTS文件
        ret = av_interleaved_write_frame(
            outFormatCtx,
            packet
        );

        if (ret < 0) {
            std::cerr << "写入剩余AAC数据包失败\n";

            avio_closep(&outFormatCtx->pb);
            avformat_free_context(outFormatCtx);
            av_audio_fifo_free(fifo);
            swr_free(&swrCtx);
            av_channel_layout_uninit(&inLayout);
            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);

            return 1;
        }

        // 更新编码统计信息
        ++packetCount;
        totalBytes += packetBytes;

        std::cout << "冲刷得到AAC数据包："
            << packetCount
            << "，大小：" << packetBytes
            << " 字节\n";
    }
    // 输出最终编码统计信息
    std::cout << "输入采样帧总数："
        << totalInputSamples << '\n';

    std::cout << "转换采样帧总数："
        << totalConvertedSamples << '\n';

    std::cout << "编码输入音频帧总数："
        << encodedFrameCount << '\n';

    std::cout << "编码输入采样帧总数："
        << totalEncodedSamples << '\n';

    std::cout << "AAC数据包总数："
        << packetCount << '\n';

    std::cout << "AAC编码数据总大小："
        << totalBytes << " 字节\n";
    // 输出重采样器冲刷后的FIFO状态
    std::cout << "冲刷后FIFO剩余采样帧数量："
        << av_audio_fifo_size(fifo) << '\n';
    // 输出格式转换统计信息
    std::cout << "转换后的采样帧总数："
        << totalConvertedSamples << '\n';

    std::cout << "FIFO最终采样帧数量："
        << av_audio_fifo_size(fifo) << '\n';
    // 输出累计读取的采样帧数量
    std::cout << "输入采样帧总数："
        << totalInputSamples << '\n';

    // 关闭PCM输入文件
    input.close();
    //完成输出封装
    ret = av_write_trailer(outFormatCtx);
    if (ret < 0) {
        std::cerr << "完成ADTS输出封装失败\n";
    }

    // 关闭输出文件IO上下文
    avio_closep(&outFormatCtx->pb);

    // 释放输出封装上下文
    avformat_free_context(outFormatCtx);

    // 释放音频FIFO缓冲区
    av_audio_fifo_free(fifo);

    // 释放重采样器
    swr_free(&swrCtx);

    // 释放输入音频声道布局
    av_channel_layout_uninit(&inLayout);

    // 释放音频帧和数据包
    av_frame_free(&frame);
    av_packet_free(&packet);

    // 释放音频编码器上下文
    avcodec_free_context(&codecCtx);

    return 0;
}
