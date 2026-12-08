#include "canvas.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

Surface::Surface(int width, int height) { resize(width, height); }

void Surface::resize(int width, int height) {
  if (width <= 0 || height <= 0) throw std::runtime_error("bad surface size");
  width_ = width;
  height_ = height;
  pixels_.assign(static_cast<size_t>(width) * height * 4, 0);
  data_ = pixels_.data();
}

bool Surface::contains(int x, int y) const {
  return x >= 0 && y >= 0 && x < width_ && y < height_;
}

Color Surface::pixel(int x, int y) const {
  if (!contains(x, y)) return Color{0, 0, 0, 0};
  const size_t i = index(x, y);
  return Color{data_[i], data_[i + 1], data_[i + 2], data_[i + 3]};
}

void Surface::setPixel(int x, int y, Color color) {
  if (!contains(x, y)) return;
  const size_t i = index(x, y);
  data_[i] = color.r;
  data_[i + 1] = color.g;
  data_[i + 2] = color.b;
  data_[i + 3] = color.a;
}

void Surface::blendPixel(int x, int y, Color color, float coverage) {
  if (!contains(x, y) || coverage <= 0.0f) return;
  const size_t i = index(x, y);
  const float srcA = (color.a / 255.0f) * std::min(1.0f, coverage);
  if (srcA >= 1.0f) {
    data_[i] = color.r;
    data_[i + 1] = color.g;
    data_[i + 2] = color.b;
    data_[i + 3] = 255;
    return;
  }
  const float dstA = data_[i + 3] / 255.0f;
  const float outA = srcA + dstA * (1.0f - srcA);
  if (outA <= 0.0f) {
    data_[i] = data_[i + 1] = data_[i + 2] = data_[i + 3] = 0;
    return;
  }
  data_[i] = static_cast<uint8_t>(std::lround((color.r * srcA + data_[i] * dstA * (1.0f - srcA)) / outA));
  data_[i + 1] = static_cast<uint8_t>(std::lround((color.g * srcA + data_[i + 1] * dstA * (1.0f - srcA)) / outA));
  data_[i + 2] = static_cast<uint8_t>(std::lround((color.b * srcA + data_[i + 2] * dstA * (1.0f - srcA)) / outA));
  data_[i + 3] = static_cast<uint8_t>(std::lround(outA * 255.0f));
}

void Surface::erasePixel(int x, int y, float coverage) {
  if (!contains(x, y) || coverage <= 0.0f) return;
  const size_t i = index(x, y);
  const float keep = 1.0f - std::min(1.0f, coverage);
  data_[i + 3] = static_cast<uint8_t>(std::lround(data_[i + 3] * keep));
  if (data_[i + 3] == 0) data_[i] = data_[i + 1] = data_[i + 2] = 0;
}

void Surface::fill(Color color) {
  for (size_t i = 0; i < pixels_.size(); i += 4) {
    data_[i] = color.r;
    data_[i + 1] = color.g;
    data_[i + 2] = color.b;
    data_[i + 3] = color.a;
  }
}

void Surface::clear() { pixels_.assign(pixels_.size(), 0); }

Surface Surface::clone() const {
  Surface copy;
  copy.width_ = width_;
  copy.height_ = height_;
  copy.pixels_ = pixels_;
  copy.data_ = copy.pixels_.data();
  return copy;
}

void compositeOnChecker(Surface& surface, int cell) {
  const int w = surface.width();
  const int h = surface.height();
  const Color light{0x1c, 0x21, 0x2e, 255};
  const Color dark{0x14, 0x18, 0x22, 255};
  uint8_t* bytes = surface.data();
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      const size_t i = (static_cast<size_t>(y) * w + x) * 4;
      const float alpha = bytes[i + 3] / 255.0f;
      const bool evenCell = ((x / cell) + (y / cell)) % 2 == 0;
      const Color back = evenCell ? light : dark;
      bytes[i] = static_cast<uint8_t>(std::lround(bytes[i] * alpha + back.r * (1 - alpha)));
      bytes[i + 1] = static_cast<uint8_t>(std::lround(bytes[i + 1] * alpha + back.g * (1 - alpha)));
      bytes[i + 2] = static_cast<uint8_t>(std::lround(bytes[i + 2] * alpha + back.b * (1 - alpha)));
      bytes[i + 3] = 255;
    }
  }
}
