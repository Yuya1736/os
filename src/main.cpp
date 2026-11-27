#include "parser.h"
#include "report.h"
#include "scheduler.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

void printHelp(const char* exe) {
    std::printf(
        "CPU 调度模拟系统 —— 阶段3：中期联调（RR）\n\n"
        "用法：\n"
        "  %s <负载文件> [选项]        从文件读入进程表与参数\n"
        "  %s --text \"P1,0,4;P2,1,2\"  直接给出进程表（分号或换行分隔）\n"
        "  %s - [选项]                 从标准输入读入\n\n"
        "选项（优先于文件内参数）：\n"
        "  --algo rr                   算法，阶段3只支持 RR\n"
        "  --slice N                   时间片\n"
        "  --no-events                 不打印状态变化日志\n"
        "  -h, --help                  显示本帮助\n\n"
        "输入格式（每行一条记录，支持 # 注释与空行）：\n"
        "  参数行：algo rr | slice N\n"
        "  进程行：pid,到达时刻,CPU[,I/O,CPU...]\n"
        "    片段 CPU/I/O 交替，以 CPU 开始和结束，段数为奇数\n"
        "  到达时刻 >= 0，各片段为正整数\n\n"
        "示例：\n"
        "  algo rr\n"
        "  slice 2\n"
        "  P1,0,7,2,3   # 到达 0，CPU 7 -> I/O 2 -> CPU 3\n"
        "  P2,1,4\n",
        exe, exe, exe);
}

std::string readAll(std::istream& in) {
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    std::string file;
    std::string textArg;
    bool useText = false;
    bool useStdin = false;
    bool showEvents = true;
    int sliceOverride = 0;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            printHelp(argv[0]);
            return 0;
        } else if (a == "--no-events") {
            showEvents = false;
        } else if (a == "--text") {
            if (i + 1 >= argc) {
                std::cerr << "输入错误：--text 缺少参数\n";
                return 2;
            }
            useText = true;
            textArg = argv[++i];
        } else if (a == "--slice") {
            if (i + 1 >= argc) {
                std::cerr << "输入错误：--slice 缺少参数\n";
                return 2;
            }
            std::string v = argv[++i];
            char* end = nullptr;
            long n = std::strtol(v.c_str(), &end, 10);
            if (v.empty() || *end != '\0' || n <= 0 || n > 1000000) {
                std::cerr << "输入错误：--slice 需要 1..1000000 的整数：" << v << "\n";
                return 2;
            }
            sliceOverride = static_cast<int>(n);
        } else if (a == "--algo") {
            if (i + 1 >= argc) {
                std::cerr << "输入错误：--algo 缺少参数\n";
                return 2;
            }
            std::string v = argv[++i];
            for (char& c : v) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (v != "RR") {
                std::cerr << "输入错误：阶段3仅支持 --algo rr（反馈队列在阶段4实现）\n";
                return 2;
            }
        } else if (a == "-") {
            useStdin = true;
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "输入错误：未知选项 " << a << "\n";
            return 2;
        } else {
            if (!file.empty()) {
                std::cerr << "输入错误：只能指定一个负载文件\n";
                return 2;
            }
            file = a;
        }
    }

    int sources = (useText ? 1 : 0) + (useStdin ? 1 : 0) + (file.empty() ? 0 : 1);
    if (sources == 0) {
        printHelp(argv[0]);
        return 2;
    }
    if (sources > 1) {
        std::cerr << "输入错误：文件、--text、标准输入只能三选一\n";
        return 2;
    }

    std::string text;
    if (useText) {
        text = textArg;
        for (char& c : text) {
            if (c == ';') c = '\n';
        }
    } else if (useStdin) {
        text = readAll(std::cin);
    } else {
        std::ifstream in(file, std::ios::binary);
        if (!in) {
            std::cerr << "输入错误：无法打开文件 " << file << "\n";
            return 2;
        }
        text = readAll(in);
    }

    try {
        InputData data = parseInput(text);
        if (sliceOverride > 0) data.config.slice = sliceOverride;
        SimResult result = sched::runRR(data.procs, data.config);
        printReport(result, data.config, showEvents);
    } catch (const ParseError& e) {
        std::cerr << "输入错误：" << e.what() << "\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "运行错误：" << e.what() << "\n";
        return 3;
    }
    return 0;
}