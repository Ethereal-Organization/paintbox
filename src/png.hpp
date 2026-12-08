// A small PNG writer: no zlib, no library. Deflate "stored" blocks are valid
// deflate, so the file is a real PNG any viewer opens, just not compressed.
#pragma once
#include <string>

#include "canvas.hpp"

bool writePng(const std::wstring& path, const Surface& surface, std::string* error = nullptr);
