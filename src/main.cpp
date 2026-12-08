// paintbox — a paint program in one native Windows executable.
//
// All the pixel work is in canvas/brush/history/png; this file is the window,
// the toolbar, the mouse handling and the headless modes:
//
//   paintbox.exe                       open the app
//   paintbox.exe --render out.png      draw a demo painting and save it
//   paintbox.exe --selftest --report r run the engine checks, write JSON, exit
//   paintbox.exe --smoke               open a window and quit after 1.4 s

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "brush.hpp"
#include "canvas.hpp"
#include "chrome.hpp"
#include "history.hpp"
#include "png.hpp"
#include "selftest.hpp"

namespace {

constexpr int kCanvasWidth = 1200;
constexpr int kCanvasHeight = 800;
constexpr int kToolbarHeight = 84;
constexpr int kContentTop = chrome::kBarHeight;  // the drawn title bar
constexpr int kWindowWidth = 1240;
constexpr int kWindowHeight = 940;
constexpr UINT_PTR kSmokeTimer = 1;

enum class Tool { Brush = 0, Eraser, Line, Rect, Ellipse, Fill, Pick };

const wchar_t* const kToolNames[] = {L"Brush", L"Eraser", L"Line", L"Rect", L"Oval", L"Fill", L"Pick"};

const Color kPalette[16] = {
    {0xff, 0x5c, 0x7a, 255}, {0xff, 0x9d, 0x4d, 255}, {0xff, 0xd6, 0x4d, 255}, {0x8f, 0xe0, 0x6b, 255},
    {0x4d, 0xd4, 0xa6, 255}, {0x4d, 0xc3, 0xff, 255}, {0x6b, 0x8c, 0xff, 255}, {0xa9, 0x7b, 0xff, 255},
    {0xff, 0x7a, 0xd4, 255}, {0xff, 0xff, 0xff, 255}, {0xb4, 0xbd, 0xd0, 255}, {0x6b, 0x74, 0x88, 255},
    {0x2b, 0x31, 0x42, 255}, {0x0f, 0x11, 0x18, 255}, {0x2f, 0x7a, 0x3f, 255}, {0x8a, 0x3b, 0x2f, 255},
};

const COLORREF kBg = RGB(16, 18, 26);
const COLORREF kPanel = RGB(24, 28, 40);
const COLORREF kPanelHi = RGB(35, 40, 56);
const COLORREF kBorder = RGB(46, 53, 71);
const COLORREF kText = RGB(232, 236, 246);
const COLORREF kMuted = RGB(152, 162, 189);
const COLORREF kAccent = RGB(255, 92, 122);

enum Action : int {
  kTool = 1,             // kTool + 0..6
  kPaletteAction = 100,  // kPaletteAction + 0..15
  kUndo = 200,
  kRedo,
  kClear,
  kSave,
  kSmaller,
  kLarger,
};

struct Hit {
  RECT rect;
  int action;
};

struct App {
  Surface surface{kCanvasWidth, kCanvasHeight};
  History history;
  Tool tool = Tool::Brush;
  float radius = 6.0f;
  Color color = kPalette[0];
  bool drawing = false;
  bool hasPending = false;
  Surface pending;
  Point from{0, 0};
  Point last{0, 0};
  int scale = 1;
  int originX = 0;
  int originY = 0;
  std::vector<uint8_t> display;
  BITMAPINFO bmi{};
  bool dirty = true;
  int hoverX = -1;
  int hoverY = -1;
  chrome::Part chromeHover = chrome::Part::None;
};

App g_app;
HWND g_window = nullptr;
std::vector<Hit> g_hits;
std::wstring g_subtitle;

chrome::Style makeStyle() {
  chrome::Style style;
  style.bar = kPanel;
  style.border = kBorder;
  style.text = kText;
  style.muted = kMuted;
  style.hover = RGB(38, 44, 60);
  style.closeHover = RGB(196, 58, 62);
  style.name = L"paintbox";
  return style;
}

chrome::Style g_style = makeStyle();

bool isShapeTool(Tool tool) { return tool == Tool::Line || tool == Tool::Rect || tool == Tool::Ellipse; }

COLORREF toColorRef(Color color) { return RGB(color.r, color.g, color.b); }

void fillRect(HDC dc, const RECT& rect, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  FillRect(dc, &rect, brush);
  DeleteObject(brush);
}

void frameRect(HDC dc, const RECT& rect, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  FrameRect(dc, &rect, brush);
  DeleteObject(brush);
}

void drawLabel(HDC dc, const RECT& rect, const std::wstring& text, COLORREF color) {
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
  RECT copy = rect;
  DrawTextW(dc, text.c_str(), -1, &copy, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  SelectObject(dc, old);
}

void rebuildDisplay() {
  Surface composed = g_app.surface.clone();
  compositeOnChecker(composed);
  const size_t count = static_cast<size_t>(composed.width()) * composed.height();
  g_app.display.resize(count * 4);
  const uint8_t* src = composed.data();
  for (size_t i = 0; i < count; i++) {
    // A 32-bit BI_RGB DIB is BGRA, the surface is RGBA.
    g_app.display[i * 4 + 0] = src[i * 4 + 2];
    g_app.display[i * 4 + 1] = src[i * 4 + 1];
    g_app.display[i * 4 + 2] = src[i * 4 + 0];
    g_app.display[i * 4 + 3] = 255;
  }
  g_app.bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  g_app.bmi.bmiHeader.biWidth = kCanvasWidth;
  g_app.bmi.bmiHeader.biHeight = -kCanvasHeight;  // top-down
  g_app.bmi.bmiHeader.biPlanes = 1;
  g_app.bmi.bmiHeader.biBitCount = 32;
  g_app.bmi.bmiHeader.biCompression = BI_RGB;
  g_app.dirty = false;
}

void updateTitle() {
  std::wstring status = std::wstring(kToolNames[static_cast<int>(g_app.tool)]) + L" · size " +
                        std::to_wstring(static_cast<int>(g_app.radius * 2));
  if (g_app.hoverX >= 0) status += L" · " + std::to_wstring(g_app.hoverX) + L", " + std::to_wstring(g_app.hoverY);
  if (g_app.history.canUndo()) status += L" · undo ready";
  g_subtitle = status;
  SetWindowTextW(g_window, (L"paintbox — " + status).c_str());
}

void layout(int clientWidth, int clientHeight) {
  g_hits.clear();
  const int buttonHeight = 32;
  int x = 14;
  for (int i = 0; i < 7; i++) {
    RECT rect{x, kContentTop + 10, x + 78, kContentTop + 10 + buttonHeight};
    g_hits.push_back(Hit{rect, kTool + i});
    x += 84;
  }

  const int swatch = 24;
  int paletteX = 14;
  for (int i = 0; i < 16; i++) {
    RECT rect{paletteX, kContentTop + 50, paletteX + swatch, kContentTop + 50 + swatch};
    g_hits.push_back(Hit{rect, kPaletteAction + i});
    paletteX += swatch + 4;
  }

  const int sizeX = paletteX + 16;
  g_hits.push_back(Hit{RECT{sizeX, kContentTop + 50, sizeX + 30, kContentTop + 50 + swatch}, kSmaller});
  g_hits.push_back(Hit{RECT{sizeX + 34, kContentTop + 50, sizeX + 64, kContentTop + 50 + swatch}, kLarger});

  int actionX = clientWidth - 14;
  const int actionWidth = 88;
  for (int action : {kSave, kClear, kRedo, kUndo}) {
    RECT rect{actionX - actionWidth, kContentTop + 10, actionX, kContentTop + 10 + buttonHeight};
    g_hits.push_back(Hit{rect, action});
    actionX -= actionWidth + 6;
  }

  const int availableWidth = clientWidth - 28;
  const int availableHeight = clientHeight - kContentTop - kToolbarHeight - 20;
  g_app.scale = std::max(1, std::min(availableWidth / kCanvasWidth, availableHeight / kCanvasHeight));
  const int drawnWidth = kCanvasWidth * g_app.scale;
  const int drawnHeight = kCanvasHeight * g_app.scale;
  g_app.originX = (clientWidth - drawnWidth) / 2;
  g_app.originY = kContentTop + kToolbarHeight + std::max(0, (availableHeight - drawnHeight) / 2) + 6;
}

Point toCanvas(int x, int y) {
  return Point{static_cast<float>(x - g_app.originX) / g_app.scale,
               static_cast<float>(y - g_app.originY) / g_app.scale};
}

Point toScreen(Point point) {
  return Point{static_cast<float>(g_app.originX) + point.x * g_app.scale,
               static_cast<float>(g_app.originY) + point.y * g_app.scale};
}

void commitStroke() {
  if (!g_app.hasPending) return;
  Region region;
  if (diffRegion(g_app.pending, g_app.surface, &region)) g_app.history.push(region);
  g_app.hasPending = false;
  updateTitle();
}

void beginStroke() {
  g_app.pending = g_app.surface.clone();
  g_app.hasPending = true;
}

void savePngDialog(HWND window) {
  wchar_t path[MAX_PATH] = L"painting.png";
  OPENFILENAMEW dialog{};
  dialog.lStructSize = sizeof(dialog);
  dialog.hwndOwner = window;
  dialog.lpstrFilter = L"PNG image\0*.png\0All files\0*.*\0";
  dialog.lpstrFile = path;
  dialog.nMaxFile = MAX_PATH;
  dialog.lpstrDefExt = L"png";
  dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
  if (!GetSaveFileNameW(&dialog)) return;
  std::string error;
  if (!writePng(path, g_app.surface, &error)) {
    MessageBoxA(window, error.empty() ? "could not save the image" : error.c_str(), "paintbox", MB_ICONERROR);
    return;
  }
  MessageBoxW(window, (L"Saved " + std::wstring(path)).c_str(), L"paintbox", MB_ICONINFORMATION);
}

void handleAction(HWND window, int action) {
  if (action >= kTool && action < kTool + 7) {
    g_app.tool = static_cast<Tool>(action - kTool);
  } else if (action >= kPaletteAction && action < kPaletteAction + 16) {
    g_app.color = kPalette[action - kPaletteAction];
  } else if (action == kUndo) {
    if (g_app.history.undo(g_app.surface)) g_app.dirty = true;
  } else if (action == kRedo) {
    if (g_app.history.redo(g_app.surface)) g_app.dirty = true;
  } else if (action == kClear) {
    beginStroke();
    g_app.surface.clear();
    commitStroke();
    g_app.dirty = true;
  } else if (action == kSave) {
    savePngDialog(window);
  } else if (action == kSmaller) {
    g_app.radius = std::max(0.5f, g_app.radius - 1.0f);
  } else if (action == kLarger) {
    g_app.radius = std::min(40.0f, g_app.radius + 1.0f);
  }
  updateTitle();
  InvalidateRect(window, nullptr, FALSE);
}

void previewShape(HDC dc) {
  const Point a = toScreen(g_app.from);
  const Point b = toScreen(g_app.last);
  HPEN pen = CreatePen(PS_DOT, 1, RGB(255, 255, 255));
  HGDIOBJ oldPen = SelectObject(dc, pen);
  HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
  if (g_app.tool == Tool::Line) {
    MoveToEx(dc, static_cast<int>(a.x), static_cast<int>(a.y), nullptr);
    LineTo(dc, static_cast<int>(b.x), static_cast<int>(b.y));
  } else if (g_app.tool == Tool::Rect) {
    Rectangle(dc, static_cast<int>(std::min(a.x, b.x)), static_cast<int>(std::min(a.y, b.y)),
              static_cast<int>(std::max(a.x, b.x)), static_cast<int>(std::max(a.y, b.y)));
  } else {
    Ellipse(dc, static_cast<int>(std::min(a.x, b.x)), static_cast<int>(std::min(a.y, b.y)),
            static_cast<int>(std::max(a.x, b.x)), static_cast<int>(std::max(a.y, b.y)));
  }
  SelectObject(dc, oldBrush);
  SelectObject(dc, oldPen);
  DeleteObject(pen);
}

void paintWindow(HWND window) {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(window, &ps);
  RECT client{};
  GetClientRect(window, &client);
  fillRect(dc, client, kBg);
  fillRect(dc, RECT{0, kContentTop, client.right, kContentTop + kToolbarHeight}, kPanel);
  fillRect(dc, RECT{0, kContentTop + kToolbarHeight - 1, client.right, kContentTop + kToolbarHeight}, kBorder);

  for (const Hit& hit : g_hits) {
    const bool active = (hit.action >= kTool && hit.action == kTool + static_cast<int>(g_app.tool));
    if (hit.action >= kTool && hit.action < kTool + 7) {
      fillRect(dc, hit.rect, active ? kAccent : kPanelHi);
      drawLabel(dc, hit.rect, kToolNames[hit.action - kTool], active ? RGB(27, 16, 32) : kText);
    } else if (hit.action >= kPaletteAction && hit.action < kPaletteAction + 16) {
      const Color color = kPalette[hit.action - kPaletteAction];
      const bool selected = color.r == g_app.color.r && color.g == g_app.color.g && color.b == g_app.color.b;
      fillRect(dc, hit.rect, toColorRef(color));
      frameRect(dc, hit.rect, selected ? kAccent : kBorder);
      if (selected) {
        RECT inner{hit.rect.left + 1, hit.rect.top + 1, hit.rect.right - 1, hit.rect.bottom - 1};
        frameRect(dc, inner, RGB(255, 255, 255));
      }
    } else if (hit.action == kSmaller || hit.action == kLarger) {
      fillRect(dc, hit.rect, kPanelHi);
      drawLabel(dc, hit.rect, hit.action == kSmaller ? L"−" : L"+", kText);
    } else {
      const wchar_t* label = L"";
      bool enabled = true;
      switch (hit.action) {
        case kUndo: label = L"Undo"; enabled = g_app.history.canUndo(); break;
        case kRedo: label = L"Redo"; enabled = g_app.history.canRedo(); break;
        case kClear: label = L"Clear"; break;
        case kSave: label = L"Save PNG"; break;
        default: break;
      }
      fillRect(dc, hit.rect, hit.action == kSave ? kAccent : kPanelHi);
      drawLabel(dc, hit.rect, label, enabled ? (hit.action == kSave ? RGB(27, 16, 32) : kText) : kMuted);
    }
  }

  if (g_app.dirty) rebuildDisplay();

  SetStretchBltMode(dc, COLORONCOLOR);
  StretchDIBits(dc, g_app.originX, g_app.originY, kCanvasWidth * g_app.scale, kCanvasHeight * g_app.scale, 0, 0,
                kCanvasWidth, kCanvasHeight, g_app.display.data(), &g_app.bmi, DIB_RGB_COLORS, SRCCOPY);
  frameRect(dc, RECT{g_app.originX - 1, g_app.originY - 1, g_app.originX + kCanvasWidth * g_app.scale + 1,
                     g_app.originY + kCanvasHeight * g_app.scale + 1},
            kBorder);

  if (g_app.drawing && isShapeTool(g_app.tool)) previewShape(dc);

  chrome::State state;
  state.hover = g_app.chromeHover;
  state.active = GetForegroundWindow() == window;
  state.maximized = IsZoomed(window) != 0;
  chrome::paint(dc, client.right, g_style, g_subtitle, L"", state);

  EndPaint(window, &ps);
}

void onMouseDown(HWND window, int x, int y) {
  SetFocus(window);
  if (y < kContentTop) {
    RECT client{};
    GetClientRect(window, &client);
    const chrome::Part over = chrome::hitTestButtons(client.right, POINT{x, y});
    if (over != chrome::Part::None) chrome::pressButton(window, over);
    return;
  }
  const POINT point{x, y};
  for (const Hit& hit : g_hits) {
    if (PtInRect(&hit.rect, point)) {
      handleAction(window, hit.action);
      return;
    }
  }

  const Point canvasPoint = toCanvas(x, y);
  if (canvasPoint.x < 0 || canvasPoint.y < 0 || canvasPoint.x >= kCanvasWidth || canvasPoint.y >= kCanvasHeight) return;

  if (g_app.tool == Tool::Pick) {
    const Color sampled = g_app.surface.pixel(static_cast<int>(canvasPoint.x), static_cast<int>(canvasPoint.y));
    if (sampled.a > 0) g_app.color = Color{sampled.r, sampled.g, sampled.b, 255};
    updateTitle();
    InvalidateRect(window, nullptr, FALSE);
    return;
  }

  beginStroke();
  g_app.drawing = true;
  g_app.from = canvasPoint;
  g_app.last = canvasPoint;

  if (g_app.tool == Tool::Fill) {
    floodFill(g_app.surface, static_cast<int>(canvasPoint.x), static_cast<int>(canvasPoint.y), g_app.color, 0);
    g_app.dirty = true;
    commitStroke();
    g_app.drawing = false;
    InvalidateRect(window, nullptr, FALSE);
    return;
  }

  if (g_app.tool == Tool::Brush || g_app.tool == Tool::Eraser) {
    stampDot(g_app.surface, canvasPoint.x, canvasPoint.y, g_app.radius,
             g_app.tool == Tool::Eraser ? nullptr : &g_app.color);
    g_app.dirty = true;
  }
  SetCapture(window);
  updateTitle();
  InvalidateRect(window, nullptr, FALSE);
}

void onMouseMove(HWND window, int x, int y) {
  if (!g_app.drawing) {
    RECT client{};
    GetClientRect(window, &client);
    const chrome::Part over = y < kContentTop ? chrome::hitTestButtons(client.right, POINT{x, y}) : chrome::Part::None;
    if (over != g_app.chromeHover) {
      g_app.chromeHover = over;
      InvalidateRect(window, nullptr, FALSE);
    }
    TRACKMOUSEEVENT track{};
    track.cbSize = sizeof(track);
    track.dwFlags = TME_LEAVE;
    track.hwndTrack = window;
    TrackMouseEvent(&track);
  }
  const Point canvasPoint = toCanvas(x, y);
  g_app.hoverX = static_cast<int>(canvasPoint.x);
  g_app.hoverY = static_cast<int>(canvasPoint.y);

  if (g_app.drawing) {
    if (g_app.tool == Tool::Brush || g_app.tool == Tool::Eraser) {
      stampLine(g_app.surface, g_app.from.x, g_app.from.y, canvasPoint.x, canvasPoint.y, g_app.radius,
                g_app.tool == Tool::Eraser ? nullptr : &g_app.color);
      g_app.from = canvasPoint;
      g_app.dirty = true;
    } else {
      g_app.last = canvasPoint;
    }
    updateTitle();
    InvalidateRect(window, nullptr, FALSE);
    return;
  }
  updateTitle();
}

void onMouseUp(HWND window, int x, int y) {
  if (!g_app.drawing) return;
  const Point canvasPoint = toCanvas(x, y);
  g_app.drawing = false;
  ReleaseCapture();
  if (isShapeTool(g_app.tool)) {
    drawShape(g_app.surface, g_app.tool == Tool::Line ? Shape::Line
                                    : g_app.tool == Tool::Rect ? Shape::Rect
                                                               : Shape::Ellipse,
              g_app.from, canvasPoint, g_app.radius, g_app.color);
    g_app.dirty = true;
  }
  commitStroke();
  InvalidateRect(window, nullptr, FALSE);
}

void onKeyDown(HWND window, WPARAM key) {
  const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

  if (control && (key == 'Z' || key == 'z')) {
    handleAction(window, shift ? kRedo : kUndo);
    return;
  }
  if (control && (key == 'Y' || key == 'y')) {
    handleAction(window, kRedo);
    return;
  }
  if (control && (key == 'S' || key == 's')) {
    handleAction(window, kSave);
    return;
  }
  if (key == VK_ESCAPE && g_app.drawing) {
    if (g_app.hasPending) g_app.surface = g_app.pending.clone();
    g_app.drawing = false;
    g_app.hasPending = false;
    g_app.dirty = true;
    ReleaseCapture();
    InvalidateRect(window, nullptr, FALSE);
    return;
  }
  if (key == VK_OEM_4) {  // [
    handleAction(window, kSmaller);
    return;
  }
  if (key == VK_OEM_6) {  // ]
    handleAction(window, kLarger);
    return;
  }
  const int index = key == 'B' ? 0 : key == 'E' ? 1 : key == 'L' ? 2 : key == 'R' ? 3 : key == 'O' ? 4
                        : key == 'F' ? 5
                                     : key == 'I' ? 6
                                                  : -1;
  if (index >= 0 && !control) handleAction(window, kTool + index);
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
  LRESULT chromeResult = 0;
  if (chrome::handleMessage(window, message, wParam, lParam, &chromeResult)) return chromeResult;

  switch (message) {
    case WM_CREATE:
      return 0;
    case WM_ACTIVATE:
      InvalidateRect(window, nullptr, FALSE);
      return 0;
    case WM_MOUSELEAVE:
      if (g_app.chromeHover != chrome::Part::None) {
        g_app.chromeHover = chrome::Part::None;
        InvalidateRect(window, nullptr, FALSE);
      }
      return 0;
    case WM_SIZE:
      layout(LOWORD(lParam), HIWORD(lParam));
      InvalidateRect(window, nullptr, FALSE);
      return 0;
    case WM_PAINT:
      paintWindow(window);
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_LBUTTONDOWN:
      onMouseDown(window, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_MOUSEMOVE:
      onMouseMove(window, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_LBUTTONUP:
      onMouseUp(window, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_KEYDOWN:
      onKeyDown(window, wParam);
      return 0;
    case WM_TIMER:
      if (wParam == kSmokeTimer) {
        KillTimer(window, kSmokeTimer);
        DestroyWindow(window);
      }
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      return DefWindowProcW(window, message, wParam, lParam);
  }
}

int runWindow(bool smoke) {
  HINSTANCE instance = GetModuleHandleW(nullptr);
  WNDCLASSW windowClass{};
  windowClass.lpfnWndProc = windowProc;
  windowClass.hInstance = instance;
  windowClass.lpszClassName = L"PaintboxWindow";
  windowClass.hCursor = LoadCursorW(nullptr, IDC_CROSS);
  windowClass.hbrBackground = nullptr;
  RegisterClassW(&windowClass);

  // The window has no non-client area, so this is the client size.
  g_window = CreateWindowExW(0, windowClass.lpszClassName, L"paintbox", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                             CW_USEDEFAULT, kWindowWidth, kWindowHeight, nullptr, nullptr, instance, nullptr);
  if (!g_window) return 1;
  chrome::applyFrame(g_window, g_style);

  ShowWindow(g_window, SW_SHOW);
  UpdateWindow(g_window);
  updateTitle();
  if (smoke) SetTimer(g_window, kSmokeTimer, 1400, nullptr);

  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  return 0;
}

// A small painting, so the render mode exercises the real drawing code and
// produces something you can look at.
bool renderDemo(const std::wstring& path) {
  const int width = 960;
  const int height = 600;
  Surface canvas(width, height);

  // A flat sky on purpose: the fill below runs with a small tolerance, and a
  // gradient would (correctly) stop it where the colour drifts.
  canvas.fill(Color{20, 25, 43, 255});

  // Sun, drawn as growing discs so the brush code does the work.
  const Color sun{255, 168, 92, 255};
  for (float r = 4; r < 64; r += 3) stampDot(canvas, 690.0f, 150.0f, r, &sun, 0.16f);

  // Foreground shape first, so the hills can cross in front of it. An outlined
  // ellipse, flood filled, is the same sequence the app uses.
  drawShape(canvas, Shape::Ellipse, Point{120, 250}, Point{420, 470}, 3.0f, Color{255, 255, 255, 255});
  floodFill(canvas, 270, 360, Color{255, 92, 122, 255}, 4);

  // Hills.
  const Color hill{32, 78, 66, 255};
  const Color hillDark{20, 52, 46, 255};
  for (int pass = 0; pass < 2; pass++) {
    const Color ink = pass == 0 ? hill : hillDark;
    float previousX = -20;
    float previousY = pass == 0 ? 430.0f : 470.0f;
    for (float x = 0; x <= width + 20; x += 20) {
      const float wave = std::sin(x / 150.0f + pass) * 26 + std::sin(x / 47.0f) * 8;
      const float y = (pass == 0 ? 430.0f : 470.0f) + wave;
      stampLine(canvas, previousX, previousY, x, y, 16.0f, &ink);
      previousX = x;
      previousY = y;
    }
  }

  // A frame in the sky, then brush strokes for texture.
  drawShape(canvas, Shape::Rect, Point{60, 60}, Point{240, 180}, 2.0f, Color{255, 214, 77, 255});

  // A couple of brush strokes for texture.
  const Color accent{107, 140, 255, 255};
  stampLine(canvas, 80, 520, 880, 560, 6.0f, &accent);
  stampLine(canvas, 80, 540, 880, 505, 2.0f, &accent, 0.5f);

  std::string error;
  if (!writePng(path, canvas, &error)) {
    if (!error.empty()) MessageBoxA(nullptr, error.c_str(), "paintbox", MB_ICONERROR);
    return false;
  }
  return true;
}

void showHelp() {
  MessageBoxW(nullptr,
              L"paintbox — draw, then save a PNG.\n\n"
              L"Tools: B brush, E eraser, L line, R rect, O oval, F fill, I pick.\n"
              L"[ and ] change the brush size. Ctrl+Z undoes, Ctrl+Shift+Z redoes,\n"
              L"Ctrl+S saves, Esc cancels the shape you are dragging.\n\n"
              L"paintbox.exe --render out.png     draw a demo painting\n"
              L"paintbox.exe --render-chrome bar.png   just the title bar\n"
              L"paintbox.exe --selftest --report r.json\n"
              L"paintbox.exe --smoke              open a window and quit",
              L"paintbox", MB_ICONINFORMATION);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  bool selftest = false;
  bool smoke = false;
  bool help = false;
  std::wstring reportPath;
  std::wstring renderPath;
  std::wstring chromePath;

  if (argv) {
    for (int i = 1; i < argc; i++) {
      const std::wstring arg = argv[i];
      if (arg == L"--selftest") {
        selftest = true;
      } else if (arg == L"--smoke") {
        smoke = true;
      } else if (arg == L"--help" || arg == L"-h") {
        help = true;
      } else if (arg == L"--report" && i + 1 < argc) {
        reportPath = argv[++i];
      } else if (arg == L"--render" && i + 1 < argc) {
        renderPath = argv[++i];
      } else if (arg == L"--render-chrome" && i + 1 < argc) {
        chromePath = argv[++i];
      }
    }
    LocalFree(argv);
  }

  if (!chromePath.empty()) {
    Surface bar;
    chrome::renderToSurface(bar, 1100, g_style, L"Brush · size 12 · 1200 × 800 canvas", L"");
    std::string error;
    return writePng(chromePath, bar, &error) ? 0 : 1;
  }

  if (!renderPath.empty()) return renderDemo(renderPath) ? 0 : 1;

  if (selftest) {
    if (reportPath.empty()) reportPath = L"paintbox-selftest.json";
    return runSelfTest(reportPath);
  }

  if (help) {
    showHelp();
    return 0;
  }

  return runWindow(smoke);
}
