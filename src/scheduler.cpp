#include "scheduler.h"

#include <algorithm>
#include <climits>
#include <deque>
#include <stdexcept>
#include <string>

namespace sched {

namespace {

void appendSegment(SimResult& r, int begin, int end, const std::string& pid) {
    if (begin >= end) return;
    if (!r.timeline.empty()) {
        TimelineSegment& last = r.timeline.back();
        if (last.end == begin && last.pid == pid) {
            last.end = end;
            return;
        }
    }
    r.timeline.push_back(TimelineSegment{begin, end, pid});
}

}  // namespace

SimResult runRR(std::vector<PCB> procs, const Config& cfg) {
    if (cfg.slice <= 0) throw std::logic_error("时间片必须为正整数");
    if (procs.empty()) throw std::logic_error("至少需要一个进程");

    SimResult r;
    const int n = static_cast<int>(procs.size());

    for (PCB& p : procs) {
        p.state = ProcState::New;
        p.curSegment = 0;
        p.remaining = p.bursts[0];
        p.cpuGot = 0;
        p.sliceLeft = cfg.slice;
        p.waitReady = 0;
        p.firstRun = -1;
        p.finish = -1;
        p.ioFinish = -1;
    }

    long long limit = 1000;
    for (const PCB& p : procs) {
        limit += p.arrival;
        for (int b : p.bursts) limit += b;
    }
    limit += 1000;

    std::deque<int> ready;
    int running = -1;
    int lastPid = -1;
    int t = 0;
    int finished = 0;

    auto event = [&](int time, const std::string& pid, EventKind kind, const std::string& detail) {
        r.events.push_back(LogEvent{time, pid, kind, detail});
    };

    while (finished < n) {
        // ① 上一 tick 内运行进程完成了 CPU 片段
        if (running >= 0) {
            PCB& p = procs[running];
            if (p.remaining == 0) {
                p.curSegment++;
                if (p.curSegment >= static_cast<int>(p.bursts.size())) {
                    p.state = ProcState::Finished;
                    p.finish = t;
                    ++finished;
                    event(t, p.pid, EventKind::Complete,
                          "CPU 全部片段完成，进程结束（累计获得 CPU " +
                              std::to_string(p.cpuGot) + "）");
                } else {
                    int ioLen = p.bursts[p.curSegment];
                    p.curSegment++;
                    p.remaining = p.bursts[p.curSegment];
                    p.state = ProcState::Blocked;
                    p.ioFinish = t + ioLen;
                    event(t, p.pid, EventKind::Block,
                          "CPU 片段结束，进入 I/O " + std::to_string(ioLen) +
                              " 个时间单位");
                }
                running = -1;
            }
        }

        // ② I/O 完成唤醒（先于时间片到期判定）
        bool hadWakeup = false;
        for (int i = 0; i < n; ++i) {
            PCB& p = procs[i];
            if (p.state != ProcState::Blocked || p.ioFinish != t) continue;
            hadWakeup = true;
            p.state = ProcState::Ready;
            p.sliceLeft = cfg.slice;
            event(t, p.pid, EventKind::Wakeup, "I/O 完成，唤醒进入就绪队列");
            ready.push_back(i);
        }

        // ③ 新进程到达
        for (int i = 0; i < n; ++i) {
            PCB& p = procs[i];
            if (p.state != ProcState::New || p.arrival != t) continue;
            p.state = ProcState::Ready;
            p.sliceLeft = cfg.slice;
            event(t, p.pid, EventKind::Arrive, "新进程到达，进入就绪队列");
            ready.push_back(i);
        }

        // ④ 时间片到期
        if (running >= 0 && procs[running].sliceLeft <= 0) {
            PCB& p = procs[running];
            p.state = ProcState::Ready;
            p.sliceLeft = cfg.slice;
            event(t, p.pid, EventKind::Slice,
                  "时间片到期，排至就绪队尾" +
                      std::string(hadWakeup
                                      ? "；同一时刻有 I/O 唤醒，已先登记唤醒再判定到期"
                                      : ""));
            ready.push_back(running);
            running = -1;
        }

        // ⑤ 调度分派
        if (running < 0 && !ready.empty()) {
            int idx = ready.front();
            ready.pop_front();
            PCB& p = procs[idx];
            p.state = ProcState::Running;
            p.sliceLeft = cfg.slice;
            bool first = p.firstRun < 0;
            if (first) p.firstRun = t;
            if (lastPid >= 0 && lastPid != idx) ++r.switches;
            event(t, p.pid, EventKind::Schedule,
                  std::string(first ? "首次获得 CPU" : "从就绪队列获得 CPU") +
                      "，时间片 " + std::to_string(cfg.slice));
            lastPid = idx;
            running = idx;
        }

        if (finished == n) break;

        // CPU 与就绪队列都空闲时直接快进到下一个到达或唤醒时刻
        if (running < 0 && ready.empty()) {
            int nextT = INT_MAX;
            for (const PCB& p : procs) {
                if (p.state == ProcState::New) nextT = std::min(nextT, p.arrival);
                else if (p.state == ProcState::Blocked) nextT = std::min(nextT, p.ioFinish);
            }
            if (nextT > t) {
                appendSegment(r, t, nextT, "");
                event(t, "", EventKind::Idle, "CPU 空闲，等待进程到达或 I/O 唤醒");
                t = nextT;
                continue;
            }
        }

        // ⑥ 执行 [t, t+1)
        if (running >= 0) {
            PCB& p = procs[running];
            appendSegment(r, t, t + 1, p.pid);
            --p.remaining;
            --p.sliceLeft;
            ++p.cpuGot;
        } else {
            appendSegment(r, t, t + 1, "");
        }

        // ⑦ 就绪等待只累计 READY 状态时间
        for (PCB& p : procs) {
            if (p.state == ProcState::Ready) ++p.waitReady;
        }

        ++t;
        if (t > limit) {
            throw std::runtime_error("模拟超过时间上限，可能存在无法推进的进程");
        }
    }

    r.procs = procs;
    r.makespan = t;
    for (const TimelineSegment& seg : r.timeline) {
        if (!seg.pid.empty()) r.cpuBusy += seg.end - seg.begin;
    }

    for (const PCB& p : procs) {
        ProcStat s;
        s.pid = p.pid;
        s.arrival = p.arrival;
        s.cpuTotal = p.cpuTotal;
        s.cpuGot = p.cpuGot;
        s.firstRun = p.firstRun;
        s.finish = p.finish;
        s.response = p.firstRun - p.arrival;
        s.turnaround = p.finish - p.arrival;
        s.weighted = p.cpuTotal > 0 ? static_cast<double>(s.turnaround) / p.cpuTotal : 0.0;
        s.readyWait = p.waitReady;
        r.stats.push_back(s);
    }
    return r;
}

}  // namespace sched