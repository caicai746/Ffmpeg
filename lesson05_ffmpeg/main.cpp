#include<iostream>
// FFmpeg 提供 C 接口，使用 extern "C" 避免 C++ 名称修饰。
extern "C"{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
}

int main(){
    std::cout << "FFmpeg version : "
              << av_version_info()<<'\n';

    // 打开媒体容器并获取格式上下文。
    AVFormatContext* formatCtx = nullptr;
    int ret = avformat_open_input(&formatCtx,"test.mp4",nullptr,nullptr);
    
    if(ret < 0){
        std::cerr << "avformat_open_input failed" << std::endl;
        return 1;
    }
    std::cout << "avformat_open_input success" << std::endl;

    // 读取必要的数据，获取各媒体流的编码信息。
    ret = avformat_find_stream_info(formatCtx,nullptr);
    if (ret < 0) {
    std::cerr << "Failed to find stream information\n";
    avformat_close_input(&formatCtx);
    return 1;
    }

    // 输出容器格式、时长和总码率。
    std::cout << "Container: "<<formatCtx->iformat->name<< '\n';
    if(formatCtx->duration != AV_NOPTS_VALUE){
        // 容器时长使用 AV_TIME_BASE 单位，转换为秒。
        double duration = static_cast<double>(formatCtx->duration)/AV_TIME_BASE;
        std::cout << "Duration: " << duration << "s\n";
        std::cout << "Total bit Rate: " << formatCtx->bit_rate << "bit/s\n"; 
    }

    std::cout << "Stream information found successfully\n";
    std::cout << "Stream count: "<<formatCtx->nb_streams << '\n';

    // 遍历容器中的所有媒体流。
    for(unsigned int i = 0 ; i < formatCtx->nb_streams ; ++i){
        AVStream* stream = formatCtx->streams[i];
        std::cout <<"Stream index: "<<stream->index<<'\n';
        // codecpar 保存当前媒体流的编码参数。
        AVCodecParameters* codecpar = stream->codecpar;
        if(codecpar->codec_type == AVMEDIA_TYPE_VIDEO){
            std::cout << "Stream Type: Video\n";
            std::cout << "Codec: " << avcodec_get_name(codecpar->codec_id) << '\n';
            std::cout << "Width: " << codecpar->width << '\n';
            std::cout << "Height " << codecpar->height << '\n';
            // 将有理数形式的平均帧率转换为浮点数。
            double fps = av_q2d(stream->avg_frame_rate);
            std::cout << "FPS: " << fps << '\n';
        }
        // 音频流主要关注采样率、声道布局和码率。
        else if(codecpar->codec_type == AVMEDIA_TYPE_AUDIO){
            std::cout << "Stream Type: Audio\n";
            std::cout << "Codec: "<< avcodec_get_name(codecpar->codec_id) << '\n';
            std::cout << "Sample Rate: "<< codecpar->sample_rate << "Hz\n";
            std::cout << "Channels: "<<codecpar->ch_layout.nb_channels << '\n';
            std::cout << "Bit Rate: "<<codecpar->bit_rate << "bps\n";

        }
        else{
            std::cout << "Stream Type: Unknown\n";
        }
    }
    // 关闭输入文件并释放格式上下文。
    avformat_close_input(&formatCtx);
    return 0;
}