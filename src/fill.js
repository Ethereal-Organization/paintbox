// Flood fill, scanline-free and stack based: throw the four neighbours on a
// stack, skip anything already visited, stop at pixels outside the tolerance.

function within(color, target, tolerance) {
  return (
    Math.abs(color.r - target.r) <= tolerance &&
    Math.abs(color.g - target.g) <= tolerance &&
    Math.abs(color.b - target.b) <= tolerance &&
    Math.abs(color.a - target.a) <= tolerance
  );
}

/**
 * Fill the region of `surface` connected to (startX, startY) whose colour is
 * within `tolerance` (0..255, per channel) of the pixel under the cursor.
 * Returns the number of pixels changed.
 */
export function floodFill(surface, startX, startY, color, { tolerance = 0 } = {}) {
  const x0 = Math.round(startX);
  const y0 = Math.round(startY);
  const target = surface.getPixel(x0, y0);
  if (!target) return 0;

  const replacement = { r: color.r, g: color.g, b: color.b, a: color.a ?? 255 };
  if (within(target, replacement, 0)) return 0;

  const { width, height } = surface;
  const visited = new Uint8Array(width * height);
  const stack = [x0, y0];
  let changed = 0;

  while (stack.length > 0) {
    const y = stack.pop();
    const x = stack.pop();
    if (x < 0 || y < 0 || x >= width || y >= height) continue;
    const cell = y * width + x;
    if (visited[cell]) continue;
    visited[cell] = 1;
    const pixel = surface.getPixel(x, y);
    if (!within(pixel, target, tolerance)) continue;
    surface.setPixel(x, y, replacement);
    changed++;
    stack.push(x + 1, y, x - 1, y, x, y + 1, x, y - 1);
  }
  return changed;
}
