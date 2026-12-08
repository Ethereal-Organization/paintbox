import test from 'node:test';
import assert from 'node:assert/strict';
import { diffRegion, applyRegion, History } from '../src/history.js';
import { Surface } from '../src/surface.js';

const RED = { r: 255, g: 0, b: 0, a: 255 };
const BLUE = { r: 0, g: 0, b: 255, a: 255 };

test('an unchanged surface produces no region', () => {
  const surface = new Surface(4, 4);
  assert.equal(diffRegion(surface, surface.clone(), 4, 4), null);
});

test('the region is the tight box around the change', () => {
  const before = new Surface(10, 10);
  const after = before.clone();
  after.setPixel(3, 4, RED);
  const region = diffRegion(before, after, 10, 10);
  assert.deepEqual(
    { x: region.x, y: region.y, width: region.width, height: region.height },
    { x: 3, y: 4, width: 1, height: 1 },
  );
  assert.equal(region.before.length, 4);
  assert.equal(region.before[3], 0);
  assert.equal(region.after[0], 255);
});

test('a two-corner change spans both corners', () => {
  const before = new Surface(8, 8);
  const after = before.clone();
  after.setPixel(1, 1, RED);
  after.setPixel(6, 5, BLUE);
  const region = diffRegion(before, after, 8, 8);
  assert.deepEqual(
    { x: region.x, y: region.y, width: region.width, height: region.height },
    { x: 1, y: 1, width: 6, height: 5 },
  );
});

test('applyRegion restores exactly the stored pixels', () => {
  const before = new Surface(6, 6);
  before.fill(RED);
  const after = before.clone();
  after.setPixel(2, 2, BLUE);
  const region = diffRegion(before, after, 6, 6);
  applyRegion(after, region, region.before);
  assert.deepEqual(after.getPixel(2, 2), RED);
  assert.deepEqual(after.getPixel(5, 5), RED);
});

test('undo and redo walk the history both ways', () => {
  const surface = new Surface(5, 5);
  const history = new History();
  const snapshot = surface.clone();
  surface.setPixel(1, 1, RED);
  history.push(diffRegion(snapshot, surface, 5, 5));

  assert.equal(history.canUndo, true);
  assert.equal(history.canRedo, false);

  assert.equal(history.undo(surface), true);
  assert.equal(surface.getPixel(1, 1).a, 0);
  assert.equal(history.canUndo, false);
  assert.equal(history.canRedo, true);

  assert.equal(history.redo(surface), true);
  assert.deepEqual(surface.getPixel(1, 1), RED);
  assert.equal(history.canRedo, false);
});

test('undo and redo on empty history report false', () => {
  const history = new History();
  assert.equal(history.undo(new Surface(2, 2)), false);
  assert.equal(history.redo(new Surface(2, 2)), false);
});

test('a new change discards the redo branch', () => {
  const surface = new Surface(4, 4);
  const history = new History();
  let snapshot = surface.clone();
  surface.setPixel(0, 0, RED);
  history.push(diffRegion(snapshot, surface, 4, 4));
  history.undo(surface);
  assert.equal(history.canRedo, true);

  snapshot = surface.clone();
  surface.setPixel(2, 2, BLUE);
  history.push(diffRegion(snapshot, surface, 4, 4));
  assert.equal(history.canRedo, false);
});

test('the history is capped at its limit', () => {
  const surface = new Surface(4, 4);
  const history = new History({ limit: 3 });
  for (let i = 0; i < 6; i++) {
    const snapshot = surface.clone();
    surface.setPixel(i % 4, i % 4, RED);
    history.push(diffRegion(snapshot, surface, 4, 4));
  }
  assert.equal(history.past.length, 3);
  history.clear();
  assert.equal(history.canUndo, false);
});
