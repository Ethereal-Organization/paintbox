import test from 'node:test';
import assert from 'node:assert/strict';
import { strokePoints, stampDot, stampLine, rectOutline, ellipseOutline, drawShape } from '../src/brush.js';
import { Surface } from '../src/surface.js';

const INK = { r: 20, g: 220, b: 120, a: 255 };
const alphaAt = (surface, x, y) => (surface.getPixel(x, y) ?? { a: 0 }).a;

test('a stroke is a connected run of integer points', () => {
  assert.deepEqual(strokePoints(0, 0, 0, 0), [[0, 0]]);
  assert.equal(strokePoints(0, 0, 10, 0).length, 11);
  assert.equal(strokePoints(0, 0, 0, 10).length, 11);
  const diagonal = strokePoints(0, 0, 4, 4);
  assert.equal(diagonal.length, 5);
  // Steps never skip: every point is one pixel from the previous one.
  for (let i = 1; i < diagonal.length; i++) {
    const [ax, ay] = diagonal[i - 1];
    const [bx, by] = diagonal[i];
    assert.ok(Math.abs(bx - ax) <= 1 && Math.abs(by - ay) <= 1);
  }
  // Direction is preserved when dragging up and to the left.
  assert.deepEqual(strokePoints(3, 3, 0, 0), [[3, 3], [2, 2], [1, 1], [0, 0]]);
});

test('a dot paints its centre and fades at the rim', () => {
  const surface = new Surface(21, 21);
  const touched = stampDot(surface, 10.5, 10.5, 3, INK);
  assert.ok(touched > 0);
  assert.equal(alphaAt(surface, 10, 10), 255);
  assert.equal(alphaAt(surface, 0, 0), 0);
  const rim = alphaAt(surface, 13, 10);
  assert.ok(rim > 0 && rim < 255, `expected a soft edge, got ${rim}`);
});

test('opacity scales the whole stamp', () => {
  const surface = new Surface(9, 9);
  stampDot(surface, 4.5, 4.5, 2, INK, 0.25);
  const centre = alphaAt(surface, 4, 4);
  assert.ok(centre > 40 && centre < 80, `expected about 64, got ${centre}`);
});

test('a null colour erases', () => {
  const surface = new Surface(9, 9);
  surface.fill(INK);
  stampDot(surface, 4.5, 4.5, 2, null);
  assert.equal(alphaAt(surface, 4, 4), 0);
  assert.equal(alphaAt(surface, 0, 0), 255);
});

test('stamping along a line leaves no gaps', () => {
  const surface = new Surface(40, 20);
  stampLine(surface, 2, 3, 36, 14, 1, INK);
  for (const [x, y] of strokePoints(2, 3, 36, 14)) {
    assert.ok(alphaAt(surface, x, y) > 0, `gap at ${x},${y}`);
  }
});

test('offscreen stamps are clipped, not fatal', () => {
  const surface = new Surface(5, 5);
  assert.equal(stampDot(surface, -30, -30, 2, INK), 0);
  // A stroke that ends just outside still paints the pixels its radius reaches.
  assert.ok(stampLine(surface, -5, -5, -1, -1, 2, INK) > 0);
  assert.ok(alphaAt(surface, 0, 0) > 0, 'the edge it touches is painted');
  assert.equal(alphaAt(surface, 4, 4), 0, 'the far side stays clean');
});

test('rectangle and ellipse outlines describe closed shapes', () => {
  const rect = rectOutline(1, 2, 5, 6);
  assert.deepEqual(rect[0], rect[rect.length - 1]);
  assert.equal(rect.length, 5);
  const ellipse = ellipseOutline(0, 0, 10, 10, 8);
  assert.equal(ellipse.length, 9);
  assert.deepEqual(ellipse[0].map(Math.round), ellipse[8].map(Math.round));
  // Every point stays inside the box it was given.
  for (const [x, y] of ellipse) {
    assert.ok(x >= -0.01 && x <= 10.01 && y >= -0.01 && y <= 10.01, `${x},${y} escaped`);
  }
});

test('drawShape paints a line, a rectangle and an ellipse', () => {
  const line = new Surface(30, 10);
  assert.ok(drawShape(line, { tool: 'line', from: { x: 1, y: 5 }, to: { x: 28, y: 5 } }, 1, INK) > 0);
  assert.ok(alphaAt(line, 15, 5) > 0);

  const rect = new Surface(30, 30);
  drawShape(rect, { tool: 'rect', from: { x: 5, y: 5 }, to: { x: 20, y: 20 } }, 1, INK);
  assert.ok(alphaAt(rect, 12, 5) > 0, 'top edge');
  assert.ok(alphaAt(rect, 5, 12) > 0, 'left edge');
  assert.equal(alphaAt(rect, 12, 12), 0, 'interior stays empty');

  const ellipse = new Surface(41, 41);
  drawShape(ellipse, { tool: 'ellipse', from: { x: 5, y: 5 }, to: { x: 35, y: 35 } }, 1, INK);
  assert.ok(alphaAt(ellipse, 20, 5) > 0, 'top of the ellipse');
  assert.equal(alphaAt(ellipse, 20, 20), 0, 'centre stays empty');
});
