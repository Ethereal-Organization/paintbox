// Stamping: every tool ends up as a circle of coverage per pixel, which is what
// gives the brush a soft antialiased edge instead of stair-stepped blobs.

import { Surface } from './surface.js';

/**
 * Integer points on the line from (x0,y0) to (x1,y1), endpoints included.
 * A pointer moving quickly jumps several pixels between events, so a naive
 * "stamp at the cursor" would leave a dotted trail.
 */
export function strokePoints(x0, y0, x1, y1) {
  const points = [];
  let x = Math.round(x0);
  let y = Math.round(y0);
  const endX = Math.round(x1);
  const endY = Math.round(y1);
  const dx = Math.abs(endX - x);
  const dy = -Math.abs(endY - y);
  const stepX = x < endX ? 1 : -1;
  const stepY = y < endY ? 1 : -1;
  let error = dx + dy;
  for (;;) {
    points.push([x, y]);
    if (x === endX && y === endY) break;
    const doubled = 2 * error;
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

/**
 * A filled disc of radius `radius` centred on (cx, cy).
 * `color` null erases instead of painting.
 */
export function stampDot(surface, cx, cy, radius, color, opacity = 1) {
  if (!(surface instanceof Surface)) throw new Error('stampDot needs a Surface');
  const r = Math.max(0.5, radius);
  const reach = r + 1;
  const minX = Math.max(0, Math.floor(cx - reach));
  const maxX = Math.min(surface.width - 1, Math.ceil(cx + reach));
  const minY = Math.max(0, Math.floor(cy - reach));
  const maxY = Math.min(surface.height - 1, Math.ceil(cy + reach));
  let touched = 0;
  for (let y = minY; y <= maxY; y++) {
    for (let x = minX; x <= maxX; x++) {
      const distance = Math.hypot(x + 0.5 - cx, y + 0.5 - cy);
      // One pixel of feathered edge, so a radius-2 brush is not a hard square.
      const coverage = Math.max(0, Math.min(1, r + 0.5 - distance)) * opacity;
      if (coverage <= 0) continue;
      if (color) surface.blendPixel(x, y, color, coverage);
      else surface.erasePixel(x, y, coverage);
      touched++;
    }
  }
  return touched;
}

/** Stamp along a whole line, the path a single pointer move traces. */
export function stampLine(surface, x0, y0, x1, y1, radius, color, opacity = 1) {
  let touched = 0;
  for (const [x, y] of strokePoints(x0, y0, x1, y1)) {
    touched += stampDot(surface, x + 0.5, y + 0.5, radius, color, opacity);
  }
  return touched;
}

const ELLIPSE_STEPS = 256;

/** Outline points of an ellipse inside the given box. */
export function ellipseOutline(x0, y0, x1, y1, steps = ELLIPSE_STEPS) {
  const cx = (x0 + x1) / 2;
  const cy = (y0 + y1) / 2;
  const rx = Math.abs(x1 - x0) / 2;
  const ry = Math.abs(y1 - y0) / 2;
  const points = [];
  for (let i = 0; i <= steps; i++) {
    const angle = (i / steps) * Math.PI * 2;
    points.push([cx + Math.cos(angle) * rx, cy + Math.sin(angle) * ry]);
  }
  return points;
}

/** Corner points of a rectangle, in drawing order. */
export function rectOutline(x0, y0, x1, y1) {
  return [
    [x0, y0],
    [x1, y0],
    [x1, y1],
    [x0, y1],
    [x0, y0],
  ];
}

/**
 * Render a shape described in image coordinates onto `surface`. Used both for
 * the live preview (on a scratch surface) and for the committed shape.
 */
export function drawShape(surface, shape, radius, color, opacity = 1) {
  const { tool, from, to } = shape;
  if (tool === 'line') {
    return stampLine(surface, from.x, from.y, to.x, to.y, radius, color, opacity);
  }
  const outline = tool === 'rect' ? rectOutline(from.x, from.y, to.x, to.y) : ellipseOutline(from.x, from.y, to.x, to.y);
  let touched = 0;
  for (let i = 1; i < outline.length; i++) {
    const [ax, ay] = outline[i - 1];
    const [bx, by] = outline[i];
    touched += stampLine(surface, ax + 0.5, ay + 0.5, bx + 0.5, by + 0.5, radius, color, opacity);
  }
  return touched;
}
