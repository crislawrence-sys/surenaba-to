@echo off
setlocal
cd /d "%~dp0"
call "%~dp0compile-cpp.cmd"
if errorlevel 1 exit /b 1
echo Running build\workspace.exe
build\workspace.exe
