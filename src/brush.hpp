// Stamping: every tool reduces to a circle of coverage per pixel, which is what
// gives the brush a soft antialiased edge instead of stair-stepped blobs.
#pragma once
#include <vector>

#include "canvas.hpp"

std::vector<Point> strokePoints(float x0, float y0, float x1, float y1);

// A filled disc; a null colour erases instead of painting.
int stampDot(Surface& surface, float cx, float cy, float radius, const Color* color, float opacity = 1.0f);
int stampLine(Surface& surface, float x0, float y0, float x1, float y1, float radius, const Color* color,
              float opacity = 1.0f);

std::vector<Point> rectOutline(Point a, Point b);
std::vector<Point> ellipseOutline(Point a, Point b, int steps = 256);

enum class Shape { Line, Rect, Ellipse };
int drawShape(Surface& surface, Shape shape, Point from, Point to, float radius, Color color, float opacity = 1.0f);

// Fill the connected region whose colour is within `tolerance` of the click.
int floodFill(Surface& surface, int x, int y, Color color, int tolerance = 0);
