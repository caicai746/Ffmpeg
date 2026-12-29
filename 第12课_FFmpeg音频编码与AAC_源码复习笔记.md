# 第12课 FFmpeg 音频编码与 AAC — 源码复习笔记

源码：[lesson12_audio_encode/main.cpp](./lesson12_audio_encode/main.cpp)（1041 行）

本笔记按实际源码的执行顺序整理。阅读时优先关注 API 的作用、数据的来源和去向，以及调用之间的依赖关系。表中的行号对应当前版本源码。

## 1. 整体流程

```text
lesson09_resample/output.pcm（44100 Hz / S16 / 双声道）
    ↓ 分批读取
SwrContext（S16 → FLTP）
    ↓
AVAudioFifo（缓存已转换的采样数据）
    ↓ 每1024个采样帧取出一次
AVFrame（设置 PTS）
    ↓ AAC 编码
AVPacket
    ↓ 设置流索引、转换时间戳
ADTS 封装器
    ↓
output.aac
```

输入结束后依次冲刷重采样器、处理 FIFO 尾部、冲刷编码器，最后完成封装并释放资源。

### 源码阅读导航

| 模块 | 源码行号 | 复习重点 |
|---|---|---|
| 1. 初始化 | 15–404 | 编码器、Frame、Packet、重采样器、FIFO、输出封装 |
| 2. PCM 读取和格式转换 | 405–520 | 实际读取数量、输出容量、FLTP、FIFO 写入 |
| 3. AAC 编码与封装 | 521–666 | FIFO 取帧、PTS、send/receive、时间基转换 |
| 4. 尾部处理 | 669–977 | 重采样器冲刷、静音填充、编码器冲刷 |
| 5. 统计及资源释放 | 979–1041 | trailer、IO 关闭、对象释放 |

## 2. 模块一 — 初始化

### 2.1 AAC 编码器（15–101 行）

调用顺序：

| 行号 | API / 操作 | 作用 |
|---|---|---|
| 17 | `avcodec_find_encoder(AV_CODEC_ID_AAC)` | 根据编码格式查找 AAC 编码器，得到 AVCodec |
| 35 | `avcodec_alloc_context3(encoder)` | 分配 AVCodecContext，保存本次编码的配置及运行状态 |
| 46–54 | 设置编码参数 | 采样率、采样格式、声道布局、码率、时间基和 Profile |
| 50 | `av_channel_layout_default(..., 2)` | 设置默认双声道布局 |
| 73 | `avcodec_open2(codecCtx, encoder, nullptr)` | 根据配置初始化编码器 |
| 83 | `codecCtx->frame_size` | 获取编码器每帧要求的每声道采样数，本课为 1024 |
| 88 | `av_get_bytes_per_sample(codecCtx->sample_fmt)` | 获取单个采样值的字节数，FLTP 为 4 |

本课编码参数：44100 Hz、FLTP、双声道、128000 bit/s、AAC-LC、时间基 1/44100。

```cpp
codecCtx->sample_rate = 44100;
codecCtx->sample_fmt = AV_SAMPLE_FMT_FLTP;
av_channel_layout_default(&codecCtx->ch_layout, 2);
codecCtx->bit_rate = 128000;
codecCtx->time_base = AVRational(1, 44100);
codecCtx->profile = AV_PROFILE_AAC_LOW;
```

必须先设置参数，再打开编码器，打开成功后读取 frame_size。

### 2.2 编码输入帧与输出数据包（103–150 行）

| 行号 | API / 操作 | 作用 |
|---|---|---|
| 103 | `av_frame_alloc()` | 分配 AVFrame 结构体 |
| 112–114 | 设置 format、sample_rate、nb_samples | 描述音频帧的采样数据 |
| 115 | `av_channel_layout_copy()` | 将编码器的声道布局复制到输入帧 |
| 128 | `av_frame_get_buffer(frame, 0)` | 根据帧属性分配实际采样缓冲区，align 为 0 时由 FFmpeg 选择 |
| 140 | `av_packet_alloc()` | 分配用于接收压缩 AAC 数据的 AVPacket |

