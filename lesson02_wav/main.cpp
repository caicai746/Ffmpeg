#include <iostream>
#include <fstream>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>

struct AudioFormat {
    uint16_t audioFormat;//音频编码格式
    uint16_t channels;//声道数
    uint32_t sampleRate;//采样率
    uint32_t byteRate;//每秒音频字节数
    uint16_t blockAlign;//每个采样帧字节数
    uint16_t bitsPerSample;//位深
};

int main() {
    // 以二进制方式打开上一课生成的 WAV 文件。
    std::ifstream input("../lesson01_pcm/tone.wav", std::ios::binary);
    if (!input) {
        std::cerr << "open file failed" << std::endl;
        return -1;
    }
    char riff[4];
    uint32_t riffSize = 0;
    char wave[4];
    char chunkID[4];
    uint32_t chunkSize = 0;


    // 读取 RIFF 头，确认容器类型为 WAVE。
    input.read(riff, 4);
    input.read(
        reinterpret_cast<char*>(&riffSize),
        sizeof(riffSize)
    );
    input.read(wave, 4);
    if (!input ||
        std::memcmp(riff, "RIFF", 4) != 0 ||
        std::memcmp(wave, "WAVE", 4) != 0) {
        std::cerr << "Invalid WAV file\n";
        return 1;
    }
    std::cout << "RIFF ID: "
        << std::string(riff, 4) << '\n';

    std::cout << "RIFF size: "
        << riffSize << '\n';

    std::cout << "Format: "
        << std::string(wave, 4) << '\n';


    AudioFormat format{};
    //pcm数据缓冲区
    std::vector<char> pcmData;
    // 逐块读取 Chunk ID 和长度，直到文件末尾。
    while (input.read(chunkID, 4)) {
        if (!input.read(
            reinterpret_cast<char*>(&chunkSize),
            sizeof(chunkSize))) {
            std::cerr << "Failed to read chunk size\n";
            return 1;
        }

        std::cout << "Chunk ID: " << std::string(chunkID, 4)
            << ", Size: " << chunkSize << '\n';

        // fmt 块保存采样率、声道数、位深等参数。
        if (std::memcmp(chunkID, "fmt ", 4) == 0) {
            if (chunkSize < 16) {
                std::cerr << "Invalid fmt chunk size\n";
                return 1;
            }
            input.read(reinterpret_cast<char*>(&format.audioFormat), 2);
            input.read(reinterpret_cast<char*>(&format.channels), 2);
            input.read(reinterpret_cast<char*>(&format.sampleRate), 4);
            input.read(reinterpret_cast<char*>(&format.byteRate), 4);
            input.read(reinterpret_cast<char*>(&format.blockAlign), 2);
            input.read(reinterpret_cast<char*>(&format.bitsPerSample), 2);

            if (!input) {
                std::cerr << "Failed to read fmt chunk\n";
                return 1;
            }
            // 跳过 fmt 扩展字段及奇数字节长度对应的填充字节。
            input.seekg(
                static_cast<std::streamoff>(chunkSize) - 16 + chunkSize % 2,
                std::ios::cur
            );
        }
        // data 块保存实际的 PCM 采样数据。
        else if (std::memcmp(chunkID, "data", 4) == 0) {
            pcmData.resize(chunkSize);
            input.read(pcmData.data(), chunkSize);
            if (!input) {
                std::cerr << "Failed to read PCM data\n";
                return 1;
            }

            // Chunk 按 2 字节对齐，奇数长度需要跳过一个填充字节。
            input.seekg(chunkSize % 2, std::ios::cur);
        }
        // 跳过未知块，使读取位置移动到下一个 Chunk。
        else {
            input.seekg(
                static_cast<std::streamoff>(chunkSize) + chunkSize % 2,
                std::ios::cur
            );
        }
    }
    std::cout << "\nAudio information\n";
    std::cout << "Audio format: " << format.audioFormat << '\n';
    std::cout << "Channels: " << format.channels << '\n';
    std::cout << "Sample rate: " << format.sampleRate << '\n';
    std::cout << "Byte rate: " << format.byteRate << '\n';
    std::cout << "Block align: " << format.blockAlign << '\n';
    std::cout << "Bits per sample: " << format.bitsPerSample << '\n';

    if (format.byteRate == 0 || pcmData.empty()) {
        std::cerr << "Missing audio format or PCM data\n";
        return 1;
    }

    // 音频时长 = PCM 总字节数 / 每秒字节数。
    double duration =
        static_cast<double>(pcmData.size()) / format.byteRate;

    std::cout << "PCM data size: " << pcmData.size() << " bytes\n";
    std::cout << "Duration: " << duration << " seconds\n";

    std::cout << "open file success" << std::endl;

    // 将提取出的原始 PCM 数据保存为裸音频文件。
    std::ofstream output("extracted.pcm", std::ios::binary);

    if (!output) {
        std::cerr << "Failed to create PCM file\n";
        return 1;
    }
    output.write(
        pcmData.data(),
        pcmData.size()
    );
    output.close();

    if (!output) {
        std::cerr << "Failed to write PCM file\n";
        return 1;
    }

    std::cout << "PCM file extracted successfully\n";

    return 0;
}