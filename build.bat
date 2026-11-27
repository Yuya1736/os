@echo off
cd /d "%~dp0"
g++ -std=c++17 -O2 -Wall -Wextra -o oscs.exe src/main.cpp src/model.cpp src/parser.cpp src/scheduler.cpp src/report.cpp
if errorlevel 1 exit /b 1
echo 构建完成：oscs.exe