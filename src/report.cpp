#include "report.h"

#include <cstdio>

namespace {

bool selfCheck(const SimResult& r, std::string& reason) {
    for (const ProcStat& s : r.stats) {
        if (s.cpuGot != s.cpuTotal) {
            reason = "进程 " + s.pid + " 实得 CPU 与需求不一致";
            return false;
        }
    }
    int lastEnd = 0;
    for (const TimelineSegment& seg : r.timeline) {
        if (seg.begin < lastEnd) {
            reason = "时间线区间重叠";
            return false;
        }
        if (seg.end <= seg.begin) {
            reason = "时间线区间长度非正";
            return false;
        }
        lastEnd = seg.end;
    }
    if (!r.timeline.empty() && r.timeline.back().end != r.makespan) {
        reason = "makespan 与时间线不一致";
        return false;
    }
    reason.clear();
    return true;
}

}  // namespace

void printReport(const SimResult& r, const Config& cfg, bool showEvents) {
    std::printf("=== 阶段2：状态机与基本算法（单 CPU，RR，时间片 %d） ===\n\n", cfg.slice);

    std::printf("进程表：\n");
    std::printf("  %-8s %8s %10s\n", "pid", "到达", "CPU需求");
    for (const ProcStat& s : r.stats) {
        std::printf("  %-8s %8d %10d\n", s.pid.c_str(), s.arrival, s.cpuTotal);
    }

    std::printf("\n时间线：\n");
    for (const TimelineSegment& seg : r.timeline) {
        if (seg.pid.empty()) {
            std::printf("  [%d,%d) <空闲>\n", seg.begin, seg.end);
        } else {
            std::printf("  [%d,%d) %s\n", seg.begin, seg.end, seg.pid.c_str());
        }
    }

    if (showEvents) {
        std::printf("\n状态变化日志（时刻 / 进程 / 事件 / 说明）：\n");
        for (const LogEvent& e : r.events) {
            std::printf("  t=%-3d %-8s %-9s %s\n", e.time,
                        e.pid.empty() ? "-" : e.pid.c_str(),
                        eventName(e.kind), e.detail.c_str());
        }
    }

    std::printf("\n逐进程统计：\n");
    std::printf("  %-8s %6s %6s %6s %8s %6s %6s %7s %8s\n",
                "pid", "到达", "CPU", "实得", "首次响应", "完成", "周转", "带权", "就绪等待");
    for (const ProcStat& s : r.stats) {
        std::printf("  %-8s %6d %6d %6d %8d %6d %6d %7.2f %8d\n",
                    s.pid.c_str(), s.arrival, s.cpuTotal, s.cpuGot,
                    s.response, s.finish, s.turnaround, s.weighted, s.readyWait);
    }

    double util = r.makespan > 0 ? 100.0 * r.cpuBusy / r.makespan : 0.0;
    std::printf("\n全局指标：\n");
    std::printf("  makespan=%d  CPU忙碌=%d  CPU利用率=%.1f%%  上下文切换=%d\n",
                r.makespan, r.cpuBusy, util, r.switches);
    std::printf("  空闲区间：");
    bool anyIdle = false;
    for (const TimelineSegment& seg : r.timeline) {
        if (seg.pid.empty()) {
            std::printf("[%d,%d) ", seg.begin, seg.end);
            anyIdle = true;
        }
    }
    std::printf("%s\n", anyIdle ? "" : "无");

    std::string reason;
    if (selfCheck(r, reason)) {
        std::printf("\n自检：通过（每个进程实得 CPU = 需求；时间线连续且互不重叠）\n");
    } else {
        std::printf("\n自检：失败（%s）\n", reason.c_str());
    }
}