双声道 FLTP 的编码输入帧有两个平面，每个平面 1024 × 4 = 4096 字节，总有效数据 8192 字节。实际分配可能包含对齐空间。

### 2.3 重采样器（151–210 行）

| 行号 | API | 作用 |
|---|---|---|
| 160 | `swr_alloc_set_opts2()` | 创建并配置 SwrContext，依次指定输出、输入的声道布局、采样格式及采样率 |
| 189 | `swr_init(swrCtx)` | 初始化重采样器，使其可以执行转换 |

输入是 S16 交错整数 PCM，输出是 FLTP 平面浮点 PCM，两端均为 44100 Hz、双声道。

```cpp
swr_alloc_set_opts2(
    &swrCtx,
    &codecCtx->ch_layout, codecCtx->sample_fmt, codecCtx->sample_rate,
    &inLayout, inSampleFmt, inSampleRate,
    0, nullptr
);
swr_init(swrCtx);
```

### 2.4 FIFO 缓冲区（211–239 行）

| 行号 | API | 作用 |
|---|---|---|
| 212 | `av_audio_fifo_alloc()` | 创建 FIFO，参数依次为采样格式、声道数、初始采样帧容量 |
| 234 | `av_audio_fifo_size(fifo)` | 当前存储的每声道采样数 |
| 238 | `av_audio_fifo_space(fifo)` | 当前剩余可写容量 |

FIFO 缓存任意批次的转换结果，供编码器每次取出 1024 个采样帧。初始容量可以动态增长，写入 API 会在需要时自动扩容。

### 2.5 ADTS 输出封装器（240–354 行）★★★

| 顺序 | 行号 | API / 操作 | 作用 |
|---|---|---|---|
| 1 | 243 | `avformat_alloc_output_context2()` | 创建 ADTS 输出封装上下文 |
| 2 | 267 | `avformat_new_stream()` | 在输出容器中创建音频流 outStream |
| 3 | 284 | `avcodec_parameters_from_context()` | 从编码器上下文复制编码参数到 outStream->codecpar |
| 4 | 302 | 设置 outStream->time_base | 给输出流设置初始时间基 |
| 5 | 314 | `avio_open()` | 以写入模式打开 output.aac 的 IO |
| 6 | 337 | `avformat_write_header()` | 初始化封装器；封装器可能调整流时间基 |

```cpp
avformat_alloc_output_context2(&outFormatCtx, nullptr, "adts", "output.aac");
AVStream* outStream = avformat_new_stream(outFormatCtx, nullptr);
avcodec_parameters_from_context(outStream->codecpar, codecCtx);
outStream->time_base = codecCtx->time_base;
avio_open(&outFormatCtx->pb, "output.aac", AVIO_FLAG_WRITE);
avformat_write_header(outFormatCtx, nullptr);
```

重点理解参数传递：

- 解码：`avcodec_parameters_to_context(codecCtx, stream->codecpar)`，媒体流参数 → 解码器。
- 编码：`avcodec_parameters_from_context(outStream->codecpar, codecCtx)`，编码器参数 → 输出媒体流。

两个函数的第一个参数都是目标，第二个参数都是来源。

AVStream 由 avformat_new_stream 创建，保存输出流的描述信息（codecpar、time_base、index 等）；AAC 实际压缩数据由编码器生成的 AVPacket 提供。封装器结合二者输出 ADTS 文件。

### 2.6 PCM 输入（355–404 行）

- 打开上一课生成的 `../lesson09_resample/output.pcm`，采用二进制读取。
- inSample = 1024，每个 S16 双声道采样帧占 2 × 2 = 4 字节。
- inBufferSize = 1024 × 4 = 4096 字节。
- 初始化输入、转换、编码采样数、编码帧数和数据包数等统计变量。

## 3. 模块二 — PCM 读取与格式转换（405–520 行）

### 3.1 核心调用顺序

