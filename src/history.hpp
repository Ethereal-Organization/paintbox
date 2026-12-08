// Undo/redo with dirty-rectangle snapshots: a stroke usually touches a small
// box, so only that box is stored, before and after.
#pragma once
#include <deque>
#include <vector>

#include "canvas.hpp"

struct Region {
  int x = 0, y = 0, width = 0, height = 0;
  std::vector<uint8_t> before;
  std::vector<uint8_t> after;
  bool valid() const { return width > 0 && height > 0; }
};

// Bounding box of the pixels that differ. Returns false when nothing changed.
bool diffRegion(const Surface& before, const Surface& after, Region* region);

void applyRegion(Surface& surface, const Region& region, bool useAfter);

class History {
 public:
  void push(Region region);
  bool undo(Surface& surface);
  bool redo(Surface& surface);
  bool canUndo() const { return !past_.empty(); }
  bool canRedo() const { return !future_.empty(); }
  void clear();
  void setLimit(size_t limit) { limit_ = limit; }
  size_t size() const { return past_.size(); }

 private:
  std::deque<Region> past_;
  std::deque<Region> future_;
  size_t limit_ = 60;
};
