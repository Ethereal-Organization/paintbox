import test from 'node:test';
import assert from 'node:assert/strict';
import { parseHex, toHex, rgbToHsv, hsvToRgb, shade } from '../src/color.js';

test('hex shorthand and long form parse to the same colour', () => {
  assert.deepEqual(parseHex('#f0a'), { r: 255, g: 0, b: 170, a: 255 });
  assert.deepEqual(parseHex('ff00aa'), { r: 255, g: 0, b: 170, a: 255 });
  assert.deepEqual(parseHex('#FF00AA'), { r: 255, g: 0, b: 170, a: 255 });
});

test('eight-digit hex keeps the alpha channel', () => {
  assert.deepEqual(parseHex('#11223344'), { r: 0x11, g: 0x22, b: 0x33, a: 0x44 });
});

test('junk is rejected instead of guessed', () => {
  for (const value of ['#12', 'rgb(1,2,3)', '', '#gggggg', null, undefined]) {
    assert.equal(parseHex(value), null, `expected null for ${String(value)}`);
  }
});

test('toHex round-trips and pads single digits', () => {
  assert.equal(toHex({ r: 1, g: 2, b: 3 }), '#010203');
  assert.equal(toHex(parseHex('#7ab8d2')), '#7ab8d2');
  assert.equal(toHex({ r: 1, g: 2, b: 3, a: 128 }), '#01020380');
});

test('rgbToHsv lands on the expected primaries', () => {
  const red = rgbToHsv({ r: 255, g: 0, b: 0 });
  assert.equal(red.h, 0);
  assert.equal(red.s, 1);
  assert.equal(red.v, 1);
  assert.equal(rgbToHsv({ r: 0, g: 255, b: 0 }).h, 120);
  assert.equal(rgbToHsv({ r: 0, g: 0, b: 255 }).h, 240);
  const grey = rgbToHsv({ r: 128, g: 128, b: 128 });
  assert.equal(grey.h, 0);
  assert.equal(grey.s, 0);
});

test('rgb -> hsv -> rgb survives a round trip', () => {
  const colors = [
    { r: 12, g: 200, b: 64 },
    { r: 250, g: 120, b: 8 },
    { r: 5, g: 5, b: 5 },
    { r: 255, g: 255, b: 255 },
    { r: 90, g: 90, b: 200 },
  ];
  for (const color of colors) {
    const back = hsvToRgb(rgbToHsv(color));
    for (const channel of ['r', 'g', 'b']) {
      assert.ok(Math.abs(back[channel] - color[channel]) <= 1, `${channel} drifted: ${JSON.stringify(back)}`);
    }
    assert.equal(back.a, 255);
  }
});

test('shade moves towards white and black and clamps', () => {
  assert.deepEqual(shade({ r: 0, g: 0, b: 0 }, 1), { r: 255, g: 255, b: 255, a: 255 });
  assert.deepEqual(shade({ r: 200, g: 200, b: 200 }, -1), { r: 0, g: 0, b: 0, a: 255 });
  const halfway = shade({ r: 0, g: 0, b: 0 }, 0.5);
  assert.equal(halfway.r, 128);
});