| 行号 | API / 操作 | 作用 |
|---|---|---|
| 407–432 | input.read()、input.gcount() | 读取一批数据，得到实际读取字节数并检查采样帧是否完整 |
| 429–431 | bytesRead / inFrameBytes | 计算实际输入采样帧数量 samplesRead |
| 438 | `swr_get_delay(swrCtx, inSampleRate)` | 获取重采样器延迟，以输入采样周期为单位 |
| 441 | `av_rescale_rnd()` | 将延迟与本次输入采样数按采样率比例换算并向上取整，计算输出容量 |
| 449 | `av_frame_alloc()` | 创建临时转换输出帧 convertedFrame |
| 455–463 | 设置输出帧属性、`av_channel_layout_copy()` | 按 FLTP 输出参数配置帧 |
| 472 | `av_frame_get_buffer()` | 分配各声道采样缓冲区 |
| 483 | `swr_convert()` | 将 S16 转换为 FLTP，返回实际输出的每声道采样数 |
| 498 | convertedFrame->nb_samples = convertedSamples | 更新实际有效采样数量 |
| 500 | `av_audio_fifo_write()` | 将实际输出采样数据写入 FIFO |
| 520 | `av_frame_free()` | 释放本批临时转换帧 |

容量计算：

```cpp
int64_t delay = swr_get_delay(swrCtx, inSampleRate);
int outSamples = static_cast<int>(av_rescale_rnd(
    delay + samplesRead,
    codecCtx->sample_rate,
    inSampleRate,
    AV_ROUND_UP
));
```

转换与入队：

```cpp
const uint8_t* inData[1] = { inBuffer.data() };
int convertedSamples = swr_convert(
    swrCtx,
    convertedFrame->extended_data, outSamples,
    inData, samplesRead
);
convertedFrame->nb_samples = convertedSamples;
int written = av_audio_fifo_write(
    fifo,
    reinterpret_cast<void**>(convertedFrame->extended_data),
    convertedSamples
);
```

区分三个变量：

- samplesRead：实际输入采样帧数量。
- outSamples：为输出缓冲区预留的采样帧容量。
- convertedSamples：本次实际转换得到的采样帧数量。

本课源码通过 AVFrame + av_frame_get_buffer 分配转换输出内存。extended_data 是各数据平面的指针数组，适用于平面音频。S16 双声道输入只有一个交错数据平面，FLTP 双声道输出有两个独立平面。

## 4. 模块三 — FIFO 取帧、编码与写文件（521–666 行）★★★

### 4.1 取帧和送入编码器

| 顺序 | 行号 | API / 操作 | 作用 |
|---|---|---|---|
| 1 | 522 | `av_audio_fifo_size()` | 判断是否有足够数据，通过 while 连续处理完整帧 |
| 2 | 526 | `av_frame_make_writable(frame)` | 确保复用的帧缓冲区可安全写入；共享时采用写时复制 |
| 3 | 544 | `av_audio_fifo_read()` | 取出 frameSize 个采样帧，写入 frame->extended_data |
| 4 | 567 | frame->pts = totalEncodedSamples | 使用已成功发送的累计采样数作为当前帧 PTS |
| 5 | 570 | `avcodec_send_frame(codecCtx, frame)` | 向 AAC 编码器送入原始音频帧 |
| 6 | 588–590 | 更新统计 | 发送成功后增加帧计数、累计采样数 |
| 7 | 601 | `avcodec_receive_packet()` | 循环获取编码器输出的 AAC 数据包 |

时间基 1/44100 下，每个采样周期对应一个时间戳单位。前三帧 PTS 为 0、1024、2048；第三帧开始时间为 2048/44100 秒。

编码器内部可能持有帧缓冲区引用，可能延迟输出，因此每次填充复用帧前需要 make_writable；一次 send_frame 后也需要循环 receive_packet。

接收返回值：

| 返回值 | 含义 |
|---|---|
| 0 | 成功获得一个数据包，继续接收 |
| AVERROR(EAGAIN) | 当前需更多输入才能继续输出 |
| AVERROR_EOF | 编码器已经排空 |
| 其他负值 | 编码出错，需要处理 |

### 4.2 封装编码数据包（624–660 行）

```cpp
packet->stream_index = outStream->index;
av_packet_rescale_ts(packet, codecCtx->time_base, outStream->time_base);
int packetBytes = packet->size;
ret = av_interleaved_write_frame(outFormatCtx, packet);
```

