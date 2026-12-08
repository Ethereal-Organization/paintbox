#include "selftest.hpp"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "brush.hpp"
#include "canvas.hpp"
#include "chrome.hpp"
#include "history.hpp"
#include "png.hpp"

namespace {

const Color kRed{255, 0, 0, 255};
const Color kBlue{0, 0, 255, 255};
const Color kGreen{0, 200, 0, 255};
const Color kWhite{255, 255, 255, 255};
const Color kBlack{0, 0, 0, 255};

struct Report {
  int checks = 0;
  int passed = 0;
  std::vector<std::string> failures;

  void check(bool ok, const std::string& label) {
    checks++;
    if (ok) {
      passed++;
    } else {
      failures.push_back(label);
    }
  }
};

std::wstring tempFile(const wchar_t* name) {
  wchar_t directory[MAX_PATH] = {0};
  GetTempPathW(MAX_PATH, directory);
  return std::wstring(directory) + name;
}

void writeReport(const std::wstring& path, const Report& report) {
  std::string json = "{\"checks\":" + std::to_string(report.checks) + ",\"passed\":" + std::to_string(report.passed) +
                     ",\"failed\":" + std::to_string(report.failures.size()) + ",\"failures\":[";
  for (size_t i = 0; i < report.failures.size(); i++) {
    if (i) json += ",";
    json += "\"";
    for (char c : report.failures[i]) {
      if (c == '"' || c == '\\') json += '\\';
      json += c;
    }
    json += "\"";
  }
  json += "]}\n";
  FILE* file = _wfopen(path.c_str(), L"wb");
  if (!file) return;
  std::fwrite(json.data(), 1, json.size(), file);
  std::fclose(file);
}

}  // namespace

