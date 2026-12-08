// The browser side: pointer handling, tool switching and the canvas plumbing.
//
// All the pixel work lives in ../src/, which is plain ES modules with no DOM
// references, so node --test can exercise it directly.

import { Surface } from '../src/surface.js';
import { stampDot, stampLine, drawShape } from '../src/brush.js';
import { floodFill } from '../src/fill.js';
import { diffRegion, History } from '../src/history.js';
import { parseHex, toHex } from '../src/color.js';

const board = document.querySelector('#board');
const preview = document.querySelector('#preview');
const context = board.getContext('2d', { willReadFrequently: true });
const previewContext = preview.getContext('2d');

const surface = new Surface(board.width, board.height);
const history = new History({ limit: 80 });
const image = new ImageData(surface.data, surface.width, surface.height);

const state = {
  tool: 'brush',
  radius: 6,
  opacity: 1,
  color: parseHex('#ff5c7a'),
  drawing: false,
  from: null,
  last: null,
  pendingBefore: null,
};

const status = document.querySelector('#status');
const colorInput = document.querySelector('#color');
const sizeInput = document.querySelector('#size');
const sizeOut = document.querySelector('#sizeOut');
const opacityInput = document.querySelector('#opacity');
const opacityOut = document.querySelector('#opacityOut');
const undoButton = document.querySelector('#undo');
const redoButton = document.querySelector('#redo');

function paint() {
  context.putImageData(image, 0, 0);
}

function setStatus(extra = '') {
  const place = state.last ? ` · ${Math.round(state.last.x)}, ${Math.round(state.last.y)}` : '';
  status.textContent = `${state.tool} · size ${Math.round(state.radius * 2)}${place}${extra}`;
  undoButton.disabled = !history.canUndo;
  redoButton.disabled = !history.canRedo;
}

function setTool(tool) {
  state.tool = tool;
  for (const button of document.querySelectorAll('[data-tool]')) {
    button.setAttribute('aria-pressed', String(button.dataset.tool === tool));
  }
  board.style.cursor = tool === 'pick' ? 'crosshair' : 'crosshair';
  setStatus();
}

function beginHistory() {
  state.pendingBefore = surface.clone();
}

function commitHistory() {
  if (!state.pendingBefore) return;
  history.push(diffRegion(state.pendingBefore, surface, surface.width, surface.height));
  state.pendingBefore = null;
  setStatus();
}

/** Canvas pixel coordinates for a pointer event, scaled from CSS size. */
function pointOf(event) {
  const rect = board.getBoundingClientRect();
  return {
    x: (event.clientX - rect.left) * (board.width / rect.width),
    y: (event.clientY - rect.top) * (board.height / rect.height),
  };
}

function clearPreview() {
  previewContext.clearRect(0, 0, preview.width, preview.height);
}

function drawPreview(from, to) {
  clearPreview();
  if (!['line', 'rect', 'ellipse'].includes(state.tool)) return;
  previewContext.save();
  previewContext.strokeStyle = 'rgba(255,255,255,0.9)';
  previewContext.setLineDash([6, 5]);
  previewContext.lineWidth = 1;
  previewContext.beginPath();
  if (state.tool === 'line') {
    previewContext.moveTo(from.x, from.y);
    previewContext.lineTo(to.x, to.y);
  } else if (state.tool === 'rect') {
    previewContext.rect(Math.min(from.x, to.x), Math.min(from.y, to.y), Math.abs(to.x - from.x), Math.abs(to.y - from.y));
  } else {
    const cx = (from.x + to.x) / 2;
    const cy = (from.y + to.y) / 2;
    previewContext.ellipse(cx, cy, Math.abs(to.x - from.x) / 2, Math.abs(to.y - from.y) / 2, 0, 0, Math.PI * 2);
  }
  previewContext.stroke();
  previewContext.restore();
}

function colorForTool() {
  return state.tool === 'eraser' ? null : state.color;
}

