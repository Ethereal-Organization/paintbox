// Undo/redo with dirty-rectangle snapshots.
//
// Keeping a full copy of a 1200x800 canvas per step would cost ~4 MB each; a
// stroke usually touches a small box, so only that box is stored, before and
// after. A stroke that covers the canvas still costs one copy, which is the
// same as the naive approach, never worse.

/** Bounding box of the pixels that differ between two surfaces. */
export function diffRegion(before, after, width, height) {
  let minX = width;
  let minY = height;
  let maxX = -1;
  let maxY = -1;

  for (let y = 0; y < height; y++) {
    const row = y * width * 4;
    for (let x = 0; x < width; x++) {
      const i = row + x * 4;
      if (
        before.data[i] !== after.data[i] ||
        before.data[i + 1] !== after.data[i + 1] ||
        before.data[i + 2] !== after.data[i + 2] ||
        before.data[i + 3] !== after.data[i + 3]
      ) {
        if (x < minX) minX = x;
        if (x > maxX) maxX = x;
        if (y < minY) minY = y;
        if (y > maxY) maxY = y;
      }
    }
  }

  if (maxX < 0) return null;

  const w = maxX - minX + 1;
  const h = maxY - minY + 1;
  const beforeRect = new Uint8ClampedArray(w * h * 4);
  const afterRect = new Uint8ClampedArray(w * h * 4);
  for (let row = 0; row < h; row++) {
    const src = ((minY + row) * width + minX) * 4;
    beforeRect.set(before.data.subarray(src, src + w * 4), row * w * 4);
    afterRect.set(after.data.subarray(src, src + w * 4), row * w * 4);
  }
  return { x: minX, y: minY, width: w, height: h, before: beforeRect, after: afterRect };
}

/** Copy a stored rectangle back into a surface. */
export function applyRegion(surface, region, data) {
  for (let row = 0; row < region.height; row++) {
    const dx = ((region.y + row) * surface.width + region.x) * 4;
    surface.data.set(data.subarray(row * region.width * 4, (row + 1) * region.width * 4), dx);
  }
}

export class History {
  constructor({ limit = 60 } = {}) {
    this.limit = limit;
    this.past = [];
    this.future = [];
  }

  get canUndo() {
    return this.past.length > 0;
  }

  get canRedo() {
    return this.future.length > 0;
  }

  /** Record a change; a null region (nothing moved) is ignored. */
  push(region) {
    if (!region) return false;
    this.past.push(region);
    if (this.past.length > this.limit) this.past.shift();
    this.future.length = 0;
    return true;
  }

  undo(surface) {
    const region = this.past.pop();
    if (!region) return false;
    applyRegion(surface, region, region.before);
    this.future.push(region);
    return true;
  }

  redo(surface) {
    const region = this.future.pop();
    if (!region) return false;
    applyRegion(surface, region, region.after);
    this.past.push(region);
    return true;
  }

  clear() {
    this.past.length = 0;
    this.future.length = 0;
  }
}
