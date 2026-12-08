import test from 'node:test';
import assert from 'node:assert/strict';
import { floodFill } from '../src/fill.js';
import { Surface } from '../src/surface.js';

const BLACK = { r: 0, g: 0, b: 0, a: 255 };
const WHITE = { r: 255, g: 255, b: 255, a: 255 };
const GREEN = { r: 0, g: 200, b: 0, a: 255 };

/** A 9x9 canvas with a one-pixel black border and a transparent inside. */
function bordered() {
  const surface = new Surface(9, 9);
  for (let y = 0; y < 9; y++) {
    for (let x = 0; x < 9; x++) {
      if (x === 0 || y === 0 || x === 8 || y === 8) surface.setPixel(x, y, BLACK);
    }
  }
  return surface;
}

test('fill stops at the border and covers the interior only', () => {
  const surface = bordered();
  const changed = floodFill(surface, 4, 4, WHITE);
  assert.equal(changed, 7 * 7);
  assert.deepEqual(surface.getPixel(4, 4), WHITE);
  assert.deepEqual(surface.getPixel(1, 7), WHITE);
  assert.deepEqual(surface.getPixel(0, 0), BLACK, 'border untouched');
});

test('filling with the colour already there does nothing', () => {
  const surface = new Surface(3, 3);
  surface.fill(WHITE);
  assert.equal(floodFill(surface, 1, 1, WHITE), 0);
});

test('fill outside the canvas is a no-op', () => {
  const surface = new Surface(3, 3);
  assert.equal(floodFill(surface, -1, 0, WHITE), 0);
  assert.equal(floodFill(surface, 3, 0, WHITE), 0);
});

test('a diagonal barrier does not leak', () => {
  const surface = new Surface(6, 6);
  for (let i = 0; i < 6; i++) surface.setPixel(i, i, BLACK);
  const changed = floodFill(surface, 5, 0, GREEN);
  // Above the diagonal: 15 pixels of the 6x6 grid.
  assert.equal(changed, 15);
  assert.deepEqual(surface.getPixel(5, 0), GREEN);
  assert.deepEqual(surface.getPixel(0, 5), { r: 0, g: 0, b: 0, a: 0 }, 'other side untouched');
});

test('tolerance bridges near-identical colours', () => {
  const surface = new Surface(4, 1);
  surface.setPixel(0, 0, { r: 100, g: 100, b: 100, a: 255 });
  surface.setPixel(1, 0, { r: 108, g: 100, b: 96, a: 255 });
  surface.setPixel(2, 0, { r: 112, g: 100, b: 100, a: 255 });
  assert.equal(floodFill(surface, 0, 0, WHITE, { tolerance: 10 }), 2);
  assert.deepEqual(surface.getPixel(1, 0), WHITE);
  assert.deepEqual(surface.getPixel(2, 0), { r: 112, g: 100, b: 100, a: 255 });
});

test('a large open area is filled without blowing the stack', () => {
  const surface = new Surface(200, 200);
  const changed = floodFill(surface, 0, 0, GREEN);
  assert.equal(changed, 200 * 200);
  assert.deepEqual(surface.getPixel(199, 199), GREEN);
});
