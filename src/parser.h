#pragma once

#include "model.h"

#include <stdexcept>
#include <string>
#include <vector>

struct InputData {
    Config config;
    std::vector<PCB> procs;
};

// 输入校验失败，消息带行号
class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& msg) : std::runtime_error(msg) {}
};

// 解析文本负载。进程行格式：pid,到达时刻,CPU[,I/O,CPU...]（段数为奇数）
InputData parseInput(const std::string& text);