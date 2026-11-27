# CPU 调度器模拟系统 —— 分阶段实现

操作系统课程设计题目 1：**CPU 调度器模拟系统的设计与实现 —— 时间片与优先级**。

本仓库按任务书「四、推荐实现步骤」分阶段提交，每个阶段的代码都可独立构建、运行和测试。

| 阶段 | 内容 | 状态 |
| --- | --- | --- |
| 1）环境与接口 | 定义文本输入、PCB 和日志字段；用一个无需 I/O 的进程跑通输入、执行与输出 | 已完成 |
| 2）状态机与基本算法 | 先做 RR，按顺序加入到达、抢占、退出，再加入阻塞和唤醒；用时间线核对每次进入或离开就绪队列 | 已完成 |
| 3）中期联调 | 合并输入、时钟、RR 和日志；用 RR 与 I/O 用例运行并核对 | 已完成 |
| 4）扩展与对照 | 实现反馈队列、提升及事件原因，保持时钟与 RR 共用；补充同时到达、短作业插入、CPU 空闲用例 | 待开始 |
| 5）整理与验收 | 运行两种策略并导出统计；报告并发事件排序规则 | 待开始 |

---

## 当前阶段：中期联调（RR）

单 CPU、整数时钟，模拟进程从到达到结束的完整状态转换：

```
NEW --到达--> READY --分派--> RUNNING --片段完成且还有 I/O--> BLOCKED --I/O 完成--> READY
                                  |
                                  +--CPU 全部片段完成--> FINISHED
                                  +--时间片到期--> READY（排至队尾）
```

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
./oscs.exe samples/rr_midterm.txt        # 中期 RR 手算用例
./oscs.exe samples/io_wakeup.txt         # CPU 1 -> I/O 2 -> CPU 1
./oscs.exe samples/order_same_time.txt   # 同刻 I/O 唤醒与时间片到期
./oscs.exe samples/interleave.txt        # 运行中到达 + I/O 期间交叉运行
./oscs.exe samples/multi.txt             # 多进程、运行中到达、CPU 空闲
./oscs.exe samples/rr_midterm.txt --slice 1        # 命令行覆盖文件内参数
./oscs.exe samples/rr_midterm.txt --algo rr
./oscs.exe --text "slice 2;P1,0,4;P2,1,2"
printf 'algo rr\nslice 2\nP1,0,2\nP2,3,2\n' | ./oscs.exe -
./oscs.exe --no-events samples/rr_midterm.txt
./oscs.exe --help
```

命令行选项（优先于文件内参数）：

| 选项 | 含义 |
| --- | --- |
| `--algo rr` | 算法；阶段3只支持 RR |
| `--slice N` | 时间片（1..1000000） |
| `--no-events` | 不打印状态变化日志 |
| `-h, --help` | 帮助 |

### 文本输入格式

每行一条记录，支持 `#` 注释与空行：

```
algo rr                  # 参数行：当前仅支持 RR
slice 2                  # 参数行：时间片（正整数）

P1,0,7,2,3               # 进程行：到达 0，CPU 7 -> I/O 2 -> CPU 3
P2,1,4                   # 纯 CPU 进程
```

规则：

- `pid` 唯一，不能为 `IDLE` / `SWITCH`
- 到达时刻 ≥ 0；各片段为正整数；单值 ≤ 1,000,000
- 片段 CPU/I/O 交替，必须以 CPU 开始和结束，**段数为奇数**
- 参数行支持 `slice N`、`algo rr`，`=` 或空格分隔均可
- 校验失败输出带行号的错误，退出码 2

### PCB 字段

| 字段 | 含义 | 当前使用 |
| --- | --- | --- |
| `pid` | 进程标识，唯一 | 是 |
| `arrival` | 到达时刻 | 是 |
| `bursts` | CPU/I/O 片段交替，偶数下标为 CPU | 是 |
| `cpuTotal` / `cpuGot` | CPU 总需求 / 已获得 CPU | 是 |
| `state` | NEW / READY / RUNNING / BLOCKED / FINISHED | 是 |
| `curSegment` / `remaining` | 当前片段下标与剩余时间 | 是 |
| `sliceLeft` | 当前时间片剩余 | 是 |
| `firstRun` / `finish` | 首次运行 / 完成时刻 | 是 |
| `ioFinish` | I/O 完成时刻 | 是 |
| `waitReady` | 处于 READY 状态的时间 | 是 |
| `queueLevel` / `waitInQueue` / `quotaUsed` | 反馈队列级别、队列等待、累计配额 | 预留到阶段4 |
| `preemptCount` / `degradeCount` / `promoteCount` | 抢占 / 降级 / 提升次数 | 预留到阶段4 |

### 日志字段

| 字段 | 含义 |
| --- | --- |
| `time` | 事件发生时刻 |
| `pid` | 相关进程；空闲事件为空 |
| `kind` | `ARRIVE` / `SCHEDULE` / `SLICE` / `BLOCK` / `WAKEUP` / `COMPLETE` / `IDLE` |
| `detail` | 事件说明（原因、片段长度、累计 CPU 等） |

### 同一时刻事件顺序

