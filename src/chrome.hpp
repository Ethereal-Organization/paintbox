// A slim custom title bar, so the apps do not wear the stock Windows frame.
//
// The window keeps WS_OVERLAPPEDWINDOW but its non-client area is removed in
// WM_NCCALCSIZE; the top chrome::kBarHeight pixels of the client are ours to
// draw. Dragging, double-click-to-maximise, the resize edges and snapping still
// come from Windows through WM_NCHITTEST, so nothing about window management is
// reimplemented — only the pixels the user looks at.
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>

class Surface;

namespace chrome {

// Height of the drawn bar, in pixels, at the top of the client area.
constexpr int kBarHeight = 36;

struct Style {
  COLORREF bar = RGB(22, 25, 36);
  COLORREF border = RGB(46, 53, 71);
  COLORREF text = RGB(232, 236, 246);
  COLORREF muted = RGB(126, 136, 158);
  COLORREF hover = RGB(40, 46, 62);
  COLORREF closeHover = RGB(196, 58, 62);
  const wchar_t* name = L"app";
};

enum class Part { None, Minimize, Maximize, Close };

struct State {
  Part hover = Part::None;
  bool active = true;
  bool maximized = false;
};

// Handles WM_NCCALCSIZE, WM_NCHITTEST, WM_NCACTIVATE, WM_NCPAINT and
// WM_GETMINMAXINFO. Call it first in the window procedure; when it returns true
// the message is done and *result is the value to return.
bool handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT* result);

// Which button sits under this client-area point, if any.
Part hitTestButtons(int clientWidth, POINT point);

// Draws the bar into the top kBarHeight pixels of the client area.
void paint(HDC dc, int clientWidth, const Style& style, const std::wstring& title, const std::wstring& subtitle,
           const State& state);

// Minimises, maximises/restores or closes; ignore Part::None.
void pressButton(HWND window, Part part);

// Dark frame, rounded corners and a matching border, then SWP_FRAMECHANGED so
// WM_NCCALCSIZE runs against the new window.
void applyFrame(HWND window, const Style& style);

// Headless rendering of the bar into a Surface, so --render-chrome can produce a
// PNG of it and CI (or a human) can see the chrome without a window.
void renderToSurface(Surface& out, int width, const Style& style, const std::wstring& title,
                     const std::wstring& subtitle);

}  // namespace chrome
