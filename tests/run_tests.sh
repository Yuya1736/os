#!/usr/bin/env bash
# 阶段1测试入口：构建 + 冒烟检查
set -u
cd "$(dirname "$0")/.."

./build.sh > /dev/null || { echo "FAIL: 构建失败"; exit 1; }

pass=0
fail=0
ok()  { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); echo "FAIL: $1"; }

# 1. 单进程：最小可运行链路
out=$(./oscs.exe samples/single.txt)
echo "$out" | grep -q "\[0,4) P1" && ok || bad "single 时间线"
echo "$out" | grep -q "makespan=4" && ok || bad "single makespan"
echo "$out" | grep -q "CPU利用率=100.0%" && ok || bad "single CPU 利用率"
echo "$out" | grep -q "t=0 *P1 *SCHEDULE" && ok || bad "single 调度日志"
echo "$out" | grep -q "t=4 *P1 *COMPLETE" && ok || bad "single 完成日志"

# 2. 多进程：FCFS 顺序、运行中到达、空闲区间
out=$(./oscs.exe samples/multi.txt)
echo "$out" | grep -q "\[0,4) P1" && ok || bad "multi P1 区间"
echo "$out" | grep -q "\[4,6) P3" && ok || bad "multi P3 区间"
echo "$out" | grep -q "\[6,8) <空闲>" && ok || bad "multi 空闲区间"
echo "$out" | grep -q "\[8,11) P2" && ok || bad "multi P2 区间"
echo "$out" | grep -q "t=2 *P3 *ARRIVE" && ok || bad "multi 运行中到达按实际时刻记录"
echo "$out" | grep -q "makespan=11" && ok || bad "multi makespan"

# 3. --text 输入（分号分隔）
out=$(./oscs.exe --text "P1,0,4;P2,1,2")
echo "$out" | grep -q "\[0,4) P1" && ok || bad "--text P1"
echo "$out" | grep -q "\[4,6) P2" && ok || bad "--text P2"

# 4. 标准输入
out=$(printf 'P1,0,2\nP2,3,2\n' | ./oscs.exe -)
echo "$out" | grep -q "\[0,2) P1" && ok || bad "stdin P1"
echo "$out" | grep -q "\[3,5) P2" && ok || bad "stdin P2"

# 5. --no-events 抑制日志
out=$(./oscs.exe --no-events samples/single.txt)
echo "$out" | grep -q "状态变化日志" && bad "--no-events 仍打印日志" || ok

# 6. 非法输入退出码为 2
invalid() {
    ./oscs.exe --text "$1" > /dev/null 2>&1
    if [ $? -eq 2 ]; then ok; else bad "非法输入未返回 2：$1"; fi
}
invalid "P1,0,0"            # CPU 非正
invalid "P1,-1,2"           # 到达为负
invalid "P1,0,2;P1,1,2"     # pid 重复
invalid "P1,0,2,1,2"        # 阶段1不支持 I/O 片段

# 7. 帮助
./oscs.exe --help > /dev/null 2>&1 && ok || bad "--help 退出码"

echo "----------------------------------------"
echo "通过 $pass 项，失败 $fail 项"
[ "$fail" -eq 0 ]