每个 tick 开始时按以下固定顺序处理：

1. 运行进程 CPU 片段完成 / 进程结束
2. I/O 完成唤醒
3. 新进程到达
4. 时间片到期
5. 调度分派
6. 执行 `[t, t+1)`
7. READY 状态累计就绪等待

I/O 完成与时间片到期同时发生时，先登记唤醒再判定到期，日志在 `SLICE` 行注明该顺序。

### RR 规则

- 就绪队列按入队顺序（FIFO）选取
- 时间片用完且片段未完成 → 排至队尾，重新计时
- 阻塞或结束立即让出 CPU
- 同一进程连续重新调度不计上下文切换
- 无就绪进程时记录 CPU 空闲区间，可直接快进到下一次到达或唤醒

### 输出示例

`samples/rr_midterm.txt`（P1 到达 0 CPU 4；P2 到达 1 CPU 2；时间片 2）：

```
时间线：
  [0,2) P1
  [2,4) P2
  [4,6) P1

状态变化日志：
  t=0   P1  ARRIVE    新进程到达，进入就绪队列
  t=0   P1  SCHEDULE  首次获得 CPU，时间片 2
  t=1   P2  ARRIVE    新进程到达，进入就绪队列
  t=2   P1  SLICE     时间片到期，排至就绪队尾
  t=2   P2  SCHEDULE  首次获得 CPU，时间片 2
  ...

逐进程统计：
  pid  到达  CPU 实得 首次响应 完成 周转 带权 就绪等待
  P1      0    4    4        0    6    6 1.50        2
  P2      1    2    2        1    4    3 1.50        1

全局指标：
  makespan=6  CPU忙碌=6  CPU利用率=100.0%  上下文切换=2
```

### 测试

```bash
bash tests/run_tests.sh
```

覆盖 52 项检查：单进程时间片切分、多进程轮转、运行中到达、CPU 空闲、RR 手算用例、CPU-I/O-CPU 阻塞唤醒、交叉运行、同刻唤醒/到期顺序、命令行参数覆盖、`--text` / stdin、`--no-events`、非法输入退出码、帮助，以及两个中期用例与预期输出的逐字核对。

手算过程与预期结果见 [`tests/expected_output.md`](tests/expected_output.md)，
逐字输出基准为 `tests/expected_rr_midterm.txt`、`tests/expected_io_wakeup.txt`。

### 中期验收命令

| 验收项 | 命令 |
| --- | --- |
| RR 手算 | `./oscs.exe samples/rr_midterm.txt` |
| I/O 空闲与唤醒 | `./oscs.exe samples/io_wakeup.txt` |
| 同刻事件顺序 | `./oscs.exe samples/order_same_time.txt` |
| 现场改时间片 | `./oscs.exe samples/rr_midterm.txt --slice 1` |
| 完整核对 | `bash tests/run_tests.sh` |

---

## 目录结构

```
os/
├─ src/
│  ├─ model.h              PCB、日志、时间线、配置、统计结构
│  ├─ model.cpp            状态与事件名称
│  ├─ parser.h/.cpp        文本负载解析与校验
│  ├─ scheduler.h/.cpp     单 CPU 整数时钟、RR 状态机与 I/O
│  ├─ report.h/.cpp        时间线 / 日志 / 统计输出与自检
│  └─ main.cpp             命令行入口
├─ samples/                验收用例
├─ tests/run_tests.sh      可重复执行的测试入口
├─ build.sh / build.bat
└─ README.md
```

## 指标定义

| 指标 | 定义 |
| --- | --- |
| 首次响应 | 首次运行时刻 − 到达时刻 |
| 完成时刻 | 最后一个 CPU 片段结束的时刻 |
| 周转时间 | 完成时刻 − 到达时刻 |
| 带权周转时间 | 周转时间 / CPU 总需求 |
| 就绪等待 | 只累计处于 READY 状态的时间，不含阻塞时间 |
| CPU 利用率 | 纯 CPU 忙碌时间 / makespan |
| 上下文切换 | 调度到与上一次运行不同的进程的次数；同一进程连续重新调度不计 |

输出带自检：每个进程实得 CPU = 需求、时间线连续且互不重叠、makespan 与时间线一致。

## 边界与假设

- 单 CPU；I/O 完成时刻按整数 tick 处理，不建模设备队列
- 同一进程的多次 I/O 按输入片段顺序串行发生
- RR 在时间片内非抢占；新到达/唤醒不抢占同级运行进程
- 输出为 UTF-8；Windows 控制台自动切换 UTF-8 代码页
- 输入规模上限：单值 ≤ 1,000,000；模拟带时间上限防死循环

## 版本记录

- v0.1（阶段1）：文本输入与校验、完整 PCB/日志字段、单 CPU 无 I/O FCFS 执行、时间线与统计、21 项测试。
- v0.2（阶段2）：完整 CPU/I-O 片段、RR 时间片轮转、阻塞与延时唤醒、同刻事件排序、42 项测试。
- v0.3（阶段3）：命令行参数覆盖、中期验收用例、同刻事件样例、预期输出逐字核对、52 项测试。