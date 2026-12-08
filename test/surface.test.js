import test from 'node:test';
import assert from 'node:assert/strict';
import { Surface } from '../src/surface.js';

const RED = { r: 255, g: 0, b: 0, a: 255 };

test('a new surface is transparent and correctly sized', () => {
  const surface = new Surface(4, 3);
  assert.equal(surface.width, 4);
  assert.equal(surface.height, 3);
  assert.equal(surface.data.length, 4 * 3 * 4);
  assert.equal(surface.stride, 16);
  assert.ok(surface.data.every((value) => value === 0));
});

test('a zero-sized surface is refused', () => {
  assert.throws(() => new Surface(0, 10), /bad surface size/);
});

test('pixels round-trip, and outside the surface is null, not an error', () => {
  const surface = new Surface(3, 3);
  surface.setPixel(1, 2, RED);
  assert.deepEqual(surface.getPixel(1, 2), RED);
  assert.equal(surface.getPixel(1, 1).a, 0);
  assert.equal(surface.getPixel(-1, 0), null);
  assert.equal(surface.getPixel(3, 0), null);
  // Out-of-bounds writes are silently dropped, which keeps brush loops simple.
  assert.doesNotThrow(() => surface.setPixel(9, 9, RED));
});

test('blending opaque paint replaces the pixel', () => {
  const surface = new Surface(2, 2);
  surface.setPixel(0, 0, { r: 0, g: 0, b: 255, a: 255 });
  surface.blendPixel(0, 0, RED, 1);
  assert.deepEqual(surface.getPixel(0, 0), RED);
});

test('half coverage over an empty pixel gives half alpha', () => {
  const surface = new Surface(2, 2);
  surface.blendPixel(0, 0, RED, 0.5);
  const pixel = surface.getPixel(0, 0);
  assert.equal(pixel.r, 255);
  assert.equal(pixel.a, 128);
});

test('zero coverage changes nothing', () => {
  const surface = new Surface(2, 2);
  surface.blendPixel(0, 0, RED, 0);
  assert.equal(surface.getPixel(0, 0).a, 0);
});

test('erase knocks out alpha instead of painting', () => {
  const surface = new Surface(2, 2);
  surface.setPixel(1, 1, RED);
  surface.erasePixel(1, 1, 1);
  assert.deepEqual(surface.getPixel(1, 1), { r: 0, g: 0, b: 0, a: 0 });
  // Half an erase leaves half the alpha behind.
  surface.setPixel(0, 0, RED);
  surface.erasePixel(0, 0, 0.5);
  assert.equal(surface.getPixel(0, 0).a, 128);
});

test('clone copies pixels but not the buffer', () => {
  const surface = new Surface(2, 2);
  surface.setPixel(0, 0, RED);
  const copy = surface.clone();
  assert.deepEqual(copy.getPixel(0, 0), RED);
  copy.setPixel(0, 0, { r: 0, g: 255, b: 0, a: 255 });
  assert.deepEqual(surface.getPixel(0, 0), RED);
});

test('fill and clear cover every pixel', () => {
  const surface = new Surface(3, 3);
  surface.fill(RED);
  const filled = Array.from({ length: 9 }, (_, i) => surface.getPixel(i % 3, Math.floor(i / 3)));
  assert.ok(filled.every((pixel) => pixel.r === 255 && pixel.a === 255));
  surface.clear();
  assert.ok(surface.data.every((value) => value === 0));
});