function onPointerDown(event) {
  if (event.button !== 0) return;
  // Capture keeps the stroke alive when the pointer leaves the canvas, but a
  // synthetic or already-released pointer has nothing to capture.
  try {
    board.setPointerCapture(event.pointerId);
  } catch {
    /* not capturable: fall back to plain pointer events */
  }
  const point = pointOf(event);
  state.last = point;

  if (state.tool === 'pick') {
    const pixel = surface.getPixel(Math.floor(point.x), Math.floor(point.y));
    if (pixel && pixel.a > 0) {
      state.color = { r: pixel.r, g: pixel.g, b: pixel.b, a: 255 };
      colorInput.value = toHex(state.color);
    }
    setStatus();
    return;
  }

  beginHistory();
  state.drawing = true;
  state.from = point;

  if (state.tool === 'fill') {
    floodFill(surface, point.x, point.y, state.color, { tolerance: 0 });
    paint();
    commitHistory();
    state.drawing = false;
    return;
  }

  if (state.tool === 'brush' || state.tool === 'eraser') {
    stampDot(surface, point.x, point.y, state.radius, colorForTool(), state.opacity);
    paint();
    setStatus();
  }
}

function onPointerMove(event) {
  const point = pointOf(event);
  state.last = point;
  if (!state.drawing) {
    setStatus();
    return;
  }
  if (state.tool === 'brush' || state.tool === 'eraser') {
    stampLine(surface, state.from.x, state.from.y, point.x, point.y, state.radius, colorForTool(), state.opacity);
    state.from = point;
    paint();
  } else {
    drawPreview(state.from, point);
  }
  setStatus();
}

function onPointerUp(event) {
  if (!state.drawing) return;
  const point = pointOf(event);
  state.drawing = false;
  if (['line', 'rect', 'ellipse'].includes(state.tool)) {
    drawShape(surface, { tool: state.tool, from: state.from, to: point }, state.radius, state.color, state.opacity);
    paint();
  }
  clearPreview();
  state.from = null;
  commitHistory();
}

function undo() {
  if (history.undo(surface)) {
    paint();
    clearPreview();
    setStatus();
  }
}

function redo() {
  if (history.redo(surface)) {
    paint();
    clearPreview();
    setStatus();
  }
}

function clearCanvas() {
  beginHistory();
  surface.clear();
  paint();
  commitHistory();
}

function savePng() {
  board.toBlob((blob) => {
    if (!blob) return;
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url;
    link.download = `paintbox-${new Date().toISOString().slice(0, 19).replace(/[:T]/g, '-')}.png`;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 4000);
  }, 'image/png');
}

// --- wiring ---------------------------------------------------------------

for (const button of document.querySelectorAll('[data-tool]')) {
  button.addEventListener('click', () => setTool(button.dataset.tool));
}

colorInput.addEventListener('input', () => {
  const parsed = parseHex(colorInput.value);
  if (parsed) {
    state.color = parsed;
    setStatus();
  }
});

sizeInput.addEventListener('input', () => {
  state.radius = Number(sizeInput.value) / 2;
  sizeOut.value = sizeInput.value;
  setStatus();
});

opacityInput.addEventListener('input', () => {
  state.opacity = Number(opacityInput.value) / 100;
  opacityOut.value = `${opacityInput.value}%`;
  setStatus();
});

undoButton.addEventListener('click', undo);
redoButton.addEventListener('click', redo);
document.querySelector('#clear').addEventListener('click', clearCanvas);
document.querySelector('#save').addEventListener('click', savePng);

board.addEventListener('pointerdown', onPointerDown);
board.addEventListener('pointermove', onPointerMove);
board.addEventListener('pointerup', onPointerUp);
board.addEventListener('pointercancel', onPointerUp);

window.addEventListener('keydown', (event) => {
  const meta = event.ctrlKey || event.metaKey;
  if (meta && event.key.toLowerCase() === 'z') {
    event.preventDefault();
    if (event.shiftKey) redo();
    else undo();
    return;
  }
  if (meta && event.key.toLowerCase() === 'y') {
    event.preventDefault();
    redo();
    return;
  }
  const shortcuts = { b: 'brush', e: 'eraser', l: 'line', r: 'rect', o: 'ellipse', f: 'fill', i: 'pick' };
  const tool = shortcuts[event.key.toLowerCase()];
  if (tool && !meta) {
    setTool(tool);
    return;
  }
  if (event.key === '[') {
    sizeInput.value = String(Math.max(1, Number(sizeInput.value) - 2));
    sizeInput.dispatchEvent(new Event('input'));
  } else if (event.key === ']') {
    sizeInput.value = String(Math.min(80, Number(sizeInput.value) + 2));
    sizeInput.dispatchEvent(new Event('input'));
  }
});

setTool('brush');
sizeOut.value = sizeInput.value;
opacityOut.value = `${opacityInput.value}%`;
paint();
setStatus();
