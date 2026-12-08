#include "brush.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <vector>

namespace {

int channelDistance(uint8_t a, uint8_t b) { return std::abs(static_cast<int>(a) - static_cast<int>(b)); }

bool within(Color a, Color b, int tolerance) {
  return channelDistance(a.r, b.r) <= tolerance && channelDistance(a.g, b.g) <= tolerance &&
         channelDistance(a.b, b.b) <= tolerance && channelDistance(a.a, b.a) <= tolerance;
}

}  // namespace

std::vector<Point> strokePoints(float x0, float y0, float x1, float y1) {
  std::vector<Point> points;
  int x = static_cast<int>(std::lround(x0));
  int y = static_cast<int>(std::lround(y0));
  const int endX = static_cast<int>(std::lround(x1));
  const int endY = static_cast<int>(std::lround(y1));
  const int dx = std::abs(endX - x);
  const int dy = -std::abs(endY - y);
  const int stepX = x < endX ? 1 : -1;
  const int stepY = y < endY ? 1 : -1;
  int error = dx + dy;
  for (;;) {
    points.push_back(Point{static_cast<float>(x), static_cast<float>(y)});
    if (x == endX && y == endY) break;
    const int doubled = 2 * error;
    if (doubled >= dy) {
      error += dy;
      x += stepX;
    }
    if (doubled <= dx) {
      error += dx;
      y += stepY;
    }
  }
  return points;
}

int stampDot(Surface& surface, float cx, float cy, float radius, const Color* color, float opacity) {
  const float r = std::max(0.5f, radius);
  const float reach = r + 1.0f;
  const int minX = std::max(0, static_cast<int>(std::floor(cx - reach)));
  const int maxX = std::min(surface.width() - 1, static_cast<int>(std::ceil(cx + reach)));
  const int minY = std::max(0, static_cast<int>(std::floor(cy - reach)));
  const int maxY = std::min(surface.height() - 1, static_cast<int>(std::ceil(cy + reach)));
  int touched = 0;
  for (int y = minY; y <= maxY; y++) {
    for (int x = minX; x <= maxX; x++) {
      const float distance = std::hypot(x + 0.5f - cx, y + 0.5f - cy);
      // One pixel of feathered edge, so a radius-2 brush is not a hard square.
      const float coverage = std::clamp(r + 0.5f - distance, 0.0f, 1.0f) * opacity;
      if (coverage <= 0.0f) continue;
      if (color) {
        surface.blendPixel(x, y, *color, coverage);
      } else {
        surface.erasePixel(x, y, coverage);
      }
      touched++;
    }
  }
  return touched;
}

int stampLine(Surface& surface, float x0, float y0, float x1, float y1, float radius, const Color* color, float opacity) {
  int touched = 0;
  for (const Point& point : strokePoints(x0, y0, x1, y1)) {
    touched += stampDot(surface, point.x + 0.5f, point.y + 0.5f, radius, color, opacity);
  }
  return touched;
}

std::vector<Point> rectOutline(Point a, Point b) {
  return {a, Point{b.x, a.y}, b, Point{a.x, b.y}, a};
}

std::vector<Point> ellipseOutline(Point a, Point b, int steps) {
  const float cx = (a.x + b.x) / 2.0f;
  const float cy = (a.y + b.y) / 2.0f;
  const float rx = std::abs(b.x - a.x) / 2.0f;
  const float ry = std::abs(b.y - a.y) / 2.0f;
  std::vector<Point> points;
  points.reserve(static_cast<size_t>(steps) + 1);
  for (int i = 0; i <= steps; i++) {
    const float angle = (static_cast<float>(i) / steps) * 6.28318530718f;
    points.push_back(Point{cx + std::cos(angle) * rx, cy + std::sin(angle) * ry});
  }
  return points;
}

int drawShape(Surface& surface, Shape shape, Point from, Point to, float radius, Color color, float opacity) {
  if (shape == Shape::Line) {
    return stampLine(surface, from.x, from.y, to.x, to.y, radius, &color, opacity);
  }
  const std::vector<Point> outline = shape == Shape::Rect ? rectOutline(from, to) : ellipseOutline(from, to);
  int touched = 0;
  for (size_t i = 1; i < outline.size(); i++) {
    touched += stampLine(surface, outline[i - 1].x + 0.5f, outline[i - 1].y + 0.5f, outline[i].x + 0.5f,
                         outline[i].y + 0.5f, radius, &color, opacity);
  }
  return touched;
}

int floodFill(Surface& surface, int startX, int startY, Color color, int tolerance) {
  const Color target = surface.pixel(startX, startY);
  if (!surface.contains(startX, startY)) return 0;
  Color replacement{color.r, color.g, color.b, color.a};
  if (within(target, replacement, 0)) return 0;

  const int width = surface.width();
  const int height = surface.height();
  std::vector<uint8_t> visited(static_cast<size_t>(width) * height, 0);
  std::vector<std::pair<int, int>> stack;
  stack.reserve(1024);
  stack.emplace_back(startX, startY);
  int changed = 0;

  while (!stack.empty()) {
    const auto [x, y] = stack.back();
    stack.pop_back();
    if (x < 0 || y < 0 || x >= width || y >= height) continue;
    const size_t cell = static_cast<size_t>(y) * width + x;
    if (visited[cell]) continue;
    visited[cell] = 1;
    if (!within(surface.pixel(x, y), target, tolerance)) continue;
    surface.setPixel(x, y, replacement);
    changed++;
    stack.emplace_back(x + 1, y);
    stack.emplace_back(x - 1, y);
    stack.emplace_back(x, y + 1);
    stack.emplace_back(x, y - 1);
  }
  return changed;
}
