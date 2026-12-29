#include <iostream>
#include <cstdint>
#include <fstream>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavcodec/bsf.h>
#include <libavutil/avutil.h>
#include <libavutil/mathematics.h>
}
//从时间戳文件中读取并恢复一个视频数据包的时间戳
bool restoreVideoTimestamp(std::ifstream& timestampFile, AVPacket* packet) {
    int64_t pts = 0;
    int64_t dts = 0;
    int64_t duration = 0;
    // 读取当前视频数据包的时间戳
    if (!(timestampFile >> pts >> dts >> duration)) {
        std::cerr << "读取视频数据包时间戳失败\n";
        return false;
    }
    //恢复原始编码器生成的时间戳
    packet->pts = pts;
    packet->dts = dts;
    packet->duration = duration > 0 ? duration : 1;
    return true;
}
int main() {
    //定义视频输入解封装上下文
    AVFormatContext* videoFormatCtx = nullptr;
    //打开视频文件
    int ret = avformat_open_input(
        &videoFormatCtx,
        "../lesson11_video_encode/output.h264",
        nullptr,
        nullptr
    );
    if (ret < 0) {
        std::cerr << "打开H.264视频文件失败\n";
        return 1;
    }

    std::cout << "H.264视频文件打开成功\n";
    //探测输入视频文件的媒体流信息
    ret = avformat_find_stream_info(videoFormatCtx, nullptr);
    if (ret < 0) {
        std::cerr << "获取视频媒体流信息失败\n";
        avformat_close_input(&videoFormatCtx);
        return 1;
    }

    std::cout << "视频媒体流信息获取成功\n";
    //查找输入视频流索引
    int videoIndex = -1;
    for (unsigned int i = 0;i < videoFormatCtx->nb_streams;++i) {
        if (videoFormatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {

            videoIndex = i;
            break;
        }
    }

    if (videoIndex == -1) {
        std::cerr << "未找到输入视频流\n";
        avformat_close_input(&videoFormatCtx);
        return 1;
    }

    std::cout << "输入视频流索引：" << videoIndex << '\n';
    //获取输入视频流
    AVStream* inVideoStream = videoFormatCtx->streams[videoIndex];
    //获取视频编码参数
    AVCodecParameters* videoCodecpar = inVideoStream->codecpar;


    // 输出输入视频的基本参数
    std::cout << "视频编码格式："
        << avcodec_get_name(videoCodecpar->codec_id)
        << '\n';

    std::cout << "视频宽度："
        << videoCodecpar->width << '\n';

    std::cout << "视频高度："
        << videoCodecpar->height << '\n';

    std::cout << "视频平均帧率："
        << av_q2d(inVideoStream->avg_frame_rate)
        << " FPS\n";

    std::cout << "输入视频流时间基："
        << inVideoStream->time_base.num << "/"
        << inVideoStream->time_base.den << '\n';

    std::cout << "视频附加编码信息大小："
        << videoCodecpar->extradata_size
        << " 字节\n";

    //定义音频输入解封装上下文
    AVFormatContext* audioFormatCtx = nullptr;
    //打开音频文件
    ret = avformat_open_input(
        &audioFormatCtx,
        "../lesson12_audio_encode/output.aac",
        nullptr,
        nullptr
    );
    if (ret < 0) {
        std::cerr << "打开AAC音频文件失败\n";

        avformat_close_input(&videoFormatCtx);
        return 1;
    }

    std::cout << "AAC音频文件打开成功\n";
    //获取输入音频文件的媒体流信息
    ret = avformat_find_stream_info(audioFormatCtx, nullptr);
    if (ret < 0) {
        std::cerr << "获取音频媒体流信息失败\n";

        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "音频媒体流信息获取成功\n";
    int audioIndex = -1;
    for (unsigned int i = 0;i < audioFormatCtx->nb_streams;++i) {
        if (audioFormatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            audioIndex = i;
            break;
        }
    }
    if (audioIndex == -1) {
        std::cerr << "未找到输入音频流\n";

        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "输入音频流索引：" << audioIndex << '\n';
    //获取输入音频流
    AVStream* inAudioStream = audioFormatCtx->streams[audioIndex];
    //获取音频编码参数
    AVCodecParameters* audioCodecpar = inAudioStream->codecpar;
    // 输出输入音频的基本参数
    std::cout << "音频编码格式："
        << avcodec_get_name(audioCodecpar->codec_id)
        << '\n';

    std::cout << "音频采样率："
        << audioCodecpar->sample_rate << " Hz\n";

    std::cout << "音频声道数："
        << audioCodecpar->ch_layout.nb_channels << '\n';

    std::cout << "输入音频流时间基："
        << inAudioStream->time_base.num << "/"
        << inAudioStream->time_base.den << '\n';

    std::cout << "音频附加编码信息大小："
        << audioCodecpar->extradata_size
        << " 字节\n";
    //定义MP4封装上下文
    AVFormatContext* outFormatCtx = nullptr;
    //创建MP4格式的封装上下文
    ret = avformat_alloc_output_context2(
        &outFormatCtx,
        nullptr,
        "mp4",
        "output.mp4"
    );
    // 检查MP4输出封装上下文是否创建成功
    if (ret < 0 || !outFormatCtx) {
        std::cerr << "创建MP4输出封装上下文失败\n";

        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "MP4输出封装上下文创建成功\n";
    // 输出MP4封装器的基本信息
    std::cout << "输出封装格式："
        << outFormatCtx->oformat->name << '\n';

    std::cout << "输出封装格式描述："
        << outFormatCtx->oformat->long_name << '\n';

    std::cout << "当前输出媒体流数量："
        << outFormatCtx->nb_streams << '\n';

    //创建mp4输出视频流
    AVStream* outVideoStream = avformat_new_stream(outFormatCtx, nullptr);
    // 检查视频流是否创建成功
    if (!outVideoStream) {
        std::cerr << "创建输出视频流失败\n";

        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "输出视频流创建成功\n";
    //将输入视频流的参数复制到输出视频流
    ret = avcodec_parameters_copy(outVideoStream->codecpar, videoCodecpar);
    if (ret < 0) {
        std::cerr << "复制视频编码参数失败\n";

        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    //清除原有容器的编码标识，由MP4封装器重新选择
    outVideoStream->codecpar->codec_tag = 0;
    //设置输出视频流的初始时间基
    outVideoStream->time_base = AVRational(1, 25);
    //设置输出视频流的平均帧率
    outVideoStream->avg_frame_rate = AVRational(25, 1);
    std::cout << "视频编码参数复制成功\n";
    //创建mp4输出音频流
    AVStream* outAudioStream = avformat_new_stream(outFormatCtx, nullptr);
    if (!outAudioStream) {
        std::cerr << "创建输出音频流失败\n";

        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "输出音频流创建成功\n";
    //将输入音频流的编码复制到输出音频流
    ret = avcodec_parameters_copy(outAudioStream->codecpar, audioCodecpar);
    if (ret < 0) {
        std::cerr << "复制音频编码参数失败\n";

        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }
    //清除原有容器的编码标识
    outAudioStream->codecpar->codec_tag = 0;
    //设置输出音频流的时间基
    outAudioStream->time_base = AVRational(1, audioCodecpar->sample_rate);
    std::cout << "音频编码参数复制成功\n";
    // 输出MP4媒体流信息
    std::cout << "输出媒体流总数："
        << outFormatCtx->nb_streams << '\n';

    std::cout << "输出视频流索引："
        << outVideoStream->index << '\n';

    std::cout << "输出音频流索引："
        << outAudioStream->index << '\n';

    std::cout << "输出视频流时间基："
        << outVideoStream->time_base.num << "/"
        << outVideoStream->time_base.den << '\n';

    std::cout << "输出音频流时间基："
        << outAudioStream->time_base.num << "/"
        << outAudioStream->time_base.den << '\n';

    //查找ACC码流格式转换过滤器
    const AVBitStreamFilter* aacFilter = av_bsf_get_by_name("aac_adtstoasc");
    if (!aacFilter) {
        std::cerr << "未找到AAC码流过滤器\n";

        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "AAC码流过滤器查找成功\n";
    //定义aac码流过滤器上下文
    AVBSFContext* aacBsfCtx = nullptr;
    //分配码流过滤器上下文
    ret = av_bsf_alloc(aacFilter, &aacBsfCtx);
    if (ret < 0) {
        std::cerr << "分配AAC码流过滤器上下文失败\n";

        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }
    //设置过滤器的输入参数
    ret = avcodec_parameters_copy(aacBsfCtx->par_in, audioCodecpar);
    if (ret < 0) {
        std::cerr << "复制AAC过滤器输入参数失败\n";

        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }
    //设置过滤器输入时间基=
    aacBsfCtx->time_base_in = inAudioStream->time_base;
    //初始化码流过滤器
    ret = av_bsf_init(aacBsfCtx);
    if (ret < 0) {
        std::cerr << "初始化AAC码流过滤器失败\n";

        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "AAC码流过滤器初始化成功\n";

    //以写入模式打开MP4输出文件
    ret = avio_open(
        &outFormatCtx->pb,
        "output.mp4",
        AVIO_FLAG_WRITE
    );
    // 检查输出文件是否打开成功
    if (ret < 0) {
        std::cerr << "打开MP4输出文件失败\n";

        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    //初始化MP4封装器并写入文件头
    ret = avformat_write_header(outFormatCtx, nullptr);
    // 检查文件头是否写入成功
    if (ret < 0) {
        std::cerr << "写入MP4文件头失败\n";

        avio_closep(&outFormatCtx->pb);
        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "MP4文件头写入成功\n";
    // 输出封装器最终采用的视频流时间基
    std::cout << "最终输出视频流时间基："
        << outVideoStream->time_base.num << "/"
        << outVideoStream->time_base.den << '\n';

    // 输出封装器最终采用的音频流时间基
    std::cout << "最终输出音频流时间基："
        << outAudioStream->time_base.num << "/"
        << outAudioStream->time_base.den << '\n';
    std::cout << "MP4输出文件打开成功\n";
    //分配视频数据包
    AVPacket* videoPacket = av_packet_alloc();
    //分配音频数据包
    AVPacket* audioPacket = av_packet_alloc();
    // 检查数据包是否分配成功
    if (!videoPacket || !audioPacket) {
        std::cerr << "分配音视频数据包失败\n";

        av_packet_free(&videoPacket);
        av_packet_free(&audioPacket);
        avio_closep(&outFormatCtx->pb);
        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "音视频数据包分配成功\n";
    //分配用于接收过滤后的AAC数据的数据包
    AVPacket* filteredAudioPacket = av_packet_alloc();
    if (!filteredAudioPacket) {
        std::cerr << "分配过滤后音频数据包失败\n";

        av_packet_free(&videoPacket);
        av_packet_free(&audioPacket);
        avio_closep(&outFormatCtx->pb);
        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    //打开视频时间戳文件
    std::ifstream timestampFile("../lesson11_video_encode/timestamps.txt");
    if (!timestampFile) {
        std::cerr << "打开视频时间戳文件失败\n";

        av_packet_free(&videoPacket);
        av_packet_free(&audioPacket);
        avio_closep(&outFormatCtx->pb);
        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "视频时间戳文件打开成功\n";
    //读取原始视频编码器时间基
    AVRational videoEncoderTimeBase{};
    if (!(timestampFile >> videoEncoderTimeBase.num
        >> videoEncoderTimeBase.den) ||
        videoEncoderTimeBase.num <= 0 ||
        videoEncoderTimeBase.den <= 0) {

        std::cerr << "读取视频编码器时间基失败\n";

        av_packet_free(&videoPacket);
        av_packet_free(&audioPacket);
        avio_closep(&outFormatCtx->pb);
        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }
    std::cout << "原始视频编码器时间基："
        << videoEncoderTimeBase.num << "/"
        << videoEncoderTimeBase.den << '\n';


    //读取第一个视频数据包
    int videoRet = av_read_frame(
        videoFormatCtx,
        videoPacket
    );
    if (videoRet == 0) {
        std::cout << "视频数据包读取成功\n";

        std::cout << "视频数据包大小："
            << videoPacket->size << " 字节\n";
        if (!restoreVideoTimestamp(timestampFile, videoPacket)) {
            av_packet_free(&videoPacket);
            av_packet_free(&audioPacket);
            avio_closep(&outFormatCtx->pb);
            av_bsf_free(&aacBsfCtx);
            avformat_free_context(outFormatCtx);
            avformat_close_input(&audioFormatCtx);
            avformat_close_input(&videoFormatCtx);

            return 1;
        }
        std::cout << "视频数据包时间戳恢复成功\n";

        std::cout << "视频数据包PTS："
            << videoPacket->pts << '\n';

        std::cout << "视频数据包DTS："
            << videoPacket->dts << '\n';

        std::cout << "视频数据包持续时间："
            << videoPacket->duration << '\n';
    }
    else {
        std::cerr << "读取视频数据包失败\n";
    }
    //读取第一个音频数据包
    int audioRet = av_read_frame(
        audioFormatCtx,
        audioPacket
    );

    if (audioRet == 0) {
        std::cout << "音频数据包读取成功\n";

        std::cout << "音频数据包大小："
            << audioPacket->size << " 字节\n";

        std::cout << "音频数据包PTS："
            << audioPacket->pts << '\n';

        std::cout << "音频数据包DTS："
            << audioPacket->dts << '\n';

        std::cout << "音频数据包持续时间："
            << audioPacket->duration << '\n';
    }
    else {
        std::cerr << "读取音频数据包失败\n";
    }
    //将ADTS格式的AAC数据包发送给码流过滤器
    ret = av_bsf_send_packet(aacBsfCtx, audioPacket);
    if (ret < 0) {
        std::cerr << "发送AAC数据包到过滤器失败\n";

        av_packet_free(&filteredAudioPacket);
        av_packet_free(&videoPacket);
        av_packet_free(&audioPacket);
        avio_closep(&outFormatCtx->pb);
        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }
    //获取处理后的AAC编码数据包
    ret = av_bsf_receive_packet(aacBsfCtx, filteredAudioPacket);
    if (ret < 0) {
        std::cerr << "接收过滤后的AAC数据包失败\n";

        av_packet_free(&filteredAudioPacket);
        av_packet_free(&videoPacket);
        av_packet_free(&audioPacket);
        avio_closep(&outFormatCtx->pb);
        av_bsf_free(&aacBsfCtx);
        avformat_free_context(outFormatCtx);
        avformat_close_input(&audioFormatCtx);
        avformat_close_input(&videoFormatCtx);

        return 1;
    }

    std::cout << "AAC数据包格式转换成功\n";

    std::cout << "转换后的AAC数据包大小："
        << filteredAudioPacket->size
        << " 字节\n";

    //记录当前是否存在待写入的数据包
    bool hasVideo = true;
    bool hasAudio = true;
    //统计成功封装的数据包数量
    int videoPacketCount = 0;
    int audioPacketCount = 0;
    //只要任意一个输入文件还有数据，就继续封装
    while (hasAudio || hasVideo)
    {
        //判断本次是否写入视频数据包
        bool writeVideo = false;
        if (hasAudio && hasVideo) {
            //比较2个数据包的解码时间
            writeVideo = av_compare_ts(
                videoPacket->dts,
                videoEncoderTimeBase,
                filteredAudioPacket->dts,
                aacBsfCtx->time_base_out
            ) <= 0;
        }
        else {
            //只有视频，继续写入视频
            writeVideo = hasVideo;
        }

        if (writeVideo) {
            //写入视频并读取下一个数据包
            //将视频时间戳转换到输出视频流时间基
            av_packet_rescale_ts(
                videoPacket,
                videoEncoderTimeBase,
                outVideoStream->time_base
            );
            //设置输出视频流索引
            videoPacket->stream_index = outVideoStream->index;
            videoPacket->pos = -1;
            //将视频数据包写入MP4封装器
            ret = av_interleaved_write_frame(
                outFormatCtx,
                videoPacket
            );
            if (ret < 0) {
                std::cerr << "写入视频数据包失败\n";
                break;
            }
            ++videoPacketCount;
            std::cout << "成功写入视频数据包："
                << videoPacketCount << '\n';

            //读取下一个数据包
            videoRet = av_read_frame(videoFormatCtx, videoPacket);
            if (videoRet == AVERROR_EOF) {
                hasVideo = false;
                std::cout << "视频文件读取结束\n";
            }
            else if (videoRet < 0) {
                std::cerr << "读取视频数据包失败\n";
                ret = videoRet;
                break;
            }
            else {
                // 恢复新读取的视频数据包时间戳
                if (!restoreVideoTimestamp(timestampFile, videoPacket)) {
                    ret = -1;
                    break;
                }
            }
        }
        else {
            //写入音频并读取下一个数据包
            // 将音频时间戳转换到输出音频流时间基
            av_packet_rescale_ts(
                filteredAudioPacket,
                aacBsfCtx->time_base_out,
                outAudioStream->time_base
            );

            // 设置输出音频流索引
            filteredAudioPacket->stream_index = outAudioStream->index;
            filteredAudioPacket->pos = -1;

            // 将音频数据包写入MP4封装器
            ret = av_interleaved_write_frame(
                outFormatCtx,
                filteredAudioPacket
            );

            if (ret < 0) {
                std::cerr << "写入音频数据包失败\n";
                break;
            }

            ++audioPacketCount;

            std::cout << "成功写入音频数据包："
                << audioPacketCount << '\n';

            // 读取下一个ADTS AAC数据包
            audioRet = av_read_frame(audioFormatCtx, audioPacket);

            if (audioRet == AVERROR_EOF) {
                hasAudio = false;
                std::cout << "音频文件读取结束\n";
            }
            else if (audioRet < 0) {
                std::cerr << "读取音频数据包失败\n";
                ret = audioRet;
                break;
            }
            else {
                // 将AAC数据包发送给码流过滤器
                ret = av_bsf_send_packet(aacBsfCtx, audioPacket);

                if (ret < 0) {
                    std::cerr << "发送AAC数据包失败\n";
                    break;
                }

                // 接收移除ADTS头后的AAC数据包
                ret = av_bsf_receive_packet(
                    aacBsfCtx,
                    filteredAudioPacket
                );

                if (ret < 0) {
                    std::cerr << "接收过滤后的AAC数据包失败\n";
                    break;
                }
            }
        }
    }
    // 输出封装统计信息
    std::cout << "视频数据包总数："
        << videoPacketCount << '\n';

    std::cout << "音频数据包总数："
        << audioPacketCount << '\n';
    // 保存音视频数据包封装结果
    bool muxSuccess = !hasVideo && !hasAudio && ret >= 0;
    // 完成MP4输出封装
    ret = av_write_trailer(outFormatCtx);

    if (ret < 0) {
        std::cerr << "完成MP4输出封装失败\n";
    }

    // 关闭MP4输出文件
    int closeRet = avio_closep(&outFormatCtx->pb);

    if (closeRet < 0) {
        std::cerr << "关闭MP4输出文件失败\n";
    }
    // 释放过滤后的音频数据包
    av_packet_free(&filteredAudioPacket);
    // 释放视频数据包
    av_packet_free(&videoPacket);

    // 释放音频数据包
    av_packet_free(&audioPacket);
    // 释放AAC码流过滤器上下文
    av_bsf_free(&aacBsfCtx);
    // 释放MP4输出封装上下文
    avformat_free_context(outFormatCtx);

    // 释放音频输入解封装上下文
    avformat_close_input(&audioFormatCtx);

    // 释放视频输入解封装上下文
    avformat_close_input(&videoFormatCtx);
    // 关闭视频时间戳文件
    timestampFile.close();

    return !muxSuccess || ret < 0 || closeRet < 0 ? 1 : 0;
}