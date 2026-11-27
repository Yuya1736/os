#pragma once

#include "model.h"

// 打印进程表、时间线、状态变化日志、逐进程统计与全局指标
void printReport(const SimResult& r, const Config& cfg, bool showEvents);