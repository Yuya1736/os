#include "scheduler.h"

#include <algorithm>
#include <deque>
#include <stdexcept>

namespace sched {

SimResult runStage1(std::vector<PCB> procs, const Config& cfg) {
    (void)cfg;
    SimResult r;
    const int n = static_cast<int>(procs.size());

    for (const PCB& p : procs) {
        if (p.bursts.size() != 1) {
            throw std::logic_error("阶段1只接受无 I/O 的进程：" + p.pid);
        }
        if (p.remaining <= 0) {
            throw std::logic_error("CPU 片段必须为正整数：" + p.pid);
        }
    }

    // 到达顺序（同一时刻按输入顺序）
    std::vector<int> order(n);
    for (int i = 0; i < n; ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return procs[a].arrival < procs[b].arrival;
    });

    std::deque<int> ready;
    size_t nextArrival = 0;
    int finished = 0;
    int t = 0;

    auto arrive = [&](int idx) {
        PCB& p = procs[idx];
        p.state = ProcState::Ready;
        r.events.push_back({p.arrival, p.pid, EventKind::Arrive,
                            "到达，CPU 需求 = " + std::to_string(p.cpuTotal)});
        ready.push_back(idx);
    };

    while (finished < n) {
        while (nextArrival < order.size() && procs[order[nextArrival]].arrival <= t) {
            arrive(order[nextArrival]);
            ++nextArrival;
        }

        if (ready.empty()) {
            if (nextArrival >= order.size()) break;
            int nextTime = procs[order[nextArrival]].arrival;
            if (nextTime > t) {
                r.timeline.push_back({t, nextTime, ""});
                r.events.push_back({t, "", EventKind::Idle,
                                    "CPU 空闲，等待 " + procs[order[nextArrival]].pid + " 到达"});
                t = nextTime;
            }
            continue;
        }

        int idx = ready.front();
        ready.pop_front();
        PCB& p = procs[idx];
        p.state = ProcState::Running;
        if (p.firstRun < 0) p.firstRun = t;

        r.events.push_back({t, p.pid, EventKind::Schedule,
                            "FCFS 调度，运行 CPU 片段，需要 " + std::to_string(p.remaining)});

        int end = t + p.remaining;
        // 运行期间到达的进程按实际时刻记录，排在完成事件之前
        while (nextArrival < order.size() && procs[order[nextArrival]].arrival < end) {
            arrive(order[nextArrival]);
            ++nextArrival;
        }

        r.timeline.push_back({t, end, p.pid});
        p.cpuGot += p.remaining;
        p.remaining = 0;
        p.state = ProcState::Finished;
        p.finish = end;
        t = end;
        ++finished;

        r.events.push_back({t, p.pid, EventKind::Complete, "CPU 片段完成，进程结束"});
    }

    r.procs = procs;
    r.makespan = r.timeline.empty() ? 0 : r.timeline.back().end;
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
        s.readyWait = s.turnaround - s.cpuTotal;
        r.stats.push_back(s);
    }
    return r;
}

}  // namespace sched