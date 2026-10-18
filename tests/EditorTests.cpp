// GPL-2.0-or-later. Native editor routing and render isolation checks.
#include "Editor.h"
#include <iostream>
#include <stdexcept>
#include <vector>

void check(bool value, const char *message) {
  if (!value) throw std::runtime_error(message);
}
std::vector<uint32_t> capture(HWND window, int width, int height) {
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  HDC dc = CreateCompatibleDC(nullptr);
  void *data{};
  auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &data, nullptr, 0);
  check(dc && bitmap && data, "Capture allocation failed");
  auto old = SelectObject(dc, bitmap);
  SendMessageW(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT);
  GdiFlush();
  auto pixels = static_cast<uint32_t *>(data);
  std::vector<uint32_t> result(pixels, pixels + width * height);
  SelectObject(dc, old);
  DeleteObject(bitmap);
  DeleteDC(dc);
  return result;
}
int main() {
  try {
    auto parent = CreateWindowW(L"STATIC", L"Xsynth editor test", WS_OVERLAPPED,
                                0, 0, 1200, 1300, nullptr, nullptr, nullptr, nullptr);
    check(parent != nullptr, "Test parent creation failed");
    xs::State state = xs::defaults();
    const auto original = state;
    int gestures = 0, edits = 0;
    xs::Editor a(nullptr), b(nullptr);
    for (auto *editor : {&a, &b}) {
      editor->read = [&] { return state; };
      editor->begin = editor->end = [&](int) { ++gestures; };
      editor->change = [&](int id, double value) { ++edits; state[id] = value; };
    }
    auto first = a.open(parent), second = b.open(parent);
    check(first && second, "Editor creation failed");
    for (int percent : {100, 125, 150, 200}) {
      const double scale = percent / 100.;
      const int width = 500 * percent / 100, height = 573 * percent / 100;
      a.resize(width, height);
      b.resize(width, height);
      auto point = [&](int x, int y) { return MAKELPARAM(int(x * scale), int(y * scale)); };
      auto click = [&](int x, int y) {
        SendMessageW(first, WM_LBUTTONDOWN, MK_LBUTTON, point(x, y));
        SendMessageW(first, WM_LBUTTONUP, 0, point(x, y));
      };
      const auto closed = capture(first, width, height);
      check(closed == capture(second, width, height), "Instances initially differ");
      click(60, 24);
      const auto opened = capture(first, width, height);
      check(opened != closed, "Logo did not open credits");
      check(closed == capture(second, width, height), "Credits leaked to another instance");
      for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
          if (x < int(std::round(32 * scale)) || x >= int(std::round(468 * scale)) ||
              y < int(std::round(100 * scale)) || y >= int(std::round(516 * scale)))
            check(closed[y * width + x] == opened[y * width + x], "Overlay changed exterior pixels");
      SendMessageW(first,WM_RBUTTONUP,0,point(50,190)); // About owns right-clicks over controls.
      SendMessageW(first, WM_MOUSEMOVE, MK_LBUTTON, point(50, 190));
      POINT wheel{int(50 * scale), int(190 * scale)};
      ClientToScreen(first, &wheel);
      SendMessageW(first, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(wheel.x, wheel.y));
      check(capture(first, width, height) == opened, "Panel interaction changed render");
      check(gestures == 0 && edits == 0 && state == original, "Credits edited a synth parameter");
      click(60, 24);
      check(capture(first, width, height) == closed, "Logo did not restore main GUI exactly");
      click(60, 24);
      click(440, 120);
      check(capture(first, width, height) == closed, "Panel click failed to dismiss");
      click(60, 24);
      click(50, 95); // Outside the panel, over the oscillator pitch knob.
      check(capture(first, width, height) == closed, "Outside click failed to dismiss");
      check(gestures == 0 && edits == 0 && state == original, "Dismissal clicked through");
      std::cout << "PASS: credits render, isolation and input routing at " << percent << "%\n";
    }
    SendMessageW(first, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(120, 48));
    SendMessageW(first, WM_LBUTTONUP, 0, MAKELPARAM(120, 48));
    a.resize(625, 716);
    b.resize(625, 716);
    check(capture(first, 625, 716) != capture(second, 625, 716), "Resize lost open panel");
    a.close();
    first = a.open(parent, 625, 716);
    check(capture(first, 625, 716) == capture(second, 625, 716), "Credits persisted across editor close");
    SendMessageW(first, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(62, 119));
    SendMessageW(first, WM_LBUTTONUP, 0, MAKELPARAM(62, 119));
    check(gestures == 2, "Normal knob interaction failed after dismissing credits");
    a.close(); b.close();
    DestroyWindow(parent);
    std::cout << "PASS: resize/reopen and normal knob input; no browser launched\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
