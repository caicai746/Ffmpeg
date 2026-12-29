#include <iostream>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
}

int main(){
    AVFormatContext* formatCtx = nullptr;

    // 打开 MP4 容器，准备解封装。
    int ret = avformat_open_input(&formatCtx,"../lesson05_ffmpeg/test.mp4",nullptr,nullptr);
    if(ret < 0){
        std::cerr << "avformat_open_input failed" << std::endl;
        return 1;
    }
    std::cout << "avformat_open_input success" << std::endl;
    //获取媒体流信息
    ret = avformat_find_stream_info(formatCtx,nullptr);
    if(ret < 0){
        std::cerr << "avformat_find_stream_info failed" << std::endl;
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "Stream Count: "<<formatCtx->nb_streams<< std::endl;
    //查找视频流索引
    int videoIndex = -1;
    int audioIndex = -1;
    // 根据媒体流类型记录视频与音频流的索引。
    for(unsigned int i = 0 ; i < formatCtx -> nb_streams ; ++i){
        AVStream* stream = formatCtx->streams[i];
        AVCodecParameters* codecpar = stream -> codecpar;
        if(codecpar -> codec_type == AVMEDIA_TYPE_VIDEO){
            videoIndex = i;
        }else if(codecpar -> codec_type == AVMEDIA_TYPE_AUDIO){
            audioIndex = i;
        }
    }
    if (videoIndex == -1 && audioIndex == -1) {
    std::cerr << "No audio or video streams found\n";
    avformat_close_input(&formatCtx);
    return 1;
    }
    std::cout << "Video stream index: " << videoIndex << '\n';
    std::cout << "Audio stream index: " << audioIndex << '\n';

    //分配数据包对象
    AVPacket* packet = av_packet_alloc();
    if (!packet) {
        std::cerr << "Failed to allocate AVPacket\n";
        avformat_close_input(&formatCtx);
        return 1;
    }
    std::cout << "AVPacket allocated successfully\n";
    std::cout << "Packet Size: " << packet->size<<std::endl;

    //数据包计数器
    int packetCount = 0;
    int videoCount = 0;
    int audioCount = 0;
    //循环读取数据包
    while((ret = av_read_frame(formatCtx,packet)) >= 0){
        ++packetCount;
        //根据当前数据包获取时间基
        AVStream* stream = formatCtx->streams[packet->stream_index];
        // time_base 表示一个时间戳单位对应的秒数。
        AVRational timeBase = stream->time_base;

        //计算PTS
        if(packet->pts != AV_NOPTS_VALUE){
            // PTS 是显示时间戳，乘以时间基可换算为秒。
            double ptsSeconds = packet->pts * av_q2d(timeBase);
            std::cout << "PTS: " << packet->pts << " (" << ptsSeconds << "s)\n";
        }
        //计算DTS
        if(packet->dts != AV_NOPTS_VALUE){
            // DTS 是解码时间戳，同样使用所属流的时间基。
            double dtsSeconds = packet->dts * av_q2d(timeBase);
            std::cout << "DTS: " << packet->dts << " (" << dtsSeconds << "s)\n";
        }
        // 根据 stream_index 区分数据包所属媒体流。
        if(packet->stream_index == videoIndex){
            ++videoCount;
            std::cout << "Video packet: " << packet->size << "bytes\n";
        }
        else if(packet->stream_index == audioIndex){
            ++audioCount;
            std::cout << "Audio packet: " << packet->size << "bytes\n";
        }
        // 释放本次数据包持有的引用，复用 packet 对象。
        av_packet_unref(packet); 
    }
    if (ret == AVERROR_EOF) {
    std::cout << "End of file reached\n";
    }
    else {
        std::cerr << "Failed to read packet\n";
    }
    std::cout << "\nPacket statistics\n";
    std::cout << "Total packets: " << packetCount << '\n';
    std::cout << "Video packets: " << videoCount << '\n';
    std::cout << "Audio packets: " << audioCount << '\n';
    std::cout << "Total packets: " << packetCount << '\n';
    // 释放数据包对象并关闭输入容器。
    av_packet_free(&packet);
    avformat_close_input(&formatCtx);
    return 0;
}