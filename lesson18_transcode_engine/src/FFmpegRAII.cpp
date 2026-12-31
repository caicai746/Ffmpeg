#include "FFmpegRAII.h"

//释放编码器上下文
void CodecContextDeleter::operator()(AVCodecContext* ctx) const noexcept {
    avcodec_free_context(&ctx);
}