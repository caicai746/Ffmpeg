#include <iostream>
#include <fstream>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/samplefmt.h>
}
// 将解码后的音频帧写为交错排列的裸 PCM。
void writePCM(std::ofstream& output,AVFrame* frame) {
    // 获取采样格式、声道数以及单个采样值的大小。
    AVSampleFormat smapleFmt = static_cast<AVSampleFormat>(frame->format);
    int channels = frame->ch_layout.nb_channels;
    int bytePerSample = av_get_bytes_per_sample(smapleFmt);

    // Packed 格式的各声道数据已经交错排列，可直接写入。
    if (!av_sample_fmt_is_planar(smapleFmt)) {

        // 有效字节数 = 每声道采样数 × 声道数 × 单个采样值字节数。
        int dataSize = frame->nb_samples * channels * bytePerSample;
        output.write(reinterpret_cast<const char*>(frame->data[0]),dataSize);
    }
    // Planar 格式分声道存储，需要按采样帧依次交错写入。
    else {
        for (int i = 0;i < frame->nb_samples;++i) {
            for (int ch = 0;ch < channels;++ch) {
                // extended_data[ch] 指向声道平面，i 定位该声道的采样值。
                output.write(reinterpret_cast<const char*>(frame->extended_data[ch]+i*bytePerSample),bytePerSample);
            }
        }
    }
}
int main() {
    AVFormatContext* formatCtx = nullptr;
    //打开媒体文件  
    int ret = avformat_open_input(&formatCtx, "../lesson05_ffmpeg/test.mp4", nullptr, nullptr);
    if (ret < 0) {
        std::cout << "Failed to open media file\n";
        return 1;
    }
    //获取媒体流信息
    ret = avformat_find_stream_info(formatCtx, nullptr);
    if (ret < 0) {
        std::cout << "Failed to find stream imformation\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    //查找音频流
    int audioIndex = -1;
    for (unsigned int i = 0;i < formatCtx->nb_streams;++i) {
        AVCodecParameters* codecpar = formatCtx->streams[i]->codecpar;
        if (codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            audioIndex = i;
            break;
        }
    }
    if(audioIndex == -1){
        std::cout << "Audio stream not found\n";
        avformat_close_input(&formatCtx);
        return 1;
    }

    std::cout << "Audio stream Index: " << audioIndex << '\n';
    /*查找音频解码器*/
    //1、获取音频编码参数
    AVCodecParameters* codecpar = formatCtx->streams[audioIndex]->codecpar;
    std::cout << "Audio codec: " << avcodec_get_name(codecpar->codec_id) << '\n';
    //2、查找音频解码器
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        std::cerr << "Audio decoder not found\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "Decoder name: " << decoder->name << '\n';

    std::cout << "Decoder description: "
          << decoder->long_name << '\n';
    /*创建并初始化音频解码器上下文*/
    //1、分配解码器上下文
    AVCodecContext* codecCtx = avcodec_alloc_context3(decoder);
    if (!codecCtx) {
        std::cerr << "Failed to allocate codec context\n";
        avformat_close_input(&formatCtx);
        return 1;   
    }
    //2、复制音频解码器参数
    ret = avcodec_parameters_to_context(codecCtx, codecpar);
    if (ret < 0) {
        std::cerr << "Failed to copy codec parameters\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    //3、打开音频解码器
    ret = avcodec_open2(codecCtx, decoder, nullptr);
    if (ret < 0) {
        std::cerr << "Failed to open audio decoder\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "Audio decoder opened successfully\n";
    std::cout << "Sample rate: "
          << codecCtx->sample_rate << " Hz\n";

    std::cout << "Channels: "
        << codecCtx->ch_layout.nb_channels << '\n';
    /*分配AVPacket和AVFrame*/
    //1、分配对象
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    if (!packet || !frame) {
        std::cerr << "Failed to allocate packet or frame\n";

        av_packet_free(&packet);
        av_frame_free(&frame);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }

    std::cout << "AVPacket and AVFrame allocated successfully\n";
    /*编写音频解码循环*/
    //1?定义计数器
    int audioPacketCount = 0;
    int frameCount = 0;
    int64_t total_Sample = 0;//统计每个声道的采样值数量

    std::ofstream output("output.pcm", std::ios::binary);
    if (!output) {
        std::cerr << "Failed to create PCM file\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }  
    //2、循环读取并筛选数据包
    while ((ret = av_read_frame(formatCtx,packet)) >= 0) {
        if (packet->stream_index == audioIndex) {
            ++audioPacketCount;

            // 将编码音频数据包送入解码器。
            ret = avcodec_send_packet(codecCtx, packet);
            if (ret < 0) {
                std::cerr << "Failed to send audio packet\n";
                av_packet_unref(packet);
                break;
            }
            // 循环接收当前能够输出的全部音频帧。
            while (true) {
                ret = avcodec_receive_frame(codecCtx, frame);
                // 需要更多输入或解码器已经排空时，结束接收循环。
                if (ret == AVERROR(EAGAIN) ||
                    ret == AVERROR_EOF) {
                    break;
                }
                    if (ret < 0) {
                        std::cerr << "Failed to decode audio frame\n";

                        av_frame_free(&frame);
                        av_packet_free(&packet);
                        avcodec_free_context(&codecCtx);
                        avformat_close_input(&formatCtx);

                        return 1;
                    }
                    ++frameCount;
                    // nb_samples 是每个声道的采样值数量。
                    total_Sample += frame->nb_samples;
                    
                    AVSampleFormat sampleFmt =
                    static_cast<AVSampleFormat>(frame->format);

                    std::cout << "Frame: " << frameCount
                            << ", Samples: " << frame->nb_samples
                            << ", Sample rate: " << frame->sample_rate
                            << ", Channels: " << frame->ch_layout.nb_channels
                            << ", Format: " << av_get_sample_fmt_name(sampleFmt)
                        << '\n';
                    writePCM(output,frame);
                    // 释放当前帧引用，继续复用 AVFrame。
                    av_frame_unref(frame);
            }
        }
        // 释放当前数据包引用，继续读取。
        av_packet_unref(packet);
    }
    //3、冲刷解码器
    if (ret == AVERROR_EOF) {
        std::cout << "End of file reached\n";
        // 发送空包，排空解码器内部缓冲。
        ret = avcodec_send_packet(codecCtx, nullptr);
        if (ret < 0) {
            std::cerr << "Failed to flush audio decoder\n";

            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);
            avformat_close_input(&formatCtx);

            return 1;
        }
        while (true) {
            ret = avcodec_receive_frame(codecCtx, frame);
            if (ret == AVERROR_EOF) {
                break;
            }
            if (ret < 0) {
                std::cerr << "Failed to receive remaining audio frame\n";

                av_frame_free(&frame);
                av_packet_free(&packet);
                avcodec_free_context(&codecCtx);
                avformat_close_input(&formatCtx);

                return 1;
            }
            ++frameCount;
            total_Sample += frame->nb_samples;
            writePCM(output,frame);
                std::cout << "Flushed audio frame: "
                    << frameCount << '\n';
            av_frame_unref(frame);
        }
    }
    std::cout << "Total audio packets: "
          << audioPacketCount << '\n';

    std::cout << "Total decoded frames: "
            << frameCount << '\n';

    std::cout << "Total samples per channel: "
            << total_Sample << '\n';
    //4、完善资源释放
    output.close();
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codecCtx);
    avformat_close_input(&formatCtx);
    return 0;
}