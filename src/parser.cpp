#include "parser.h"

#include <climits>
#include <cctype>
#include <set>
#include <sstream>

namespace {

constexpr int kMaxValue = 1000000;

std::string trim(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == delim) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

bool parseInt(const std::string& s, int& out) {
    if (s.empty()) return false;
    size_t i = 0;
    bool neg = false;
    if (s[0] == '+' || s[0] == '-') {
        neg = (s[0] == '-');
        i = 1;
    }
    if (i == s.size()) return false;
    long long v = 0;
    for (; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
        v = v * 10 + (s[i] - '0');
        if (v > kMaxValue) return false;
    }
    out = static_cast<int>(neg ? -v : v);
    return true;
}

std::string upper(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

ParseError lineError(int lineno, const std::string& msg) {
    return ParseError("第 " + std::to_string(lineno) + " 行：" + msg);
}

void parseParamLine(const std::string& line, int lineno, Config& cfg) {
    std::string key;
    std::string value;
    size_t eq = line.find('=');
    if (eq != std::string::npos) {
        key = trim(line.substr(0, eq));
        value = trim(line.substr(eq + 1));
    } else {
        size_t sp = 0;
        while (sp < line.size() && !std::isspace(static_cast<unsigned char>(line[sp]))) ++sp;
        key = line.substr(0, sp);
        value = trim(line.substr(sp));
    }

    if (key == "algo") {
        std::string algo = upper(value);
        if (algo != "RR") {
            throw lineError(lineno, "阶段2仅支持 algo rr（反馈队列在阶段4实现）：" + value);
        }
        cfg.mode = Mode::RR;
        return;
    }

    int v = 0;
    if (!parseInt(value, v) || v <= 0) {
        throw lineError(lineno, "参数值必须为正整数：" + line);
    }
    if (key == "slice") {
        cfg.slice = v;
    } else {
        throw lineError(lineno, "未知参数：" + key + "（阶段2支持 slice / algo）");
    }
}

}  // namespace

InputData parseInput(const std::string& text) {
    InputData in;
    std::istringstream ss(text);
    std::string raw;
    std::set<std::string> seenPids;
    int lineno = 0;

    while (std::getline(ss, raw)) {
        ++lineno;
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();

        std::string line = raw;
        size_t hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = trim(line);
        if (line.empty()) continue;

        if (line.find(',') == std::string::npos) {
            parseParamLine(line, lineno, in.config);
            continue;
        }

        std::vector<std::string> fields = split(line, ',');
        for (std::string& f : fields) f = trim(f);
        if (fields.size() < 3) {
            throw lineError(lineno, "进程行至少需要三个字段：pid,到达时刻,CPU");
        }
        for (const std::string& f : fields) {
            if (f.empty()) throw lineError(lineno, "进程行存在空字段：" + line);
        }

        PCB p;
        p.pid = fields[0];
        std::string pidUpper = upper(p.pid);
        if (pidUpper == "IDLE" || pidUpper == "SWITCH") {
            throw lineError(lineno, "pid 不能为保留名 IDLE / SWITCH");
        }
        if (!seenPids.insert(p.pid).second) {
            throw lineError(lineno, "pid 重复：" + p.pid);
        }

        std::vector<int> nums;
        for (size_t i = 1; i < fields.size(); ++i) {
            int v = 0;
            if (!parseInt(fields[i], v)) {
                throw lineError(lineno, "第 " + std::to_string(i + 1) + " 个字段不是整数：" + fields[i]);
            }
            nums.push_back(v);
        }

        p.arrival = nums[0];
        if (p.arrival < 0) throw lineError(lineno, "到达时刻不能为负数：" + p.pid);
        if (p.arrival > kMaxValue) throw lineError(lineno, "数值超过上限 1000000：" + p.pid);

        std::vector<int> bursts(nums.begin() + 1, nums.end());
        if (bursts.empty()) throw lineError(lineno, "缺少 CPU 片段：" + p.pid);
        if (bursts.size() % 2 == 0) {
            throw lineError(lineno, "片段序列必须以 CPU 开始并以 CPU 结束，段数必须为奇数：" + p.pid);
        }
        for (size_t i = 0; i < bursts.size(); ++i) {
            if (bursts[i] <= 0) throw lineError(lineno, "CPU/I/O 片段必须为正整数：" + p.pid);
            if (bursts[i] > kMaxValue) throw lineError(lineno, "数值超过上限 1000000：" + p.pid);
            if (i % 2 == 0) p.cpuTotal += bursts[i];
        }

        p.bursts = bursts;
        p.remaining = bursts[0];
        in.procs.push_back(p);
    }

    if (in.procs.empty()) {
        throw ParseError("输入为空：至少需要一个进程行 pid,到达时刻,CPU");
    }
    return in;
}