#include "history.hpp"

#include <cstring>

bool diffRegion(const Surface& before, const Surface& after, Region* region) {
  const int width = before.width();
  const int height = before.height();
  if (after.width() != width || after.height() != height) return false;

  int minX = width, minY = height, maxX = -1, maxY = -1;
  const uint8_t* a = before.data();
  const uint8_t* b = after.data();
  for (int y = 0; y < height; y++) {
    const size_t row = static_cast<size_t>(y) * width * 4;
    for (int x = 0; x < width; x++) {
      const size_t i = row + static_cast<size_t>(x) * 4;
      if (a[i] != b[i] || a[i + 1] != b[i + 1] || a[i + 2] != b[i + 2] || a[i + 3] != b[i + 3]) {
        if (x < minX) minX = x;
        if (x > maxX) maxX = x;
        if (y < minY) minY = y;
        if (y > maxY) maxY = y;
      }
    }
  }
  if (maxX < 0) return false;

  region->x = minX;
  region->y = minY;
  region->width = maxX - minX + 1;
  region->height = maxY - minY + 1;
  const size_t bytes = static_cast<size_t>(region->width) * region->height * 4;
  region->before.assign(bytes, 0);
  region->after.assign(bytes, 0);
  for (int row = 0; row < region->height; row++) {
    const size_t src = (static_cast<size_t>(region->y + row) * width + region->x) * 4;
    const size_t dst = static_cast<size_t>(row) * region->width * 4;
    std::memcpy(region->before.data() + dst, a + src, static_cast<size_t>(region->width) * 4);
    std::memcpy(region->after.data() + dst, b + src, static_cast<size_t>(region->width) * 4);
  }
  return true;
}

void applyRegion(Surface& surface, const Region& region, bool useAfter) {
  const std::vector<uint8_t>& data = useAfter ? region.after : region.before;
  for (int row = 0; row < region.height; row++) {
    const size_t dst = (static_cast<size_t>(region.y + row) * surface.width() + region.x) * 4;
    std::memcpy(surface.data() + dst, data.data() + static_cast<size_t>(row) * region.width * 4,
                static_cast<size_t>(region.width) * 4);
  }
}

void History::push(Region region) {
  if (!region.valid()) return;
  past_.push_back(std::move(region));
  while (past_.size() > limit_) past_.pop_front();
  future_.clear();
}

bool History::undo(Surface& surface) {
  if (past_.empty()) return false;
  Region region = std::move(past_.back());
  past_.pop_back();
  applyRegion(surface, region, false);
  future_.push_back(std::move(region));
  return true;
}

bool History::redo(Surface& surface) {
  if (future_.empty()) return false;
  Region region = std::move(future_.back());
  future_.pop_back();
  applyRegion(surface, region, true);
  past_.push_back(std::move(region));
  return true;
}

void History::clear() {
  past_.clear();
  future_.clear();
}
