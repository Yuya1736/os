#pragma once

#include <string>
#include <vector>

// 进程状态：新建（未到达）/ 就绪 / 运行 / 阻塞 / 结束
enum class ProcState { New, Ready, Running, Blocked, Finished };

const char* stateName(ProcState s);

// 日志事件类型
enum class EventKind { Arrive, Schedule, Complete, Block, Wakeup, Slice, Idle };

const char* eventName(EventKind k);

// 进程控制块。阶段1只用到 pid/arrival/remaining/cpuTotal/cpuGot/状态/首末时刻，
// 其余字段是课程设计要求的完整 PCB 字段，供后续阶段使用。
struct PCB {
    std::string pid;        // 进程标识，唯一
    int arrival = 0;        // 到达时刻
    std::vector<int> bursts; // CPU/I/O 片段交替，偶数下标为 CPU（阶段1只允许 1 段）
    int cpuTotal = 0;       // CPU 总需求 = 所有 CPU 片段之和
    int cpuGot = 0;         // 已获得的 CPU 时间

    ProcState state = ProcState::New;
    int curSegment = 0;     // 当前片段下标
    int remaining = 0;      // 当前片段剩余时间
    int queueLevel = 0;     // 反馈队列级别 L0/L1/L2
    int sliceLeft = 0;      // 当前时间片剩余
    int waitReady = 0;      // 累计就绪等待
    int waitInQueue = 0;    // 当前队列内等待
    int quotaUsed = 0;      // 当前队列累计 CPU 配额
    int firstRun = -1;      // 首次运行时刻
    int finish = -1;        // 完成时刻
    int ioFinish = -1;      // I/O 完成时刻
    int preemptCount = 0;   // 被抢占次数
    int degradeCount = 0;   // 降级次数
    int promoteCount = 0;   // 提升次数
};

// 日志字段：时刻、进程、事件类型、说明
struct LogEvent {
    int time = 0;
    std::string pid;               // 空闲事件为空
    EventKind kind = EventKind::Idle;
    std::string detail;
};

// 时间线区间：pid 为空表示 CPU 空闲
struct TimelineSegment {
    int begin = 0;
    int end = 0;
    std::string pid;
};

enum class Mode { RR };

struct Config {
    Mode mode = Mode::RR;
    int slice = 2;   // RR 时间片
};

// 逐进程统计
struct ProcStat {
    std::string pid;
    int arrival = 0;
    int cpuTotal = 0;
    int cpuGot = 0;
    int firstRun = -1;
    int finish = -1;
    int response = 0;      // 首次响应 = firstRun - arrival
    int turnaround = 0;    // 周转 = finish - arrival
    double weighted = 0.0; // 带权周转 = turnaround / cpuTotal
    int readyWait = 0;     // 就绪等待
};

struct SimResult {
    std::vector<PCB> procs;
    std::vector<TimelineSegment> timeline;
    std::vector<LogEvent> events;
    std::vector<ProcStat> stats;
    int makespan = 0;      // 最后一个区间结束时刻
    int cpuBusy = 0;       // 纯 CPU 忙碌时间
    int switches = 0;      // 上下文切换次数
};