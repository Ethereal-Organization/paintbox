@echo off
rem Build paintbox.exe with MSVC.
rem
rem Run this from a "Developer Command Prompt for VS", or from CI after
rem ilammy/msvc-dev-cmd has put cl.exe on PATH. build.sh is the equivalent for
rem the LLVM-MinGW / clang++ toolchain.
setlocal
cd /d "%~dp0"

if not exist "dist" mkdir "dist"

cl /nologo /EHsc /std:c++17 /O2 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Isrc ^
  src\main.cpp src\canvas.cpp src\brush.cpp src\history.cpp src\png.cpp src\chrome.cpp src\selftest.cpp ^
  /Fe:dist\paintbox.exe ^
  /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comdlg32.lib shell32.lib dwmapi.lib

if errorlevel 1 exit /b 1

del /q *.obj 2>nul
echo built dist\paintbox.exe
