#include <iostream>
#include <fstream>
#include <cstdint>
#include <vector>

int main()
{
    // RGB24 每个像素由 R、G、B 三个字节组成。
    constexpr int width = 640;
    constexpr int height = 480;
    constexpr int bytesPerPixel = 3;

    // stride 表示每行占用的字节数，此处图像紧密排列。
    constexpr int stride = width * bytesPerPixel;
    constexpr int imageSize = stride * height;
    std::vector<uint8_t> image(imageSize);

    std::cout << "Width: " << width << '\n';
    std::cout << "Height: " << height << '\n';
    std::cout << "Stride: " << stride << '\n';
    std::cout << "Image size: " << image.size() << " bytes\n";

    // 逐行逐列遍历像素，生成红、绿、蓝三段色条。
    for(int y = 0 ; y < height ; y++){
        for(int x = 0 ; x < width ; x++){
            // 像素偏移量 = 行起始字节位置 + 列内字节偏移。
            int offset = y * stride + x * bytesPerPixel;
            if (x < width / 3) {
                image[offset]     = 255;
                image[offset + 1] = 0;
                image[offset + 2] = 0;
            }
            else if (x < width * 2 / 3) {
                image[offset]     = 0;
                image[offset + 1] = 255;
                image[offset + 2] = 0;
            }
            else {
                image[offset]     = 0;
                image[offset + 1] = 0;
                image[offset + 2] = 255;
            }
    }
}

    // 以二进制方式保存连续排列的 RGB 数据。
    std::ofstream output("image.rgb",std::ios::binary);
    if(!output){
        std::cerr<<"open file failed"<<std::endl;
        return -1;
    }

    output.write(reinterpret_cast<const char*>(image.data()),image.size());
    output.close();
    if (!output) {
    std::cerr << "Failed to write RGB data\n";
    return 1;
    }

    std::cout << "RGB image generated successfully\n";
    return 0;
}