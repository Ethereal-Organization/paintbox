// The pixel buffer the whole app paints into.
//
// It is deliberately just a Uint8ClampedArray of straight RGBA, the same layout
// as ImageData, so the browser side is a single putImageData call and the tests
// can run without a canvas.

export class Surface {
  constructor(width, height) {
    if (!(width > 0) || !(height > 0)) throw new Error(`bad surface size ${width}x${height}`);
    this.width = width;
    this.height = height;
    this.data = new Uint8ClampedArray(width * height * 4);
  }

  contains(x, y) {
    return x >= 0 && y >= 0 && x < this.width && y < this.height;
  }

  index(x, y) {
    return (y * this.width + x) * 4;
  }

  getPixel(x, y) {
    if (!this.contains(x, y)) return null;
    const i = this.index(x, y);
    return { r: this.data[i], g: this.data[i + 1], b: this.data[i + 2], a: this.data[i + 3] };
  }

  /** Replace a pixel outright, ignoring what was there. */
  setPixel(x, y, color) {
    if (!this.contains(x, y)) return;
    const i = this.index(x, y);
    this.data[i] = color.r;
    this.data[i + 1] = color.g;
    this.data[i + 2] = color.b;
    this.data[i + 3] = color.a ?? 255;
  }

  /**
   * Source-over blend of `color` at `coverage` (0..1), used for antialiased
   * brush edges. Coverage multiplies the source alpha.
   */
  blendPixel(x, y, color, coverage = 1) {
    if (!this.contains(x, y) || coverage <= 0) return;
    const i = this.index(x, y);
    const srcA = ((color.a ?? 255) / 255) * Math.min(1, coverage);
    if (srcA >= 1) {
      this.data[i] = color.r;
      this.data[i + 1] = color.g;
      this.data[i + 2] = color.b;
      this.data[i + 3] = 255;
      return;
    }
    const dstA = this.data[i + 3] / 255;
    const outA = srcA + dstA * (1 - srcA);
    if (outA <= 0) {
      this.data[i] = this.data[i + 1] = this.data[i + 2] = this.data[i + 3] = 0;
      return;
    }
    this.data[i] = (color.r * srcA + this.data[i] * dstA * (1 - srcA)) / outA;
    this.data[i + 1] = (color.g * srcA + this.data[i + 1] * dstA * (1 - srcA)) / outA;
    this.data[i + 2] = (color.b * srcA + this.data[i + 2] * dstA * (1 - srcA)) / outA;
    this.data[i + 3] = outA * 255;
  }

  /** Destination-out: knock a hole in the layer, used by the eraser. */
  erasePixel(x, y, coverage = 1) {
    if (!this.contains(x, y) || coverage <= 0) return;
    const i = this.index(x, y);
    this.data[i + 3] = this.data[i + 3] * (1 - Math.min(1, coverage));
    if (this.data[i + 3] === 0) {
      this.data[i] = this.data[i + 1] = this.data[i + 2] = 0;
    }
  }

  fill(color) {
    for (let i = 0; i < this.data.length; i += 4) {
      this.data[i] = color.r;
      this.data[i + 1] = color.g;
      this.data[i + 2] = color.b;
      this.data[i + 3] = color.a ?? 255;
    }
  }

  clear() {
    this.data.fill(0);
  }

  clone() {
    const copy = new Surface(this.width, this.height);
    copy.data.set(this.data);
    return copy;
  }

  /** Bytes per row, for callers that copy regions around. */
  get stride() {
    return this.width * 4;
  }
}
