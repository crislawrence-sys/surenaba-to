@echo off
setlocal
cd /d "%~dp0"
where g++ >nul 2>nul
if errorlevel 1 (
  echo No C++ compiler found on this PC.
  echo Install MSYS2 https://www.msys2.org, then run: pacman -S mingw-w64-ucrt-x86_64-gcc
  echo Or install Visual Studio Build Tools with the "Desktop development with C++" workload.
  exit /b 1
)
if not exist "build" mkdir "build"
echo Compiling main.cpp...
g++ -std=c++17 -O2 -Wall -Wextra -static -o "build\workspace.exe" main.cpp
exit /b %ERRORLEVEL%