| 行号 | API / 操作 | 作用 |
|---|---|---|
| 625 | packet->stream_index | 指定数据包所属输出媒体流 |
| 627 | `av_packet_rescale_ts()` | 将 PTS、DTS 和 duration 转成封装器所使用的流时间基 |
| 634 | 保存 packet->size | 在写入函数接管或重置 Packet 前保存字节数 |
| 637 | `av_interleaved_write_frame()` | 交给封装器，按容器要求组织并写入数据包 |

时间基示例：PTS 48000，源时间基 1/48000，目标时间基 1/1000；转换后 PTS = 1000，对应时间仍为 1 秒。

时间戳 × 时间基 = 实际时间。时间戳转换应使用写 header 后输出流实际的 time_base。

av_interleaved_write_frame 会接管引用计数型数据包中的引用，并重置传入的 Packet，允许继续用于下一次接收。

## 5. 模块四 — 尾部处理与冲刷（669–977 行）★★★

顺序：先排空重采样器 → 处理 FIFO 数据 → 排空编码器。这样下游结束前可以接收到上游剩余数据。

### 5.1 冲刷重采样器（669–783 行）

1. 673、696、703 行：创建 flushFrame，配置 FLTP 参数并分配缓冲区。
2. 726 行：`swr_convert(swrCtx, flushFrame->extended_data, flushSamples, nullptr, 0)`，不再提供新输入，读取延迟数据。
3. 735–745 行：返回 0 表示排空，负数表示失败。
4. 749 行：将实际输出的采样数据写入 FIFO，并更新统计。
5. 771 行：释放 flushFrame。

本次同采样率转换没有额外的冲刷数据。本例冲刷后 FIFO 只剩不足一个完整帧的 372 个采样帧；若未来加入不同采样率转换，需要先处理冲刷后新增的完整 FIFO 帧，再处理不足一帧的部分。

### 5.2 尾部有效数据与静音填充（784–889 行）

| 顺序 | 行号 | API / 操作 | 作用 |
|---|---|---|---|
| 1 | 785 | `av_audio_fifo_size()` | 获取剩余有效采样数量 |
| 2 | 795 | `av_frame_make_writable()` | 确保帧缓冲区可安全修改 |
| 3 | 814 | `av_samples_set_silence()` | 将整个编码输入帧初始化为静音 |
| 4 | 836 | `av_audio_fifo_read()` | 用剩余有效数据覆盖缓冲区前部 |
| 5 | 856 | frameSize - remainingSamples | 计算填充静音的采样数 |
| 6 | 864–865 | 设置 nb_samples 和 PTS | 构造完整的最后一个编码帧 |
| 7 | 868 | `avcodec_send_frame()` | 发送最后一帧 |
| 8 | 884–885 | 更新统计 | 累计编码帧数和实际送入的采样数 |

注意源码采取先填满静音、再覆盖前部有效数据的做法：

```cpp
av_samples_set_silence(
    frame->extended_data, 0, frameSize,
    codecCtx->ch_layout.nb_channels, codecCtx->sample_fmt
);
av_audio_fifo_read(
    fifo, reinterpret_cast<void**>(frame->extended_data),
    remainingSamples
);
frame->nb_samples = frameSize;
frame->pts = totalEncodedSamples;
avcodec_send_frame(codecCtx, frame);
```

set_silence 的第二个参数是静音起始偏移，第三个是需要填充的每声道采样数。源码先从 0 填充 1024 个采样帧，再覆盖前 372 个，最终保留 652 个静音采样帧。

```text
[ 372 个有效采样帧 ][ 652 个静音采样帧 ]
```

PTS 累计数增加完整的 1024，因为实际送入的是整帧。

### 5.3 冲刷 AAC 编码器（890–977 行）

1. 893 行：`avcodec_send_frame(codecCtx, nullptr)`，通知编码器输入已经结束。
2. 912 行：循环 `avcodec_receive_packet()`，直至 AVERROR_EOF。
3. 937、940、950 行：设置流索引、转换时间戳、写入剩余 AAC 数据包。
4. 更新数据包数量和有效编码字节数。

