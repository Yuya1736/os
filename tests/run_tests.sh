#!/usr/bin/env bash
# 阶段3测试入口：构建 + RR / I/O / 中期验收核对
set -u
cd "$(dirname "$0")/.."

./build.sh > /dev/null || { echo "FAIL: 构建失败"; exit 1; }

pass=0
fail=0
ok()  { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); echo "FAIL: $1"; }

# 1. 单进程：时间片切分后时间线合并，同一进程连续调度不计切换
out=$(./oscs.exe samples/single.txt)
echo "$out" | grep -q "\[0,4) P1" && ok || bad "single 时间线"
echo "$out" | grep -q "makespan=4" && ok || bad "single makespan"
echo "$out" | grep -q "CPU利用率=100.0%" && ok || bad "single CPU 利用率"
echo "$out" | grep -q "t=2 *P1 *SLICE" && ok || bad "single 时间片到期"
echo "$out" | grep -q "上下文切换=0" && ok || bad "single 同进程连续调度不计切换"

# 2. 多进程：时间片轮转、运行中到达、空闲区间
out=$(./oscs.exe samples/multi.txt)
echo "$out" | grep -q "\[0,2) P1" && ok || bad "multi P1 首段"
echo "$out" | grep -q "\[2,4) P3" && ok || bad "multi P3 插入"
echo "$out" | grep -q "\[4,6) P1" && ok || bad "multi P1 续段"
echo "$out" | grep -q "\[6,8) <空闲>" && ok || bad "multi 空闲区间"
echo "$out" | grep -q "\[8,11) P2" && ok || bad "multi P2"
echo "$out" | grep -q "makespan=11" && ok || bad "multi makespan"

# 3. 中期 RR 手算用例
out=$(./oscs.exe samples/rr_midterm.txt)
echo "$out" | grep -q "\[0,2) P1" && ok || bad "rr P1[0,2)"
echo "$out" | grep -q "\[2,4) P2" && ok || bad "rr P2[2,4)"
echo "$out" | grep -q "\[4,6) P1" && ok || bad "rr P1[4,6)"
echo "$out" | grep -q "t=1 *P2 *ARRIVE" && ok || bad "rr P2 到达时刻"
echo "$out" | grep -q "P2 *1 *2 *2 *1 *4" && ok || bad "rr P2 首次响应/完成"

# 4. CPU-I/O-CPU：阻塞、空闲、延时唤醒
out=$(./oscs.exe samples/io_wakeup.txt)
echo "$out" | grep -q "\[0,1) P1" && ok || bad "io 首段"
echo "$out" | grep -q "\[1,3) <空闲>" && ok || bad "io 空闲区间"
echo "$out" | grep -q "\[3,4) P1" && ok || bad "io 唤醒后运行"
echo "$out" | grep -q "t=1 *P1 *BLOCK" && ok || bad "io 阻塞日志"
echo "$out" | grep -q "t=3 *P1 *WAKEUP" && ok || bad "io 唤醒日志"
echo "$out" | grep -q "P1 *0 *2 *2 *0 *4 *4 *2.00" && ok || bad "io 统计"

# 5. 交叉运行：I/O 期间另一个进程使用 CPU
out=$(./oscs.exe samples/interleave.txt)
echo "$out" | grep -q "\[2,4) P2" && ok || bad "interleave P2[2,4)"
echo "$out" | grep -q "\[4,5) P1" && ok || bad "interleave P1[4,5)"
echo "$out" | grep -q "\[5,7) P2" && ok || bad "interleave P2[5,7)"
echo "$out" | grep -q "\[7,9) P1" && ok || bad "interleave P1 唤醒后续段"
echo "$out" | grep -q "t=7 *P1 *WAKEUP" && ok || bad "interleave 唤醒时刻"

# 6. 同一时刻先唤醒后判时间片到期
out=$(./oscs.exe --text "slice 1;P1,0,4;P2,0,1,1,1")
echo "$out" | grep -q "t=3 *P2 *WAKEUP" && ok || bad "同刻唤醒"
echo "$out" | grep -q "已先登记唤醒再判定到期" && ok || bad "同刻唤醒/到期顺序说明"

# 7. --text 参数行与进程行（分号分隔）
out=$(./oscs.exe --text "algo rr;slice 2;P1,0,4;P2,1,2")
echo "$out" | grep -q "\[0,2) P1" && ok || bad "--text P1"
echo "$out" | grep -q "\[2,4) P2" && ok || bad "--text P2"

# 8. 标准输入
out=$(printf 'slice 2\nP1,0,2\nP2,3,2\n' | ./oscs.exe -)
echo "$out" | grep -q "\[0,2) P1" && ok || bad "stdin P1"
echo "$out" | grep -q "\[3,5) P2" && ok || bad "stdin P2"

# 9. --no-events 抑制日志
out=$(./oscs.exe --no-events samples/single.txt)
echo "$out" | grep -q "状态变化日志" && bad "--no-events 仍打印日志" || ok

# 10. 非法输入退出码为 2
invalid() {
    ./oscs.exe --text "$1" > /dev/null 2>&1
    if [ $? -eq 2 ]; then ok; else bad "非法输入未返回 2：$1"; fi
}
invalid "P1,0,0"              # CPU 非正
invalid "P1,-1,2"             # 到达为负
invalid "P1,0,2;P1,1,2"       # pid 重复
invalid "P1,0,2,1"            # 段数为偶数
invalid "P1,0,2,0,2"          # I/O 非正
invalid "algo fb;P1,0,2"      # 当前仅支持 RR
invalid "quantum 2;P1,0,2"    # 未知参数

# 11. 帮助
./oscs.exe --help > /dev/null 2>&1 && ok || bad "--help 退出码"

# 12. 命令行参数覆盖文件内参数（中期联调）
out=$(./oscs.exe samples/rr_midterm.txt --slice 1)
echo "$out" | grep -q "时间片 1" && ok || bad "--slice 覆盖时间片"
echo "$out" | grep -q "\[0,1) P1" && ok || bad "--slice 1 P1[0,1)"
echo "$out" | grep -q "\[1,2) P2" && ok || bad "--slice 1 P2[1,2)"
./oscs.exe samples/rr_midterm.txt --algo rr > /dev/null 2>&1 && ok || bad "--algo rr"
./oscs.exe samples/rr_midterm.txt --algo fb > /dev/null 2>&1; [ $? -eq 2 ] && ok || bad "--algo fb 应拒绝"
./oscs.exe samples/rr_midterm.txt --slice 0 > /dev/null 2>&1; [ $? -eq 2 ] && ok || bad "--slice 0 应拒绝"

# 13. 同刻唤醒与到期样例
out=$(./oscs.exe samples/order_same_time.txt)
echo "$out" | grep -q "t=3 *P2 *WAKEUP" && ok || bad "order 同刻唤醒"
echo "$out" | grep -q "已先登记唤醒再判定到期" && ok || bad "order 事件顺序说明"

# 14. 中期验收用例逐字核对预期输出
./oscs.exe samples/rr_midterm.txt | tr -d '\r' | diff -q tests/expected_rr_midterm.txt - > /dev/null \
    && ok || bad "rr_midterm 预期输出不一致"
./oscs.exe samples/io_wakeup.txt | tr -d '\r' | diff -q tests/expected_io_wakeup.txt - > /dev/null \
    && ok || bad "io_wakeup 预期输出不一致"

echo "----------------------------------------"
echo "通过 $pass 项，失败 $fail 项"
[ "$fail" -eq 0 ]