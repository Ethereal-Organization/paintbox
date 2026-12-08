#!/usr/bin/env bash
# Build paintbox.exe as a single native Windows executable.
#
# Needs a C++17 compiler that targets Windows. This repo builds with the
# portable LLVM-MinGW toolchain in .tools/ (see README), or any MinGW-w64 /
# MSVC toolchain you already have.
set -euo pipefail
cd "$(dirname "$0")"

# The toolchain may live next to this project or in the workspace root, so look
# in both instead of hard-coding one directory layout.
if [ -z "${CXX:-}" ]; then
  for candidate in .tools/llvm-mingw-*/bin/clang++.exe ../.tools/llvm-mingw-*/bin/clang++.exe \
                   ../../.tools/llvm-mingw-*/bin/clang++.exe; do
    if [ -x "$candidate" ]; then CXX="$candidate"; break; fi
  done
fi
if [ -z "${CXX:-}" ] && command -v clang++ >/dev/null 2>&1; then CXX=clang++; fi
if [ -z "${CXX:-}" ] && command -v g++ >/dev/null 2>&1; then CXX=g++; fi
if [ -z "${CXX:-}" ]; then
  echo "no C++ compiler found: install LLVM-MinGW in .tools/ or set CXX" >&2
  exit 1
fi

mkdir -p dist
"$CXX" -std=c++17 -O2 -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN \
  -Isrc -mwindows -municode \
  -o dist/paintbox.exe \
  src/main.cpp src/canvas.cpp src/brush.cpp src/history.cpp src/png.cpp src/selftest.cpp \
  -luser32 -lgdi32 -lcomdlg32 -lshell32 -static -s

ls -lh dist/paintbox.exe
