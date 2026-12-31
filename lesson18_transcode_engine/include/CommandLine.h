#pragma once

#include "TranscodeConfig.h"

// 输出命令行帮助信息
void printUsage();

// 解析命令行参数
bool parseArguments(
    int argc,
    char* argv[],
    TranscodeConfig& config
);