// Colour parsing and the HSV conversions the picker needs.
//
// Everything is straight (non-premultiplied) RGBA with 0..255 channels, which
// is what ImageData uses, so no conversion is needed at the canvas boundary.

function clamp255(value) {
  return Math.max(0, Math.min(255, Math.round(value)));
}

export function parseHex(text) {
  if (typeof text !== 'string') return null;
  const value = text.trim().replace(/^#/, '');
  if (/^[0-9a-f]{3}$/i.test(value)) {
    const [r, g, b] = value;
    return { r: parseInt(r + r, 16), g: parseInt(g + g, 16), b: parseInt(b + b, 16), a: 255 };
  }
  if (/^[0-9a-f]{6}$/i.test(value)) {
    return {
      r: parseInt(value.slice(0, 2), 16),
      g: parseInt(value.slice(2, 4), 16),
      b: parseInt(value.slice(4, 6), 16),
      a: 255,
    };
  }
  if (/^[0-9a-f]{8}$/i.test(value)) {
    return {
      r: parseInt(value.slice(0, 2), 16),
      g: parseInt(value.slice(2, 4), 16),
      b: parseInt(value.slice(4, 6), 16),
      a: parseInt(value.slice(6, 8), 16),
    };
  }
  return null;
}

export function toHex(color) {
  const hex = (value) => clamp255(value).toString(16).padStart(2, '0');
  const base = `#${hex(color.r)}${hex(color.g)}${hex(color.b)}`;
  return color.a === undefined || color.a === 255 ? base : `${base}${hex(color.a)}`;
}

export function rgbToHsv({ r, g, b }) {
  const max = Math.max(r, g, b) / 255;
  const min = Math.min(r, g, b) / 255;
  const delta = max - min;
  let h = 0;
  if (delta > 0) {
    if (max === r / 255) h = ((g - b) / 255 / delta) % 6;
    else if (max === g / 255) h = (b - r) / 255 / delta + 2;
    else h = (r - g) / 255 / delta + 4;
    h *= 60;
    if (h < 0) h += 360;
  }
  return { h, s: max === 0 ? 0 : delta / max, v: max };
}

export function hsvToRgb({ h, s, v }) {
  const hue = ((h % 360) + 360) % 360;
  const c = v * s;
  const x = c * (1 - Math.abs(((hue / 60) % 2) - 1));
  const m = v - c;
  const segment = Math.floor(hue / 60);
  const [r, g, b] = [
    [c, x, 0],
    [x, c, 0],
    [0, c, x],
    [0, x, c],
    [x, 0, c],
    [c, 0, x],
  ][segment % 6];
  return { r: clamp255((r + m) * 255), g: clamp255((g + m) * 255), b: clamp255((b + m) * 255), a: 255 };
}

/** Lighten or darken towards white or black, for the palette strip. */
export function shade(color, amount) {
  const target = amount >= 0 ? 255 : 0;
  const t = Math.abs(amount);
  return {
    r: clamp255(color.r + (target - color.r) * t),
    g: clamp255(color.g + (target - color.g) * t),
    b: clamp255(color.b + (target - color.b) * t),
    a: color.a ?? 255,
  };
}
