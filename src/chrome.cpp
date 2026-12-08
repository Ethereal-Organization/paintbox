#include "chrome.hpp"

#include <windowsx.h>

#include <dwmapi.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>

#include "canvas.hpp"

namespace chrome {
namespace {

constexpr int kButtonWidth = 46;
constexpr int kGrip = 7;  // resize border, in client pixels

// Documented attribute ids that the SDK headers of some toolchains lack.
constexpr DWORD kImmersiveDarkMode = 20;
constexpr DWORD kCornerPreference = 33;
constexpr DWORD kBorderColor = 34;
constexpr int kCornerRound = 2;

RECT buttonRect(int clientWidth, Part part) {
  const int index = part == Part::Close ? 0 : part == Part::Maximize ? 1 : 2;
  const int right = clientWidth - index * kButtonWidth - kButtonWidth;
  return RECT{right, 0, right + kButtonWidth, kBarHeight};
}

void fill(HDC dc, const RECT& rect, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  FillRect(dc, &rect, brush);
  DeleteObject(brush);
}

void stroke(HDC dc, int x0, int y0, int x1, int y1, COLORREF color, int width = 1) {
  HPEN pen = CreatePen(PS_SOLID, width, color);
  HGDIOBJ old = SelectObject(dc, pen);
  MoveToEx(dc, x0, y0, nullptr);
  LineTo(dc, x1, y1);
  SelectObject(dc, old);
  DeleteObject(pen);
}

HFONT makeFont(int size, bool bold) {
  return CreateFontW(-size, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

int textWidth(HDC dc, const std::wstring& text) {
  SIZE extent{};
  GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &extent);
  return extent.cx;
}

// Window glyphs drawn with a 1 px pen: 10-11 px, centred in the button.
void glyph(HDC dc, Part part, const RECT& rect, COLORREF color, bool maximized) {
  const int cx = (rect.left + rect.right) / 2;
  const int cy = (rect.top + rect.bottom) / 2;
  if (part == Part::Minimize) {
    stroke(dc, cx - 5, cy + 4, cx + 5, cy + 4, color);
  } else if (part == Part::Maximize) {
    if (maximized) {
      stroke(dc, cx - 5, cy - 3, cx + 3, cy - 3, color);
      stroke(dc, cx + 3, cy - 3, cx + 3, cy + 5, color);
      stroke(dc, cx - 5, cy - 3, cx - 5, cy + 5, color);
      stroke(dc, cx - 5, cy + 5, cx + 3, cy + 5, color);
      stroke(dc, cx - 1, cy - 5, cx + 5, cy - 5, color);
      stroke(dc, cx + 5, cy - 5, cx + 5, cy + 1, color);
      stroke(dc, cx - 1, cy - 5, cx - 1, cy - 1, color);
    } else {
      stroke(dc, cx - 5, cy - 5, cx + 5, cy - 5, color);
      stroke(dc, cx + 5, cy - 5, cx + 5, cy + 5, color);
      stroke(dc, cx + 5, cy + 5, cx - 5, cy + 5, color);
      stroke(dc, cx - 5, cy + 5, cx - 5, cy - 5, color);
    }
  } else if (part == Part::Close) {
    stroke(dc, cx - 4, cy - 4, cx + 4, cy + 4, color);
    stroke(dc, cx + 4, cy - 4, cx - 4, cy + 4, color);
  }
}

}  // namespace

Part hitTestButtons(int clientWidth, POINT point) {
  for (Part part : {Part::Close, Part::Maximize, Part::Minimize}) {
    const RECT rect = buttonRect(clientWidth, part);
    if (PtInRect(&rect, point)) return part;
  }
  return Part::None;
}

void paint(HDC dc, int clientWidth, const Style& style, const std::wstring& title, const std::wstring& subtitle,
           const State& state) {
  fill(dc, RECT{0, 0, clientWidth, kBarHeight}, style.bar);
  fill(dc, RECT{0, kBarHeight - 1, clientWidth, kBarHeight}, style.border);

  SetBkMode(dc, TRANSPARENT);
  HFONT bold = makeFont(14, true);
  HFONT normal = makeFont(14, false);
  HGDIOBJ oldFont = SelectObject(dc, bold);
  const int baseline = (kBarHeight - 14) / 2 - 2;

  SetTextColor(dc, state.active ? style.text : style.muted);
  TextOutW(dc, 16, baseline, style.name, static_cast<int>(wcslen(style.name)));
  const int nameWidth = textWidth(dc, style.name);

  SelectObject(dc, normal);
  SetTextColor(dc, style.muted);
  const std::wstring rest = title.empty() ? subtitle : (subtitle.empty() ? title : title + L"   " + subtitle);
  if (!rest.empty()) TextOutW(dc, 16 + nameWidth + 12, baseline, rest.c_str(), static_cast<int>(rest.size()));

  SelectObject(dc, oldFont);
  DeleteObject(bold);
  DeleteObject(normal);

  for (Part part : {Part::Minimize, Part::Maximize, Part::Close}) {
    const RECT rect = buttonRect(clientWidth, part);
    const bool hot = state.hover == part;
    if (hot) fill(dc, rect, part == Part::Close ? style.closeHover : style.hover);
    const COLORREF ink = part == Part::Close && hot ? RGB(255, 255, 255) : (state.active ? style.text : style.muted);
    glyph(dc, part, rect, ink, state.maximized);
  }
}

bool handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT* result) {
  switch (message) {
    case WM_NCCALCSIZE:
      if (!wParam) return false;
      // The whole window becomes client area; when maximised, trim to the work
      // area so the bar does not slide under the screen edge.
      if (IsZoomed(window)) {
        auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info)) params->rgrc[0] = info.rcWork;
      }
      if (result) *result = 0;
      return true;

