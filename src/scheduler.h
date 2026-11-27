#pragma once

#include "model.h"

#include <vector>

namespace sched {

// 阶段2：单 CPU、整数时钟、RR 时间片轮转。
// 支持进程到达、CPU 片段完成、I/O 阻塞与延时唤醒、时间片到期、进程结束。
SimResult runRR(std::vector<PCB> procs, const Config& cfg);

}  // namespace sched