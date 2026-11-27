# CPU 调度器模拟系统 —— 分阶段实现

操作系统课程设计题目 1：**CPU 调度器模拟系统的设计与实现 —— 时间片与优先级**。

本仓库按任务书「四、推荐实现步骤」分阶段提交，每个阶段的代码都可独立构建、运行和测试。

| 阶段 | 内容 | 状态 |
| --- | --- | --- |
| 1）环境与接口 | 定义文本输入、PCB 和日志字段；用一个无需 I/O 的进程跑通输入、执行与输出 | 已完成 |
| 2）状态机与基本算法 | 先做 RR，按顺序加入到达、抢占、退出，再加入阻塞和唤醒；用时间线核对每次进入或离开就绪队列 | 待开始 |
| 3）中期联调 | 合并输入、时钟、RR 和日志；用 RR 与 I/O 用例运行并核对 | 待开始 |
| 4）扩展与对照 | 实现反馈队列、提升及事件原因，保持时钟与 RR 共用；补充同时到达、短作业插入、CPU 空闲用例 | 待开始 |
| 5）整理与验收 | 运行两种策略并导出统计；报告并发事件排序规则 | 待开始 |

---

## 阶段 1：环境与接口

本阶段只建立最小可运行的纵向链路：

```
文本输入 → 解析并校验 → PCB 就绪队列 → 单 CPU 整数时钟执行 → 时间线 / 日志 / 统计输出
```

范围约定：

- 单 CPU，整数时钟，每个 tick 执行 `[t, t+1)`
- 进程为**纯 CPU**（无 I/O），FCFS 调度，一次运行到结束
- 已定义完整 PCB 字段与日志字段，为后续阶段预留
- 输出带自检：每个进程实得 CPU = 需求、时间线连续且互不重叠

### 构建

依赖 C++17 标准库，无第三方组件。

```bash
./build.sh            # Linux / WSL / MSYS
```

```bat
build.bat             :: Windows MinGW
```

等价命令：

```bash
g++ -std=c++17 -O2 -Wall -Wextra -o oscs.exe \
    src/main.cpp src/model.cpp src/parser.cpp src/scheduler.cpp src/report.cpp
```

### 运行

```bash
./oscs.exe samples/single.txt
./oscs.exe samples/multi.txt
./oscs.exe --text "P1,0,4;P2,1,2"      # 分号分隔
printf 'P1,0,2\nP2,3,2\n' | ./oscs.exe -
./oscs.exe --no-events samples/single.txt
./oscs.exe --help
```

### 文本输入格式（阶段1）

每行一条记录，支持 `#` 注释与空行：

```
pid,到达时刻,CPU
```

示例：

```
# 阶段1最小用例：一个无需 I/O 的进程
P1,0,4
```

规则：

- `pid` 唯一，不能为 `IDLE` / `SWITCH`
- 到达时刻 ≥ 0，CPU 为正整数，单值 ≤ 1,000,000
- 阶段1只接受单段 CPU；带 I/O 的 `pid,到达,CPU,I/O,CPU...` 会被明确拒绝（阶段2起支持）
- 参数行 `slice N` / `slice=N` 可写，阶段1解析但不生效（留给阶段2）

校验失败输出带行号的错误，退出码 2。

### PCB 字段

| 字段 | 含义 | 阶段1使用 |
| --- | --- | --- |
| `pid` | 进程标识，唯一 | 是 |
| `arrival` | 到达时刻 | 是 |
| `bursts` | CPU/I/O 片段交替，偶数下标为 CPU | 是（仅单段） |
| `cpuTotal` | CPU 总需求 | 是 |
| `cpuGot` | 已获得 CPU | 是 |
| `state` | READY / RUNNING / BLOCKED / FINISHED | 是 |
| `curSegment` / `remaining` | 当前片段下标与剩余时间 | 是 |
| `queueLevel` | 反馈队列级别 | 预留 |
| `sliceLeft` | 当前时间片剩余 | 预留 |
| `waitReady` / `waitInQueue` | 累计就绪等待 / 当前队列等待 | 预留 |
| `quotaUsed` | 当前队列累计配额 | 预留 |
| `firstRun` / `finish` | 首次运行 / 完成时刻 | 是 |
| `ioFinish` | I/O 完成时刻 | 预留 |
| `preemptCount` / `degradeCount` / `promoteCount` | 抢占 / 降级 / 提升次数 | 预留 |

### 日志字段

| 字段 | 含义 |
| --- | --- |
| `time` | 事件发生时刻 |
| `pid` | 相关进程；空闲事件为空 |
| `kind` | `ARRIVE` / `SCHEDULE` / `COMPLETE` / `IDLE` |
| `detail` | 事件说明（原因、需求、等待对象等） |

### 输出示例

`samples/multi.txt`：

```
=== 阶段1：环境与接口（单 CPU，无 I/O，FCFS） ===

时间线：
  [0,4) P1
  [4,6) P3
  [6,8) <空闲>
  [8,11) P2

状态变化日志（时刻 / 进程 / 事件 / 说明）：
  t=0   P1       ARRIVE    到达，CPU 需求 = 4
  t=0   P1       SCHEDULE  FCFS 调度，运行 CPU 片段，需要 4
  t=2   P3       ARRIVE    到达，CPU 需求 = 2
  t=4   P1       COMPLETE  CPU 片段完成，进程结束
  ...
  t=6   -        IDLE      CPU 空闲，等待 P2 到达
  ...

全局指标：
  makespan=11  CPU忙碌=9  CPU利用率=81.8%  上下文切换=0
  空闲区间：[6,8)
```

### 测试

```bash
bash tests/run_tests.sh
```

覆盖 21 项检查：构建、单进程链路、多进程 FCFS 顺序、运行中到达与空闲区间、`--text` / stdin 输入、`--no-events`、非法输入退出码、帮助。

---

## 目录结构

```
os/
├─ src/
│  ├─ model.h              PCB、日志、时间线、统计结构
│  ├─ model.cpp            状态与事件名称
│  ├─ parser.h/.cpp        文本输入解析与校验
│  ├─ scheduler.h/.cpp     单 CPU 整数时钟，阶段1为 FCFS
│  ├─ report.h/.cpp        时间线 / 日志 / 统计输出与自检
│  └─ main.cpp             命令行入口
├─ samples/                验收用例
├─ tests/run_tests.sh      可重复执行的测试入口
├─ build.sh / build.bat
└─ README.md
```

## 边界与假设（阶段1）

- 单 CPU；同一时刻完成事件先于到达事件写入日志
- 就绪队列 FIFO；纯 CPU 进程一次运行到结束
- 输出为 UTF-8；Windows 控制台自动切换 UTF-8 代码页
- 输入规模上限：单值 ≤ 1,000,000

## 版本记录

- v0.1（阶段1）：文本输入与校验、完整 PCB/日志字段、单 CPU 无 I/O FCFS 执行、时间线与统计、21 项测试。