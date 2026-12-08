#include "png.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

uint32_t crcTable[256];
bool crcReady = false;

void initCrc() {
  for (uint32_t n = 0; n < 256; n++) {
    uint32_t c = n;
    for (int k = 0; k < 8; k++) c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
    crcTable[n] = c;
  }
  crcReady = true;
}

uint32_t crc32(const uint8_t* data, size_t length, uint32_t crc = 0xffffffffu) {
  if (!crcReady) initCrc();
  for (size_t i = 0; i < length; i++) crc = crcTable[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
  return crc;
}

uint32_t adler32(const uint8_t* data, size_t length) {
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < length; i++) {
    a = (a + data[i]) % 65521;
    b = (b + a) % 65521;
  }
  return (b << 16) | a;
}

void put32(std::vector<uint8_t>& out, uint32_t value) {
  out.push_back(static_cast<uint8_t>(value >> 24));
  out.push_back(static_cast<uint8_t>(value >> 16));
  out.push_back(static_cast<uint8_t>(value >> 8));
  out.push_back(static_cast<uint8_t>(value));
}

void putChunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& body) {
  put32(out, static_cast<uint32_t>(body.size()));
  const size_t start = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), body.begin(), body.end());
  const uint32_t crc = crc32(out.data() + start, out.size() - start) ^ 0xffffffffu;
  put32(out, crc);
}

// zlib stream made of stored (uncompressed) deflate blocks.
std::vector<uint8_t> zlibStored(const std::vector<uint8_t>& raw) {
  std::vector<uint8_t> out;
  out.push_back(0x78);  // CMF: deflate, 32K window
  out.push_back(0x01);  // FLG: no dictionary, fastest
  size_t offset = 0;
  while (offset < raw.size()) {
    const size_t chunk = std::min<size_t>(65535, raw.size() - offset);
    const bool final = offset + chunk >= raw.size();
    out.push_back(final ? 1 : 0);
    out.push_back(static_cast<uint8_t>(chunk & 0xff));
    out.push_back(static_cast<uint8_t>(chunk >> 8));
    const uint16_t nlen = static_cast<uint16_t>(~chunk);
    out.push_back(static_cast<uint8_t>(nlen & 0xff));
    out.push_back(static_cast<uint8_t>(nlen >> 8));
    out.insert(out.end(), raw.begin() + offset, raw.begin() + offset + chunk);
    offset += chunk;
  }
  put32(out, adler32(raw.data(), raw.size()));
  return out;
}

}  // namespace

bool writePng(const std::wstring& path, const Surface& surface, std::string* error) {
  if (surface.width() <= 0 || surface.height() <= 0) {
    if (error) *error = "nothing to write";
    return false;
  }

  // Raw scanlines: each row prefixed with filter type 0.
  std::vector<uint8_t> raw;
  raw.reserve(static_cast<size_t>(surface.height()) * (surface.stride() + 1));
  for (int y = 0; y < surface.height(); y++) {
    raw.push_back(0);
    const uint8_t* row = surface.data() + static_cast<size_t>(y) * surface.stride();
    raw.insert(raw.end(), row, row + surface.stride());
  }

  std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};

  std::vector<uint8_t> ihdr;
  put32(ihdr, static_cast<uint32_t>(surface.width()));
  put32(ihdr, static_cast<uint32_t>(surface.height()));
  ihdr.push_back(8);  // bit depth
  ihdr.push_back(6);  // colour type: RGBA
  ihdr.push_back(0);  // compression
  ihdr.push_back(0);  // filter
  ihdr.push_back(0);  // interlace
  putChunk(png, "IHDR", ihdr);
  putChunk(png, "IDAT", zlibStored(raw));
  putChunk(png, "IEND", {});

  FILE* file = _wfopen(path.c_str(), L"wb");
  if (!file) {
    if (error) *error = "cannot open the output file";
    return false;
  }
  const size_t written = std::fwrite(png.data(), 1, png.size(), file);
  std::fclose(file);
  if (written != png.size()) {
    if (error) *error = "short write";
    return false;
  }
  return true;
}