int runSelfTest(const std::wstring& reportPath) {
  Report report;

  // --- surface ---
  Surface surface(4, 3);
  report.check(surface.width() == 4 && surface.height() == 3, "surface size");
  report.check(surface.stride() == 16, "surface stride");
  report.check(surface.pixel(0, 0).a == 0, "a new surface is transparent");

  bool threw = false;
  try {
    Surface bad(0, 10);
  } catch (const std::exception&) {
    threw = true;
  }
  report.check(threw, "a zero-sized surface is refused");

  surface.setPixel(1, 2, kRed);
  report.check(surface.pixel(1, 2).r == 255 && surface.pixel(1, 2).a == 255, "pixels round-trip");
  report.check(surface.pixel(-1, 0).a == 0 && surface.pixel(9, 9).a == 0, "outside the surface is transparent");
  surface.setPixel(99, 99, kRed);  // must not crash or wrap
  report.check(surface.pixel(0, 0).a == 0, "out-of-bounds writes are dropped");

  // --- blending ---
  Surface blend(2, 2);
  blend.setPixel(0, 0, kBlue);
  blend.blendPixel(0, 0, kRed, 1.0f);
  report.check(blend.pixel(0, 0).r == 255 && blend.pixel(0, 0).b == 0, "opaque paint replaces");
  blend.clear();
  blend.blendPixel(0, 0, kRed, 0.5f);
  report.check(blend.pixel(0, 0).a == 128, "half coverage gives half alpha");
  blend.blendPixel(1, 1, kRed, 0.0f);
  report.check(blend.pixel(1, 1).a == 0, "zero coverage changes nothing");

  Surface eraser(2, 2);
  eraser.setPixel(1, 1, kRed);
  eraser.erasePixel(1, 1, 1.0f);
  report.check(eraser.pixel(1, 1).a == 0, "erase clears alpha");
  eraser.setPixel(0, 0, kRed);
  eraser.erasePixel(0, 0, 0.5f);
  report.check(eraser.pixel(0, 0).a == 128, "half an erase leaves half the alpha");

  Surface original(2, 2);
  original.setPixel(0, 0, kRed);
  Surface copy = original.clone();
  copy.setPixel(0, 0, kGreen);
  report.check(original.pixel(0, 0).r == 255 && original.pixel(0, 0).g == 0, "clone does not alias the buffer");

  Surface washed(3, 3);
  washed.fill(kRed);
  bool filled = true;
  for (int y = 0; y < 3; y++)
    for (int x = 0; x < 3; x++) filled = filled && washed.pixel(x, y).a == 255;
  report.check(filled, "fill covers every pixel");
  washed.clear();
  report.check(washed.pixel(1, 1).a == 0, "clear empties the surface");

  // --- brush ---
  std::vector<Point> diagonal = strokePoints(0, 0, 4, 4);
  report.check(diagonal.size() == 5, "a stroke includes both endpoints");
  bool adjacent = true;
  for (size_t i = 1; i < diagonal.size(); i++) {
    adjacent = adjacent && std::abs(diagonal[i].x - diagonal[i - 1].x) <= 1 &&
               std::abs(diagonal[i].y - diagonal[i - 1].y) <= 1;
  }
  report.check(adjacent, "stroke points are one pixel apart");
  report.check(strokePoints(3, 3, 0, 0).size() == 4, "strokes work in every direction");

  Surface dot(21, 21);
  report.check(stampDot(dot, 10.5f, 10.5f, 3.0f, &kGreen) > 0, "a dot paints");
  report.check(dot.pixel(10, 10).a == 255, "the dot centre is opaque");
  const int rim = dot.pixel(13, 10).a;
  report.check(rim > 0 && rim < 255, "the dot rim is antialiased");
  report.check(dot.pixel(0, 0).a == 0, "the dot does not reach the corner");

  Surface faded(9, 9);
  stampDot(faded, 4.5f, 4.5f, 2.0f, &kGreen, 0.25f);
  const int fadedAlpha = faded.pixel(4, 4).a;
  report.check(fadedAlpha > 40 && fadedAlpha < 80, "opacity scales the stamp");

  Surface rubbing(9, 9);
  rubbing.fill(kGreen);
  stampDot(rubbing, 4.5f, 4.5f, 2.0f, nullptr);
  report.check(rubbing.pixel(4, 4).a == 0, "a null colour erases");

  Surface line(40, 20);
  stampLine(line, 2, 3, 36, 14, 1.0f, &kGreen);
  bool continuous = true;
  for (const Point& point : strokePoints(2, 3, 36, 14)) {
    continuous = continuous && line.pixel(static_cast<int>(point.x), static_cast<int>(point.y)).a > 0;
  }
  report.check(continuous, "a stroke has no gaps");
  report.check(stampDot(line, -30, -30, 2.0f, &kGreen) == 0, "off-screen stamps are clipped");

  Surface rect(30, 30);
  drawShape(rect, Shape::Rect, Point{5, 5}, Point{20, 20}, 1.0f, kGreen);
  report.check(rect.pixel(12, 5).a > 0 && rect.pixel(5, 12).a > 0, "a rectangle draws its edges");
  report.check(rect.pixel(12, 12).a == 0, "a rectangle leaves its interior alone");

  Surface oval(41, 41);
  drawShape(oval, Shape::Ellipse, Point{5, 5}, Point{35, 35}, 1.0f, kGreen);
  report.check(oval.pixel(20, 5).a > 0, "an ellipse draws its top");
  report.check(oval.pixel(20, 20).a == 0, "an ellipse leaves its centre alone");

  // --- flood fill ---
  Surface bordered(9, 9);
  for (int y = 0; y < 9; y++)
    for (int x = 0; x < 9; x++)
      if (x == 0 || y == 0 || x == 8 || y == 8) bordered.setPixel(x, y, kBlack);
  report.check(floodFill(bordered, 4, 4, kWhite) == 49, "fill covers the interior only");
  report.check(bordered.pixel(0, 0).r == 0 && bordered.pixel(4, 4).r == 255, "fill respects the border");
  report.check(floodFill(bordered, 4, 4, kWhite) == 0, "filling the same colour does nothing");
  report.check(floodFill(bordered, -1, 0, kWhite) == 0, "fill outside is a no-op");

  Surface split(6, 6);
  for (int i = 0; i < 6; i++) split.setPixel(i, i, kBlack);
  report.check(floodFill(split, 5, 0, kGreen) == 15, "a diagonal barrier does not leak");

  Surface graded(4, 1);
  graded.setPixel(0, 0, Color{100, 100, 100, 255});
  graded.setPixel(1, 0, Color{108, 100, 96, 255});
  graded.setPixel(2, 0, Color{112, 100, 100, 255});
  report.check(floodFill(graded, 0, 0, kWhite, 10) == 2, "tolerance bridges near colours");

  Surface big(200, 200);
  report.check(floodFill(big, 0, 0, kGreen) == 40000, "a 40 000 pixel fill works");

  // --- history ---
  Surface before(10, 10);
  Surface after = before.clone();
  after.setPixel(3, 4, kRed);
  Region region;
  report.check(diffRegion(before, after, &region), "a change produces a region");
  report.check(region.x == 3 && region.y == 4 && region.width == 1 && region.height == 1,
               "the region is the tight box around the change");
  report.check(!diffRegion(before, before.clone(), &region), "no change produces no region");

  Surface canvas(5, 5);
  History history;
  Surface snapshot = canvas.clone();
  canvas.setPixel(1, 1, kRed);
  Region change;
  if (diffRegion(snapshot, canvas, &change)) history.push(change);
  report.check(history.canUndo() && !history.canRedo(), "a push enables undo only");
  report.check(history.undo(canvas) && canvas.pixel(1, 1).a == 0, "undo restores the pixel");
  report.check(history.redo(canvas) && canvas.pixel(1, 1).r == 255, "redo reapplies it");
  history.undo(canvas);
  Surface snapshot2 = canvas.clone();
  canvas.setPixel(2, 2, kBlue);
  Region change2;
  if (diffRegion(snapshot2, canvas, &change2)) history.push(change2);
  report.check(!history.canRedo(), "a new change discards the redo branch");
  report.check(!History().undo(canvas), "undo on empty history reports false");

  // --- checker + png ---
  Surface transparent(8, 8);
  compositeOnChecker(transparent);
  report.check(transparent.pixel(0, 0).a == 255, "the checkerboard fills transparency");
  report.check(transparent.pixel(0, 0).r != transparent.pixel(12, 0).r, "the checkerboard alternates");

  Surface picture(64, 48);
  picture.fill(Color{30, 40, 60, 255});
  stampLine(picture, 4, 4, 60, 40, 3.0f, &kRed);
  const std::wstring pngPath = tempFile(L"paintbox-selftest.png");
  std::string error;
  report.check(writePng(pngPath, picture, &error), "a PNG is written");
  FILE* file = _wfopen(pngPath.c_str(), L"rb");
  bool headerOk = false;
  long size = 0;
  if (file) {
    unsigned char header[8] = {0};
    headerOk = std::fread(header, 1, 8, file) == 8 && header[0] == 0x89 && header[1] == 'P' && header[2] == 'N' &&
               header[3] == 'G';
    std::fseek(file, 0, SEEK_END);
    size = std::ftell(file);
    std::fclose(file);
    _wremove(pngPath.c_str());
  }
  report.check(headerOk, "the PNG has a PNG signature");
  report.check(size > 200, "the PNG has content");

  // --- the drawn title bar ---
  report.check(chrome::hitTestButtons(1100, POINT{1100 - 20, 18}) == chrome::Part::Close, "close button hit test");
  report.check(chrome::hitTestButtons(1100, POINT{1100 - 69, 18}) == chrome::Part::Maximize,
               "maximise button hit test");
  report.check(chrome::hitTestButtons(1100, POINT{12, 18}) == chrome::Part::None, "the title area is not a button");

  writeReport(reportPath, report);
  return report.failures.empty() ? 0 : 1;
}
