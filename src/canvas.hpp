// The pixel buffer the whole app paints into: straight (non-premultiplied)
// RGBA bytes, which is also what the PNG writer needs, so nothing converts.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

struct Color {
  uint8_t r = 0, g = 0, b = 0, a = 255;
};

struct Point {
  float x = 0, y = 0;
};

class Surface {
 public:
  Surface() = default;
  Surface(int width, int height);

  void resize(int width, int height);
  int width() const { return width_; }
  int height() const { return height_; }
  size_t stride() const { return static_cast<size_t>(width_) * 4; }

  bool contains(int x, int y) const;
  Color pixel(int x, int y) const;  // transparent outside the surface
  void setPixel(int x, int y, Color color);
  void blendPixel(int x, int y, Color color, float coverage);
  void erasePixel(int x, int y, float coverage);
  void fill(Color color);
  void clear();
  Surface clone() const;

  uint8_t* data() { return data_; }
  const uint8_t* data() const { return data_; }

 private:
  size_t index(int x, int y) const { return (static_cast<size_t>(y) * width_ + x) * 4; }

  int width_ = 0;
  int height_ = 0;
  std::vector<uint8_t> pixels_;
  uint8_t* data_ = nullptr;
};

// Paint the transparency checkerboard under the image, so the window shows
// "empty" rather than black.
void compositeOnChecker(Surface& surface, int cell = 12);
