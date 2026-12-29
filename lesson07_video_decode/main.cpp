#include <iostream>
#include <fstream>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
}
//定义写入YUV文件的函数
void writeYUV420P(std::ofstream &output,AVFrame* frame){
    //写入Y平面
    for(int y = 0 ; y < frame -> height ; ++y){
        // linesize 是实际行跨度，每行只写 width 个有效字节，跳过填充。
        output.write(reinterpret_cast<const char*>(frame->data[0] + y*frame->linesize[0]),frame->width);
    }
    //写入U/V平面
    for(int plane = 1 ; plane < 3 ; ++plane){
        // 本课使用偶数宽高，U/V 平面的宽和高均为 Y 的一半。
        for(int y = 0 ; y < frame->height/2;++y){
            output.write(reinterpret_cast<const char*>(frame->data[plane] + y*frame->linesize[plane]),frame->width/2);
        }
    }
}
int main(){
    AVFormatContext* formatCtx = nullptr;

    // 打开媒体容器，准备获取编码视频流。
    int ret = avformat_open_input(
        &formatCtx,
        "../lesson05_ffmpeg/test.mp4",
        nullptr,
        nullptr
    );

    if(ret < 0){
        std::cerr << "avformat_open_input failed" << std::endl;
        return 1;
    }
    //获取媒体流信息
    ret = avformat_find_stream_info(formatCtx,nullptr);
    if(ret < 0){
        std::cerr << "Failed to find stream information\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    //查找视频流
    int videoIndex = -1;
    for(unsigned int i = 0 ; i < formatCtx->nb_streams;++i){
        AVCodecParameters* codecpar = formatCtx->streams[i]->codecpar;

        if(codecpar -> codec_type == AVMEDIA_TYPE_VIDEO){
            videoIndex = i;
            break;
        }
    }
    if (videoIndex == -1) {
        std::cerr << "Video stream not found\n";
        avformat_close_input(&formatCtx);
        return 1;
    }

    std::cout << "Video stream index: " << videoIndex << '\n';

    //查找视频解码器
    AVCodecParameters* codecpar = formatCtx->streams[videoIndex]->codecpar;
    std::cout << "Video codec: " << avcodec_get_name(codecpar->codec_id) << '\n';
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        std::cerr << "Decoder not found\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "Decoder Name: " << decoder->name << '\n';
    std::cout << "Decoder Description: " << decoder->long_name << '\n';

    //分配解码器上下文
    AVCodecContext* codecCtx = avcodec_alloc_context3(decoder);
    if (!codecCtx) {
        std::cerr << "Failed to allocate codec context\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    //复制编码参数
    ret = avcodec_parameters_to_context(codecCtx,codecpar);
    if (ret < 0) {
        std::cerr << "Failed to copy codec parameters\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    //打开解码器:解码器和解码器上下文已经关联起来了
    ret = avcodec_open2(codecCtx,decoder,nullptr);
    if (ret < 0) {
        std::cerr << "Failed to open decoder\n";
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "Decoder opened successfully\n";

    //分配数据包和视频帧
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
    //定义视频数据包计数器和视频帧计数器
    int videoPacketCount = 0;
    int frameCount = 0;
    std::ofstream output("output.yuv",std::ios::binary);
    if(!output){
        std::cerr << "Failed to Create YUV file\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
    }
    //循环读取并筛选视频数据包
    while((ret = av_read_frame(formatCtx,packet)) >= 0){
        if(packet -> stream_index == videoIndex){

            videoPacketCount++;

            // 将当前压缩视频数据包送入解码器。
            ret = avcodec_send_packet(codecCtx,packet);
            if (ret < 0) {
                std::cerr << "Failed to send packet: " << ret << '\n';
                av_packet_unref(packet);
                break;
            }
            std::cout << "Video packet sent: "
                        << videoPacketCount << '\n';
            
            // 一个数据包可能产生多个帧，因此循环接收。
            while(true){
                ret = avcodec_receive_frame(codecCtx,frame);//从解码器中取出已经解码完成的帧
                // EAGAIN 表示需要更多输入，EOF 表示解码器已排空。
                if(ret == AVERROR(EAGAIN) || ret == AVERROR_EOF){
                    break;
                }
                if(ret < 0){
                    std::cerr << "Failed to decode frame\n";
                    av_frame_free(&frame);
                    av_packet_free(&packet);
                    avcodec_free_context(&codecCtx);
                    avformat_close_input(&formatCtx);

                    return 1;
                }
                ++frameCount;
                    std::cout << "Decoded frame: " << frameCount
              << ", Width: " << frame->width
              << ", Height: " << frame->height
              << ", Format: " << frame->format
              << '\n';
            //调用写入函数
            if(frame->format == AV_PIX_FMT_YUV420P){
                writeYUV420P(output,frame);
            }
                // 释放当前视频帧的引用，复用 AVFrame。
                av_frame_unref(frame);

            }
        }
        // 释放数据包引用，再读取下一个数据包。
        av_packet_unref(packet);
    }
    std::cout << "Total video packets: "
          << videoPacketCount << '\n';
    //冲刷解码器
    if(ret == AVERROR_EOF){
        std::cout << "End of file reached\n";
        // 发送空包进入排空模式，取出缓冲中的剩余帧。
        ret = avcodec_send_packet(codecCtx,nullptr);
        if (ret < 0) {
        std::cerr << "Failed to flush decoder\n";

        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codecCtx);
        avformat_close_input(&formatCtx);

        return 1;
        }
        // 继续接收延迟输出的帧，直到解码器返回 EOF。
        while(true){
            ret = avcodec_receive_frame(codecCtx,frame);
            
            if(ret == AVERROR_EOF){
                break;
            }

            if (ret < 0) {
            std::cerr << "Failed to receive remaining frame\n";

            av_frame_free(&frame);
            av_packet_free(&packet);
            avcodec_free_context(&codecCtx);
            avformat_close_input(&formatCtx);
            return 1;
        }
            ++frameCount;
            std::cout << "Flushed frame: " << frameCount << '\n';
            if(frame->format == AV_PIX_FMT_YUV420P){
                writeYUV420P(output,frame);
            }
            av_frame_unref(frame);
    }
    }
        std::cout << "Total decoded frames: "
          << frameCount << '\n';


    //释放解码器上下文
    output.close();
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codecCtx);
    avformat_close_input(&formatCtx);


    return 0;
}