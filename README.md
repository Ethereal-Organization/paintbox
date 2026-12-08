<div align="center">

<img src="docs/logo.svg" alt="paintbox" width="440">

**A paint program in one native Windows executable.**

<p>
  <img src="docs/preview.png" alt="A painting made with paintbox's brush, shapes and fill tools" width="760">
  <br>
  <sub>The demo painting from <code>--render</code>, drawn with the app's own brush, shapes and flood fill.</sub>
</p>

</div>

Brush, eraser, line, rectangle, ellipse, flood fill, colour picker, undo and PNG
export — a 394 KB `exe` with no runtime, no installer, no libraries beyond what
Windows already has. Raw Win32, C++17, GDI for the window and a hand-written PNG
writer for the output.

```bash
bash build.sh            # needs LLVM-MinGW (see below) or clang++/g++ on PATH
dist/paintbox.exe        # or build-msvc.cmd from a Developer Command Prompt
```

## Build

Needs a C++17 compiler targeting Windows. This repo uses the portable
LLVM-MinGW toolchain, which is downloaded rather than committed:

```bash
mkdir -p .tools && cd .tools
# grab llvm-mingw-*-msvcrt-x86_64.zip from
# https://github.com/mstorsjo/llvm-mingw/releases and extract here
cd ..
bash build.sh
```

`build.sh` uses `$CXX` if set, then the bundled `clang++`, then `clang++`/`g++`
from `PATH`. On a machine with Visual Studio, `build-msvc.cmd` builds the same
executable with `cl`.

## Using it

| Tool | Key | What it does |
| --- | --- | --- |
| Brush | `B` | Antialiased round stamp, interpolated between mouse moves |
| Eraser | `E` | Removes alpha instead of painting |
| Line | `L` | Straight stroke, previewed while you drag |
| Rect | `R` | Rectangle outline |
| Oval | `O` | Ellipse outline |
| Fill | `F` | Flood fill, stops at any different colour |
| Pick | `I` | Samples a pixel into the current colour |

The title bar is drawn by the app itself — drag it to move the window,
double-click it to maximise, or drag any edge (or corner) to resize; its three
buttons minimise, maximise and close. Windows still provides the snapping,
drag-to-restore and keyboard behaviour.

`[` and `]` change the brush size, `Ctrl+Z` undoes, `Ctrl+Shift+Z` (or `Ctrl+Y`)
redoes, `Ctrl+S` saves a PNG, and `Esc` cancels the shape you are dragging. The
16-colour palette is under the tool buttons.

The canvas is 1200x800 and stays that size; the window scales it to fit, so
strokes always land on whole pixels.

## Headless modes

The app has no console (it is a GUI subsystem binary), so its headless modes
write files instead of printing:

```bash
dist/paintbox.exe --render out.png        # paint a demo picture and save it
dist/paintbox.exe --render-chrome bar.png # just the drawn title bar, for eyeballing
dist/paintbox.exe --selftest --report r.json   # 53 engine checks, exit 1 on failure
dist/paintbox.exe --smoke                 # open a window, paint, quit after 1.4 s
```

`--selftest` is what CI runs: it exercises the same engine the window uses —
blending, erase, brush edges, stroke interpolation, shapes, flood fill, the
dirty-rectangle history, the PNG writer and the title-bar hit testing — and
reports `{"checks":53,"passed":53,"failed":0}`.

## How it works

```
mouse ─▶ src/main.cpp ─▶ brush/line/fill ─▶ src/canvas.cpp (RGBA surface)
                                                    │
                                          src/history.cpp (dirty rects)
                                                    │
                                     GDI StretchDIBits ─▶ window
                                     src/png.cpp ──────▶ .png file
```

- **`src/canvas.cpp`** — the pixel buffer: straight RGBA bytes, source-over
  blending, destination-out erase, and the transparency checkerboard.
- **`src/brush.cpp`** — Bresenham between mouse events (a fast drag would
  otherwise leave a dotted trail), a disc stamp with a feathered edge, shape
  outlines, and flood fill with a per-channel tolerance.
- **`src/history.cpp`** — undo as **dirty rectangles**: only the box that changed
  is stored, before and after, so a stroke does not cost 3.8 MB of undo memory.
- **`src/png.cpp`** — a real PNG written by hand: signature, IHDR, IDAT (deflate
  *stored* blocks), IEND, CRC32. No zlib.
- **`src/chrome.cpp`** — the custom title bar: the window's non-client area is
  removed and the top 36 px of the client are drawn by us; WM_NCHITTEST still
  hands dragging, snapping and the resize edges back to Windows.
- **`src/main.cpp`** — the window, toolbar, mouse handling, save dialog and the
  headless modes.

## Limits (on purpose)

- **PNGs are uncompressed.** The writer emits valid "stored" deflate blocks, so
  a full 1200x800 canvas saves as a ~3.7 MB file that every viewer opens. It is
  correct, not small.
- No layers and no selection tools — one surface, one history.
- No pressure or tilt sensitivity; the mouse is the only input modelled.
- The canvas size is fixed at 1200x800; there is no resize or crop.
- Undo depth is 60 steps, after which the oldest is dropped.

## License

MIT.