    case WM_NCACTIVATE:
      if (result) *result = TRUE;  // no system caption to repaint; the app redraws
      return true;

    case WM_NCPAINT:
      if (result) *result = 0;
      return true;

    case WM_GETMINMAXINFO: {
      auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
      info->ptMinTrackSize.x = 720;
      info->ptMinTrackSize.y = 520;
      if (result) *result = 0;
      return true;
    }

    case WM_NCHITTEST: {
      POINT screen{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      POINT client = screen;
      ScreenToClient(window, &client);
      RECT clientRect{};
      GetClientRect(window, &clientRect);

      if (!IsZoomed(window)) {
        const bool left = client.x < kGrip;
        const bool right = client.x >= clientRect.right - kGrip;
        const bool top = client.y < kGrip;
        const bool bottom = client.y >= clientRect.bottom - kGrip;
        const LRESULT hit = top && left      ? HTTOPLEFT
                            : top && right   ? HTTOPRIGHT
                            : bottom && left ? HTBOTTOMLEFT
                            : bottom && right ? HTBOTTOMRIGHT
                            : top            ? HTTOP
                            : bottom         ? HTBOTTOM
                            : left           ? HTLEFT
                            : right          ? HTRIGHT
                                             : 0;
        if (hit) {
          if (result) *result = hit;
          return true;
        }
      }

      if (client.y < kBarHeight) {
        const Part over = hitTestButtons(clientRect.right, client);
        if (result) *result = over == Part::None ? HTCAPTION : HTCLIENT;
        return true;
      }
      return false;
    }

    default:
      return false;
  }
}

void pressButton(HWND window, Part part) {
  switch (part) {
    case Part::Minimize:
      ShowWindow(window, SW_MINIMIZE);
      break;
    case Part::Maximize:
      ShowWindow(window, IsZoomed(window) ? SW_RESTORE : SW_MAXIMIZE);
      break;
    case Part::Close:
      PostMessageW(window, WM_CLOSE, 0, 0);
      break;
    case Part::None:
      break;
  }
}

void applyFrame(HWND window, const Style& style) {
  const BOOL dark = TRUE;
  DwmSetWindowAttribute(window, kImmersiveDarkMode, &dark, sizeof(dark));
  const int corner = kCornerRound;
  DwmSetWindowAttribute(window, kCornerPreference, &corner, sizeof(corner));
  COLORREF border = style.border;
  DwmSetWindowAttribute(window, kBorderColor, &border, sizeof(border));
  SetWindowPos(window, nullptr, 0, 0, 0, 0,
               SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
}

void renderToSurface(Surface& out, int width, const Style& style, const std::wstring& title,
                     const std::wstring& subtitle) {
  out.resize(std::max(120, width), kBarHeight);

  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = out.width();
  info.bmiHeader.biHeight = -out.height();  // top-down
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;

  void* bits = nullptr;
  HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!bitmap) return;
  HDC dc = CreateCompatibleDC(nullptr);
  HGDIOBJ old = SelectObject(dc, bitmap);

  State state;
  state.active = true;
  state.maximized = false;
  paint(dc, out.width(), style, title, subtitle, state);

  GdiFlush();
  const uint32_t* pixels = static_cast<const uint32_t*>(bits);
  uint8_t* bytes = out.data();
  const size_t count = static_cast<size_t>(out.width()) * out.height();
  for (size_t i = 0; i < count; i++) {
    const uint32_t pixel = pixels[i];
    bytes[i * 4 + 0] = static_cast<uint8_t>((pixel >> 16) & 0xff);
    bytes[i * 4 + 1] = static_cast<uint8_t>((pixel >> 8) & 0xff);
    bytes[i * 4 + 2] = static_cast<uint8_t>(pixel & 0xff);
    bytes[i * 4 + 3] = 255;
  }

  SelectObject(dc, old);
  DeleteDC(dc);
  DeleteObject(bitmap);
}

}  // namespace chrome
