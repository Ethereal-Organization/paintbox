# paintbox

**A paint program in one offline HTML file.**

Brush, eraser, line, rectangle, ellipse, flood fill, colour picker, opacity and
undo — on a real pixel buffer, in ~30 KB of JavaScript with no dependencies and
no network. Double-click `dist/paintbox.html` and it works, forever, on any
machine with a browser.

```bash
npm run build          # dist/paintbox.html — one file, no imports
npm start              # or develop against http://127.0.0.1:8080
npm test               # 38 tests, no browser needed
```

## Using it

| Tool | Key | What it does |
| --- | --- | --- |
| Brush | `B` | Antialiased round stamp, interpolated between pointer events |
| Eraser | `E` | Destination-out: removes alpha instead of painting |
| Line | `L` | Straight stroke, previewed while you drag |
| Rect | `R` | Rectangle outline |
| Ellipse | `O` | Ellipse outline |
| Fill | `F` | Flood fill, stops at any different colour |
| Pick | `I` | Samples a pixel into the colour swatch |

`[` and `]` change the brush size, `Ctrl+Z` undoes, `Ctrl+Shift+Z` (or `Ctrl+Y`)
redoes, and **Save PNG** downloads the canvas at its native resolution.

The canvas is 1200x800 and stays that size in the file — the CSS scales it to
fit the window, so strokes always land on whole pixels.

## How it works

```
pointer ─▶ app/main.js ─▶ brush/line/fill ─▶ src/surface.js (RGBA bytes)
                                    │                    │
                              src/history.js       putImageData ─▶ <canvas>
```

- **`src/surface.js`** — the pixel buffer: `Uint8ClampedArray` of straight RGBA,
  the same layout as `ImageData`, so the browser side is one `putImageData` and
  the tests need no canvas at all. Has source-over blending and erase.
- **`src/brush.js`** — Bresenham line between pointer events (a fast drag would
  otherwise leave a dotted trail), a disc stamp with one pixel of feathered
  edge for antialiasing, and the shape outlines.
- **`src/fill.js`** — stack-based flood fill with a per-channel tolerance.
- **`src/history.js`** — undo as **dirty rectangles**: only the box that changed
  is copied, before and after, so a 1200x800 canvas does not cost 4 MB per step.
- **`src/color.js`** — hex parsing, HSV conversion, shading.
- **`build.js`** — inlines every module into one `<script>`, because browsers
  refuse to load ES modules over `file://`. That is the only reason a build
  exists; there is no bundler dependency, just a small resolution pass.

## Tests

`npm test` runs 38 tests against the real pixel code:

- colour parsing (3/6/8-digit hex, junk rejected), HSV round-trips, shading
- surface blending, clipping, clone independence, fill and clear
- stroke interpolation endpoints and adjacency, soft brush edges, opacity,
  erasing, off-canvas clipping, shape outlines staying inside their box
- flood fill: border containment, diagonal leaks, tolerance, a 40 000-pixel area
- dirty rectangles: exact bounds, restore, undo/redo both directions, the cap

## Limits (on purpose)

- **No layers** and no selection tools — it is one surface and one history.
- No pressure sensitivity or tilt; pointer pressure is ignored.
- No `.paintbox` file format: PNG export only, so a drawing is a PNG.
- The canvas size is fixed at build time (`index.html`); there is no resize or
  crop yet.
- Undo depth is 80 steps, after which the oldest is dropped.

## License

MIT.
