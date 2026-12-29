#include <iostream>
#include <fstream>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <cmath>

int main()
{
    constexpr int width = 640;
    constexpr int height = 480;
    constexpr int bytesPerPixel = 3;

    int rgbSize = width * height * bytesPerPixel;
    //计算YUV420P大小
    // Y 平面保留每个像素的亮度，U/V 的宽高各减半（本课宽高为偶数）。
    constexpr int ySize = width * height;
    constexpr int uvSize = width * height / 4;
    constexpr int yuvSize = ySize + uvSize * 2;
    std::vector<uint8_t> yuv(yuvSize);

    std::vector<uint8_t> rgb(rgbSize);

    //定义三个平面的起始指针
    uint8_t* yPlane = yuv.data();
    uint8_t* uPlane = yuv.data() + ySize;
    uint8_t* vPlane = yuv.data() + ySize + uvSize;

    std::ifstream input("../lesson03_rgb/image.rgb",std::ios::binary);
    if (!input) {
        std::cerr << "Failed to open RGB file\n";
        return 1;
    }
    //将rgb数据读取到rgb向量中
    input.read(reinterpret_cast<char*>(rgb.data()),rgbSize);
    if (!input) {
        std::cerr << "Failed to read RGB data\n";
        return 1;
    }
    input.close();
    std::cout << "RGB data loaded successfully\n";
    std::cout << "RGB size: " << rgb.size() << " bytes\n";

    // 逐像素计算 Y 分量，亮度分辨率与原图相同。
    for(int y = 0 ; y < height ; ++y){
        for(int x = 0 ; x < width ; ++x){
            //将rgb数据转换为yuv420p
            int rgbOffset = (y * width + x) * 3;
            
            int r = rgb[rgbOffset];
            int g = rgb[rgbOffset + 1];
            int b = rgb[rgbOffset + 2];

            // 按有限范围 RGB 转 Y 的公式计算亮度，并限制有效取值。
            double yValue = 16.0 + 0.257 * r + 0.504 * g + 0.098 * b;
            int yOffset = y * width + x;
            yPlane[yOffset] = static_cast<uint8_t>(std::clamp(std::lround(yValue),16L,235L));
        }
    }
    std::cout << "Red Y: " << static_cast<int>(yPlane[0]) << '\n';
    std::cout << "Green Y: " << static_cast<int>(yPlane[width / 2]) << '\n';
    std::cout << "Blue Y: " << static_cast<int>(yPlane[width - 1]) << '\n';

    // 每个 2×2 像素块共用一组 U、V 采样值。
    for(int y = 0 ; y < height ; y+=2){
        for(int x = 0 ; x < width ; x+=2){
            double rSum = 0;
            double gSum = 0;
            double bSum = 0;
            for(int dx = 0 ; dx < 2 ; ++dx){
                for(int dy = 0 ; dy < 2 ; ++dy ){
                    int offset = ((y + dy)*width + x + dx) * 3;
                    rSum += rgb[offset];
                    gSum += rgb[offset + 1];
                    bSum += rgb[offset + 2];
                }
            }
            // 计算 2×2 区域的平均 RGB 值，用于生成色度采样。
            double r = rSum/4.0;
            double g = gSum/4.0;
            double b = bSum/4.0;

            double uValue = 128.0 - 0.148 * r - 0.291 * g + 0.439 * b;
            double vValue = 128.0 + 0.439 * r - 0.368 * g - 0.071 * b;
            // 在宽高减半的 U/V 平面中计算采样值的位置。
            int uvOffset = (y / 2) * (width / 2) + x / 2;

            uPlane[uvOffset] = static_cast<uint8_t>(
                std::clamp(std::lround(uValue), 16L, 240L)
            );

            vPlane[uvOffset] = static_cast<uint8_t>(
                std::clamp(std::lround(vValue), 16L, 240L)
            );
        }
    }

    // 按 Y、U、V 的顺序写出连续的裸 YUV420P 数据。
    std::ofstream output("image.yuv",std::ios::binary);
    if (!output) {
    std::cerr << "Failed to create YUV file\n";
    return 1;
    }

    output.write(reinterpret_cast<const char*>(yuv.data()),yuv.size());
    output.close();
    if (!output) {
    std::cerr << "Failed to write YUV data\n";
    return 1;
    }
    std::cout << "YUV420P generated successfully\n";
    std::cout << "YUV size: " << yuv.size() << " bytes\n";
    return 0;

}