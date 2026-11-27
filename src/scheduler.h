#pragma once

#include "model.h"

#include <vector>

namespace sched {

// 阶段1：单 CPU、整数时钟、纯 CPU 进程的先来先服务（FCFS）执行。
// 进程行进入就绪队列，按到达顺序获得 CPU，一次运行到结束。
SimResult runStage1(std::vector<PCB> procs, const Config& cfg);

}  // namespace sched