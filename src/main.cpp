#include "parser.h"
#include "report.h"
#include "scheduler.h"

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
        "CPU 调度模拟系统 —— 阶段1：环境与接口\n\n"
        "用法：\n"
        "  %s <负载文件>              从文件读入进程表\n"
        "  %s --text \"P1,0,4;P2,1,2\"  直接给出进程表（分号或换行分隔）\n"
        "  %s -                        从标准输入读入\n\n"
        "选项：\n"
        "  --no-events                 不打印状态变化日志\n"
        "  -h, --help                  显示本帮助\n\n"
        "阶段1输入格式（每行一个进程，无需 I/O）：\n"
        "  pid,到达时刻,CPU\n"
        "  支持 # 注释与空行；到达时刻 >= 0；CPU 为正整数\n"
        "  参数行 slice N 可写但阶段1不生效（留给阶段2）\n\n"
        "示例：\n"
        "  P1,0,4      # 到达 0，CPU 4\n"
        "  P2,6,3\n",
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
        SimResult result = sched::runStage1(data.procs, data.config);
        printReport(result, showEvents);
    } catch (const ParseError& e) {
        std::cerr << "输入错误：" << e.what() << "\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "运行错误：" << e.what() << "\n";
        return 3;
    }
    return 0;
}