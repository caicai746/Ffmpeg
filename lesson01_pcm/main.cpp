#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <numbers>
#include <vector>

// 本课直接将 int16_t 的内存字节写入 PCM 文件，因此要求小端字节序（s16le）。
static_assert(std::endian::native == std::endian::little);

// 按小端顺序写入指定字节数的整数，用于构造 WAV 文件头。
void writeLittleEndian(std::ostream& output, std::uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) {
        // 每次取最低 8 位并写入一个字节，再将剩余字节向右移动。
        output.put(static_cast<char>(value & 0xff));
        value >>= 8;
    }
}

// 将 PCM 数据封装为 WAV，方便使用普通播放器试听。
// WAV 文件头记录采样率、声道数、位深等参数，详细结构将在下一课学习。
bool writeWav(const std::vector<std::int16_t>& samples,
              std::uint32_t sampleRate, std::uint16_t channels)
{
    constexpr std::uint16_t bitsPerSample = 16;  // 每个采样值的位深
    const std::uint16_t blockAlign = channels * sizeof(std::int16_t);  // 每个采样帧的字节数
    const auto dataSize = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));  // PCM 数据总字节数

    std::ofstream output("tone.wav", std::ios::binary);

    // RIFF 文件头及 fmt 格式块。
    output.write("RIFF", 4);
    writeLittleEndian(output, 36 + dataSize, 4);  // WAV 文件总字节数减去 8
    output.write("WAVEfmt ", 8);
    writeLittleEndian(output, 16, 4);             // PCM fmt 块的内容长度
    writeLittleEndian(output, 1, 2);              // 音频格式编号，1 表示线性 PCM
    writeLittleEndian(output, channels, 2);       // 声道数
    writeLittleEndian(output, sampleRate, 4);     // 采样率（Hz）
    writeLittleEndian(output, sampleRate * blockAlign, 4);  // 每秒 PCM 数据的字节数
    writeLittleEndian(output, blockAlign, 2);     // 每个采样帧的字节数
    writeLittleEndian(output, bitsPerSample, 2);  // 每个采样值的位深（bit）

    // data 数据块包含数据长度以及原始 PCM 字节。
    output.write("data", 4);
    writeLittleEndian(output, dataSize, 4);
    output.write(reinterpret_cast<const char*>(samples.data()), dataSize);
    output.close();
    return static_cast<bool>(output);
}

int main()
{
    // 音频参数：修改这些常量即可生成具有不同特征的 PCM 音频。
    constexpr int sampleRate = 48000;       // 采样率：每秒每个声道采集 48000 个采样值
    constexpr int durationSeconds = 2;      // 音频时长（秒）
    constexpr int channels = 1;             // 声道数：1 为单声道，2 为双声道
    constexpr double frequencyHz = 440.0;   // 正弦波频率（Hz），决定音调
    constexpr double amplitude = 0.5;       // 归一化振幅（0~1），控制信号振幅

    // 采样帧总数 = 采样率 × 时长；每个采样帧包含 channels 个采样值。
    // 使用 int16_t 表示 16 位有符号整数 PCM，每个采样值占 2 字节。
    constexpr int frameCount = sampleRate * durationSeconds;
    std::vector<std::int16_t> samples;
    samples.reserve(frameCount * channels);  // 提前预留所有声道所需的存储空间

    // 外层循环按时间顺序生成每一个采样帧。
    for (int n = 0; n < frameCount; ++n) {
        // 第 n 个采样时刻 t = n / sampleRate（秒），使用浮点除法保留小数。
        const double t = static_cast<double>(n) / sampleRate;

        // 正弦波公式 y(t) = A × sin(2πft)。
        // A 为振幅，f 为声音频率，2πft 为当前相位（弧度）。
        // 当前参数下 signal 的范围为 [-0.5, 0.5]。
        const double signal = amplitude * std::sin(2.0 * std::numbers::pi * frequencyHz * t);

        // 量化：将归一化浮点信号映射到 16 位有符号整数范围。
        // 32767 是 int16_t 的最大正值，lround 将结果舍入到最近的整数。
        const auto sample = static_cast<std::int16_t>(std::lround(signal * 32767.0));

        // 按交错方式存储同一时刻各声道的采样值。
        // 双声道布局为 L0 R0 L1 R1 ...，此处两个声道使用相同振幅。
        for (int channel = 0; channel < channels; ++channel) {
            samples.push_back(sample);
        }
    }

    // PCM 数据总大小 = 采样值总数 × 每个采样值占用的字节数。
    // 当前参数：48000 × 2 秒 × 1 声道 × 2 字节 = 192000 字节。
    const auto byteCount = samples.size() * sizeof(std::int16_t);

    // 以二进制模式打开文件，避免 Windows 文本模式转换原始音频字节。
    std::ofstream pcm("tone.pcm", std::ios::binary);

    // vector 的采样值在内存中连续存储。
    // 将起始地址转换为 const char*，通过 write 原样写入 byteCount 个字节。
    // PCM 文件只包含采样数据，播放时需另外提供采样率、位深及声道数。
    pcm.write(reinterpret_cast<const char*>(samples.data()), byteCount);
    pcm.close();  // 完成缓冲数据写入并关闭文件

    // 检查 PCM 输出流状态，并额外生成可直接播放的 WAV 文件。
    if (!pcm || !writeWav(samples, sampleRate, channels)) {
        std::cerr << "Failed to write audio files.\n";
        return 1;
    }

    // 输出音频参数和数据大小，便于验证 PCM 数据量计算公式。
    std::cout << "Sample rate: " << sampleRate << " Hz\n"
              << "Channels: " << channels << '\n'
              << "Frames: " << frameCount << '\n'
              << "PCM bytes: " << byteCount << '\n'
              << "Generated tone.pcm and tone.wav\n";
}