编码器可能存在内部延迟及 AAC 前置采样（priming），输入帧数与输出包数不一定相同。冲刷是获取剩余压缩数据的重要步骤。

## 6. 模块五 — 统计、文件收尾与释放资源（979–1041 行）

| 行号 | API / 操作 | 作用 |
|---|---|---|
| 979–1008 | 输出统计 | 核对输入、转换、编码和 FIFO 状态 |
| 1011 | input.close() | 关闭 PCM 输入文件 |
| 1013 | `av_write_trailer()` | 完成容器收尾 |
| 1019 | `avio_closep(&outFormatCtx->pb)` | 关闭输出 IO |
| 1022 | `avformat_free_context(outFormatCtx)` | 释放输出封装上下文及其流 |
| 1025 | `av_audio_fifo_free(fifo)` | 释放 FIFO |
| 1028 | `swr_free(&swrCtx)` | 释放重采样器 |
| 1031 | `av_channel_layout_uninit(&inLayout)` | 释放独立输入声道布局的资源 |
| 1034–1035 | `av_frame_free()`、`av_packet_free()` | 释放帧和数据包 |
| 1038 | `avcodec_free_context()` | 释放编码器上下文 |

先完成 trailer，再关闭 IO，最后释放封装上下文。资源释放的错误分支也值得阅读，以了解对象的所有权及生命周期。

### 实际验收数据（课程记录）

| 项目 | 数值 |
|---|---:|
| 输入 PCM / 转换后的采样帧 | 88436 |
| 尾部有效采样帧 | 372 |
| 补充静音采样帧 | 652 |
| 送入编码器的 AVFrame | 87 |
| 送入编码器的采样帧 | 89088 |
| 输出 AAC 数据包 | 88 |
| ADTS 文件大小 | 32984 字节 |

89088 = 87 × 1024 = 88436 + 652。程序累计的 packet->size 是压缩数据包字节数，文件大小还包含 ADTS 封装开销。

## 7. 核心 API 调用顺序速查

```text
avcodec_find_encoder
→ avcodec_alloc_context3
→ 设置编码参数
→ avcodec_open2
→ av_frame_alloc / 设置属性 / av_frame_get_buffer
→ av_packet_alloc
→ swr_alloc_set_opts2 / swr_init
→ av_audio_fifo_alloc
→ avformat_alloc_output_context2
→ avformat_new_stream
→ avcodec_parameters_from_context
→ 设置流时间基
→ avio_open / avformat_write_header

循环读取 PCM：
  swr_get_delay / av_rescale_rnd
  → av_frame_alloc / av_frame_get_buffer
  → swr_convert / av_audio_fifo_write
  → av_frame_free（临时转换帧）
  → while FIFO 数据足够：
      av_frame_make_writable / av_audio_fifo_read
      → 设置 PTS
      → avcodec_send_frame
      → 循环 avcodec_receive_packet
          → 设置 stream_index
          → av_packet_rescale_ts
          → av_interleaved_write_frame

输入结束：
  swr_convert（nullptr, 0）反复排空
  → 处理 FIFO 尾部（silence / read / send_frame）
  → avcodec_send_frame（nullptr）
  → 循环 receive_packet 直至 EOF，并封装剩余包
  → av_write_trailer / avio_closep / 释放资源
```

## 8. 个人复习重点

按本次问答中容易混淆的知识点优先阅读：

- [ ] 240–354、624–660 行：输出 AVStream 从哪里来？codecpar 的参数来自哪里？封装器如何使用 Packet 和流信息？
- [ ] 565–631 行：如何根据累计采样数设置 PTS，为什么转换 Packet 时间基？
- [ ] 598–623、890–977 行：编码器为什么可能延迟输出，为什么循环接收和冲刷？
- [ ] 669–889 行：为什么先冲刷重采样器，再处理 FIFO？静音填充的起始偏移和数量分别是什么？
- [ ] 103–150、449–520 行：AVFrame 对象与实际数据缓冲区的分配，FLTP 的数据平面与有效采样数量。

复习时可以对照本笔记先回忆调用顺序，再打开对应源码阅读，最后尝试独立写出其中一个小模块。
