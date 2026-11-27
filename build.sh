#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -O2 -Wall -Wextra -o oscs.exe \
    src/main.cpp src/model.cpp src/parser.cpp src/scheduler.cpp src/report.cpp
echo "构建完成：oscs.exe"