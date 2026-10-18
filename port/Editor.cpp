// GPL-2.0-or-later. Deterministic rendered controls; no image-generation
// assets.
#include "Editor.h"
#include "Version.h"
#include "TitleBitmap.h"
#include "Selectors.h"
#include <commdlg.h>
#include <cstdio>
#include <fstream>
#include <objidl.h>
#include <gdiplus.h>
#include <string>
#include <windowsx.h>
#include <shellapi.h>
namespace xs {
namespace {
HINSTANCE module() {
  HMODULE h{};
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&module), &h);
  return h;
}
struct Button {
  int x, y, id;
  const char *label;
};
constexpr Button buttons[] = {{40, 480, 27, "oscillator sync"},
                              {440, 170, 28, "12-24 db/oct"},
                              {240, 480, -1, "LOAD PATCH"},
                              {340, 480, -2, "SAVE PATCH"},
                              {440, 370, 29, "POWER"}};
struct Panel {
  int x, y, w, h;
  const char *label;
};
constexpr Panel panels[] = {{0, 0, 100, 240, "VCO1"},           {0, 240, 100, 285, "VCO2"},
                            {100, 0, 100, 310, "LFO"},          {100, 310, 100, 100, "MIXER"},
                            {100, 410, 100, 115, "PORTAMENTO"}, {200, 0, 100, 450, "EG1 (VCA)"},
                            {300, 0, 100, 450, "EG2"},          {400, 0, 100, 240, "VCF"},
                            {400, 240, 100, 210, "VOLUME"},     {200, 450, 300, 75, ""}};
using Color = theme::Color;
Color mix(Color a, Color b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
std::vector<Color> ramp(Color a, Color b, int steps) {
  std::vector<Color> colors;
  for (int i = 0; i < steps; ++i) {
    auto c = mix(a, b, double(i) / (steps - 1));
    colors.push_back({std::round(c.r), std::round(c.g), std::round(c.b)});
  }
  return colors;
}
} // namespace
struct Editor::Impl {
  Editor *owner;
  HWND window{};
  HDC dc{};
  HBITMAP image{}, old{};
  uint32_t *pixels{};
  int width = 500, height = 573;
  double scale = 1;
  ULONG_PTR gdiplus{};
  int drag = -100, startY = 0;
  int pressedAction = 0;
  double startValue = 0;
  State last{};
  HFONT font{}, header{}, linkFont{};
  std::vector<uint32_t> background;
  bool dithering = true;
  bool aboutOpen = false;
  theme::Id themeId=theme::Id::Steel;
  std::wstring preferenceKey;
  bool themeOverride=false,modalActive=false,swallowLeftRelease=false,dragMoved=false,suppressDismissDouble=false;
  int pendingMenu=-1,pendingAction=0;
  const theme::Style &style() const {return theme::style(themeId);}
  static COLORREF ref(uint32_t rgb){return RGB((rgb>>16)&255,(rgb>>8)&255,rgb&255);}
  COLORREF ink(COLORREF c) const {return ref(theme::rgb((uint32_t(GetRValue(c))<<16)|(uint32_t(GetGValue(c))<<8)|GetBValue(c),themeId));}
  Color tone(Color c) const {return theme::colour(c,themeId);}
  void changeTheme(theme::Id id,bool persist){
    if(!theme::valid(unsigned(id)))return;
    themeId=id;background.clear();if(window)InvalidateRect(window,nullptr,FALSE);
    if(persist&&!preferenceKey.empty()&&!theme::save(preferenceKey.c_str(),id))
      MessageBoxW(window,L"The theme changed for this session, but Windows could not save the preference.",L"Xsynth",MB_OK|MB_ICONINFORMATION);
  }
  void finishPointer(){
    if(drag>=0){int id=drag;drag=-100;owner->end(id);}
    pendingMenu=-1;pendingAction=0;pressedAction=0;
    if(GetCapture()==window)ReleaseCapture();
  }
  struct PopupScope {
    Impl&ui;bool prior;
    explicit PopupScope(Impl&v):ui(v),prior(v.modalActive){ui.modalActive=true;ui.finishPointer();}
    ~PopupScope(){ui.finishPointer();if(ui.window&&IsWindow(ui.window)){MSG tail{};
      while(PeekMessageW(&tail,ui.window,WM_LBUTTONDOWN,WM_LBUTTONDBLCLK,PM_REMOVE)){}
      while(PeekMessageW(&tail,ui.window,WM_RBUTTONDOWN,WM_RBUTTONDBLCLK,PM_REMOVE)){}
    }ui.modalActive=prior;if(!prior&&ui.window&&(GetAsyncKeyState(VK_LBUTTON)&0x8000)){ui.swallowLeftRelease=true;SetCapture(ui.window);}}
  };
  static constexpr wchar_t AboutUrl[] = L"https://phaos.neocities.org/";
  static constexpr wchar_t AboutEmail[] = L"phaos2000@pm.me";
  static constexpr wchar_t AboutMailto[] = L"mailto:phaos2000@pm.me";
  explicit Impl(Editor *e,const wchar_t *key) : owner(e),themeId(theme::load(key)),preferenceKey(key?key:L"") {
    Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&gdiplus, &input, nullptr);
  }
  ~Impl() {
    release();
    Gdiplus::GdiplusShutdown(gdiplus);
  }
  void release() {
    if (dc) {
      SelectObject(dc, old);
      DeleteObject(image);
      DeleteDC(dc);
      dc = nullptr;
    }
    if (font)
      DeleteObject(font);
    if (header)
      DeleteObject(header);
    if (linkFont)DeleteObject(linkFont);
    font = header = linkFont = nullptr;
  }
  int z(double n) const { return int(std::round(n * scale)); }
  void prepare() {
    release();
    background.clear();
    scale = width / 500.;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    dc = CreateCompatibleDC(nullptr);
    image =
        CreateDIBSection(dc, &info, DIB_RGB_COLORS, reinterpret_cast<void **>(&pixels), nullptr, 0);
    old = HBITMAP(SelectObject(dc, image));
    font = CreateFontW(-z(10), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY,
                       DEFAULT_PITCH, L"Tahoma");
    header = CreateFontW(-z(10), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY,
                         DEFAULT_PITCH, L"Tahoma");
    LOGFONTW linkStyle{};GetObjectW(font,sizeof linkStyle,&linkStyle);linkStyle.lfUnderline=TRUE;linkFont=CreateFontIndirectW(&linkStyle);
  }
  void pixel(int x, int y, Color c) {
    if (x >= 0 && y >= 0 && x < width && y < height)
      pixels[y * width + x] = (uint32_t(std::clamp(c.r, 0., 255.)) << 16) |
                              (uint32_t(std::clamp(c.g, 0., 255.)) << 8) |
                              uint32_t(std::clamp(c.b, 0., 255.));
  }
  // Actual Floyd–Steinberg diffusion: right 7/16; below-left 3/16;
  // below 5/16; below-right 1/16. Error buffers are reset per material.
  template <class Shader>
  void material(int x, int y, int w, int h, const std::vector<Color> &palette, Shader shader) {
    GdiFlush();
    int l = z(x), t = z(y + 48), ww = z(w), hh = z(h);
    std::vector<Color> err(ww + 2), next(ww + 2);
    for (int row = 0; row < hh; ++row) {
      std::fill(next.begin(), next.end(), Color{});
      for (int col = 0; col < ww; ++col) {
        Color src;
        bool shade = true;
        bool visible = shader((col + .5) / scale, (row + .5) / scale, src, shade);
        if (!visible)
          continue;
        if (!dithering || !shade) {
          pixel(l + col, t + row, src);
          continue;
        }
        Color c{src.r + err[col + 1].r, src.g + err[col + 1].g, src.b + err[col + 1].b};
        // Quantize to this material's authored color ramp, rather than an
        // independent RGB cube that introduces unrelated colored speckles.
        Color q = palette.front();
        double nearest = 1.e30;
        for (const auto &candidate : palette) {
          double dr = c.r - candidate.r, dg = c.g - candidate.g, db = c.b - candidate.b;
          double distance = dr * dr + dg * dg + db * db;
          if (distance < nearest) {
            nearest = distance;
            q = candidate;
          }
        }
        pixel(l + col, t + row, q);
        Color diff{c.r - q.r, c.g - q.g, c.b - q.b};
        auto add = [&](Color &e, double n) {
          e.r += diff.r * n * style().ditherStrength;
          e.g += diff.g * n * style().ditherStrength;
          e.b += diff.b * n * style().ditherStrength;
        };
        add(err[col + 2], 7. / 16);
        add(next[col], 3. / 16);
        add(next[col + 1], 5. / 16);
        add(next[col + 2], 1. / 16);
      }
      err.swap(next);
    }
  }
  void gradient(int x, int y, int w, int h, Color a, Color b) {
    a=tone(a);b=tone(b);
    material(x, y, w, h, ramp(a, b, style().gradientSteps), [&](double, double yy, Color &c, bool &) {
      c = mix(a, b, yy / h);
      return true;
    });
  }
  void fill(int x, int y, int w, int h, COLORREF color) {
    RECT r{z(x), z(y + 48), z(x + w), z(y + h + 48)};
    auto brush = CreateSolidBrush(ink(color));
    FillRect(dc, &r, brush);
    DeleteObject(brush);
  }
  void line(double x, double y, double xx, double yy, COLORREF c, int thickness = 1) {
    auto pen = CreatePen(PS_SOLID, std::max(1, z(thickness)), ink(c));
    auto oldpen = SelectObject(dc, pen);
    MoveToEx(dc, z(x), z(y + 48), nullptr);
    LineTo(dc, z(xx), z(yy + 48));
    SelectObject(dc, oldpen);
    DeleteObject(pen);
  }
  void bevel(int x, int y, int w, int h, bool inset = false) {
    auto light = RGB(165, 195, 194), dark = RGB(15, 34, 38);
    if (inset)
      std::swap(light, dark);
    fill(x, y, w, 1, light);
    fill(x, y, 1, h, light);
    fill(x + w - 1, y, 1, h, dark);
    fill(x, y + h - 1, w, 1, dark);
  }
  void well(int x, int y, int w, int h) {
    fill(x, y, w, h, RGB(8, 45, 53));
    fill(x, y, w, 1, RGB(4, 18, 22));
    fill(x, y, 1, h, RGB(4, 18, 22));
    fill(x + w - 1, y, 1, h, RGB(50, 102, 115));
    fill(x, y + h - 1, w, 1, RGB(50, 102, 115));
  }
  void screw(int x, int y) {
    auto brush = CreateSolidBrush(ink(RGB(74, 115, 123)));
    auto pen = CreatePen(PS_SOLID, std::max(1, z(1)), ink(RGB(8, 27, 33)));
    auto oldBrush = SelectObject(dc, brush), oldPen = SelectObject(dc, pen);
    Ellipse(dc, z(x - 3), z(y + 48 - 3), z(x + 3), z(y + 48 + 3));
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
    line(x - 1, y - 2, x + 1, y - 2, RGB(172, 199, 195));
    line(x - 1, y + 1, x + 1, y - 1, RGB(12, 31, 36));
  }
  void text(int x, int y, int w, int h, const char *s, COLORREF c = RGB(226, 226, 212),
            bool bold = false) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink(c));
    auto f = SelectObject(dc, bold ? header : font);
    RECT r{z(x), z(y + 48), z(x + w), z(y + h + 48)};
    DrawTextA(dc, s, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, f);
  }
  void knob(int x, int y, int id, const char *label, const State &s, bool staticOnly = false) {
    double n = s[id];
    if (id >= 24)
      n = std::round(n * 5) / 5;
    if (staticOnly) {
      for (int k = 0; k < (id >= 24 ? 6 : 11); ++k) {
        double angle = (1.25 - (id >= 24 ? k / 5. : k / 10.) * 1.5) * Pi;
        double cx = x + 15 + 21 * std::cos(angle), cy = y + 15 - 21 * std::sin(angle);
        auto brush = CreateSolidBrush(ink(RGB(66, 184, 208)));
        auto ob = SelectObject(dc, brush);
        auto op = SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, z(cx - 1.25), z(cy - 1.25 + 48), z(cx + 1.5), z(cy + 1.5 + 48));
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(brush);
      }
      const auto dark=tone({23,75,79}),light=tone({127,177,164}),mid=theme::unpack(style().knobMid);
      const auto rim=tone({8,24,29}),edgeDark=tone({10,34,42}),edgeLight=tone({50,99,109});
      const auto bevelLight=tone({188,199,194}),bevelDark=tone({23,43,46});
      auto shadeKnob=[&](double t){return themeId==theme::Id::Steel?mix(dark,light,t):t<.5?mix(dark,mid,t*2):mix(mid,light,(t-.5)*2);};
      auto palette=ramp(dark,light,style().knobSteps);
      if(themeId!=theme::Id::Steel)for(size_t i=0;i<palette.size();++i){auto c=shadeKnob(double(i)/(palette.size()-1));palette[i]={std::round(c.r),std::round(c.g),std::round(c.b)};}
      material(x - 3, y - 3, 36, 36, palette,
               [&](double xx, double yy, Color &c, bool &shade) {
                 double dx = xx - 18, dy = yy - 18, r = std::sqrt(dx * dx + dy * dy);
                 if (r > 18)
                   return false;
                 if (r > 17) {
                   c = rim;
                   shade = false;
                   return true;
                 }
                 if (r > 16) {
                   c = mix(edgeDark,edgeLight,std::clamp((dy + 17) / 34, 0., 1.));
                   shade = false;
                   return true;
                 }
                 if (r > 14) {
                   shade = false;
                   c = mix(bevelLight,bevelDark,
                           std::clamp((dy + .3 * dx + 16) / 32, 0., 1.));
                   return true;
                 }
                 double lighting = std::clamp(
                     .56 - dx / 65 - dy / 60 + .07 * std::exp(-std::pow((dy + 9) / 3, 2)), 0., 1.);
                 c = shadeKnob(lighting);
                 return true;
               });
      return;
    }
    double angle = (1.25 - n * 1.5) * Pi;
    line(x + 16 + 3 * std::cos(angle), y + 16 - 3 * std::sin(angle), x + 16 + 13 * std::cos(angle),
         y + 16 - 13 * std::sin(angle), RGB(22, 49, 51), 2);
    line(x + 15 + 3 * std::cos(angle), y + 15 - 3 * std::sin(angle), x + 15 + 13 * std::cos(angle),
         y + 15 - 13 * std::sin(angle), id >= 24 ? RGB(216, 119, 71) : RGB(239, 244, 224), 2);
    text(x - 35, y + 35, 100, 13, label);
    well(x - 5, y + 49, 40, 12);
    char value[32];
    if (id < 24)
      std::snprintf(value, sizeof value, "%.3g", physical(id, s[id]));
    else {
      std::snprintf(value, sizeof value, "%s", selector::label(id,selector::index(id,n)));
    }
    text(x - 5, y + 49, 40, 12, value, RGB(127, 215, 216));
  }
  int titleScale() const { return std::max(1, int(std::floor(scale))); }
  // Center the visible bitmap in the 48-unit header; match its left inset.
  // An odd pixel remainder stays below the logo (at most one pixel difference).
  int titleInset() const { return std::max(0, (z(48) - title::Height * titleScale()) / 2); }
  int titleBaseline() const { return titleInset() + title::Height * titleScale(); }
  int versionCenter() const { return titleInset() + title::Width * titleScale() + z(25); }
  RECT logoBounds() const {
    return {titleInset(), titleInset(), titleInset() + title::Width * titleScale(),
            titleBaseline()};
  }
  RECT aboutBounds() const { return {z(32), z(100), z(468), z(516)}; }
  RECT themeBounds() const {return {z(187),z(490),z(313),z(508)};}
  RECT aboutLinkBounds(const wchar_t *label,int y) {
    auto previous = SelectObject(dc, font);
    SIZE size{};
    GetTextExtentPoint32W(dc, label, int(std::wcslen(label)), &size);
    SelectObject(dc, previous);
    return {(width - size.cx) / 2, z(y), (width + size.cx + 1) / 2, z(y+16)};
  }
  static bool contains(RECT r, POINT p) { return PtInRect(&r, p) != FALSE; }
  void bitmapTitle(int left, int top, int step) {
    // Native source pixels only. Integer replication keeps every edge, shade,
    // highlight and cell advance intact, even at fractional host DPI factors.
    GdiFlush();
    // One native pixel of hard shadow, clipped to the original title canvas.
    for(int y=0;y<title::Height-1;++y)for(int x=0;x<title::Width-1;++x){
      if(!(title::Pixels[y*title::Width+x]>>24))continue;
      for(int dy=0;dy<step;++dy)for(int dx=0;dx<step;++dx){int xx=left+(x+1)*step+dx,yy=top+(y+1)*step+dy;
        if(xx>=0&&xx<width&&yy>=0&&yy<height)pixels[yy*width+xx]=style().titleDarkEdge;
      }
    }
    for (int y = 0; y < title::Height; ++y)
      for (int x = 0; x < title::Width; ++x) {
        const auto color = title::Pixels[y * title::Width + x];
        if (!(color >> 24)) continue;
        for (int dy = 0; dy < step; ++dy)
          for (int dx = 0; dx < step; ++dx) {
            const int xx = left + x * step + dx, yy = top + y * step + dy;
            if (xx >= 0 && xx < width && yy >= 0 && yy < height)
              pixels[yy * width + xx] = theme::title(color & 0xffffff,themeId);
          }
      }
  }
  void logo() { bitmapTitle(titleInset(), titleInset(), titleScale()); }
  void aboutText(int y, const wchar_t *value, COLORREF color = CLR_INVALID,bool link=false) {
    auto previous = SelectObject(dc, link?linkFont:font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color==CLR_INVALID?ref(style().primaryText):color);
    RECT r{z(44), z(y), z(456), z(y + 16)};
    DrawTextW(dc, value, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, previous);
  }
  void aboutPanel() {
    // A stepped steel rim raises the face above the surrounding modules.
    // Keep every edge inside the existing panel bounds, with no blurred shadow.
    fill(32, 52, 436, 416, RGB(9, 25, 30));
    const COLORREF light[] = {RGB(195, 218, 211), RGB(131, 169, 171),
                              RGB(91, 132, 141), RGB(64, 108, 120)};
    const COLORREF dark[] = {RGB(9, 24, 29), RGB(19, 42, 48),
                             RGB(31, 65, 74), RGB(42, 85, 95)};
    for (int i = 1; i <= 4; ++i) {
      fill(32 + i, 52 + i, 436 - 2 * i, 1, light[i - 1]);
      fill(32 + i, 52 + i, 1, 416 - 2 * i, light[i - 1]);
      fill(467 - i, 52 + i, 1, 416 - 2 * i, dark[i - 1]);
      fill(32 + i, 467 - i, 436 - 2 * i, 1, dark[i - 1]);
    }
    gradient(37, 57, 426, 406, {49, 83, 91}, {23, 58, 67});
    for (int x : {40, 460})
      for (int y : {62, 458})
        screw(x, y);
    const int step = std::max(1, int(std::floor(2 * scale)));
    bitmapTitle((width-title::Width*step)/2,z(125),step);
    std::wstring version=L"Version ";const char number[]=XSYNTH_VERSION;version.append(number,number+std::strlen(number));aboutText(218,version.c_str());
    aboutText(254,L"Xsynth by Steve J. Brookes");
    aboutText(274,L"1999");
    aboutText(314,L"Windows VST3 port & GUI by Phaos");
    constexpr uint32_t linkColors[]={0x7fd7d8,0x000080,0x80cfff,0x80cfff,0x000080,0x000080};
    aboutText(344,AboutUrl,ref(linkColors[unsigned(themeId)]),true);
    aboutText(364,AboutEmail,ref(linkColors[unsigned(themeId)]),true);
    aboutText(404,L"Copyright \u00a9 1999 S. J. Brookes");
    aboutText(424,L"Copyright \u00a9 2026 Phaos");
    aboutText(460,L"Licensed under GNU GPL v2 or later.");
    gradient(187,442,126,18,{27,79,91},{7,34,42});bevel(187,442,126,18);
    char name[48]{};std::snprintf(name,sizeof name,"THEME: %s",theme::Names[unsigned(themeId)]);
    text(189,444,122,14,name,ref(style().headerText));
  }
  void render(const State &s) {
    if (!dc)
      prepare();
    GdiFlush();
    if (background.empty()) {
      gradient(0, -48, 500, 573, {62, 98, 106}, {25, 56, 62});
      for (const auto &p : panels) {
        gradient(p.x + 2, p.y + 2, p.w - 4, p.h - 4, {49, 83, 91}, {23, 58, 67});
        bevel(p.x + 1, p.y + 1, p.w - 2, p.h - 2);
        if (p.label[0]) {
          gradient(p.x + 12, p.y + 4, p.w - 24, 14, {27, 79, 91}, {7, 34, 42});
          line(p.x + 12, p.y + 4, p.x + p.w - 12, p.y + 4, RGB(9, 29, 35));
          line(p.x + 12, p.y + 18, p.x + p.w - 12, p.y + 18, RGB(73, 126, 137));
          text(p.x + 12, p.y + 4, p.w - 24, 14, p.label, ref(style().headerText), true);
        }
        screw(p.x + 6, p.y + 11);
        screw(p.x + p.w - 6, p.y + 11);
        screw(p.x + 6, p.y + p.h - 6);
        screw(p.x + p.w - 6, p.y + p.h - 6);
      }
      for (int i = 0; i < 24; ++i)
        knob(specs[i].x, specs[i].y, i, specs[i].name, s, true);
      knob(35, 100, 24, "waveform", s, true);
      knob(35, 340, 25, "waveform", s, true);
      knob(135, 100, 26, "waveform", s, true);
      GdiFlush();
      background.assign(pixels, pixels + width * height);
    } else
      std::copy(background.begin(), background.end(), pixels);
    for (int i = 0; i < 24; ++i)
      knob(specs[i].x, specs[i].y, i, specs[i].name, s);
    knob(35, 100, 24, "waveform", s);
    knob(35, 340, 25, "waveform", s);
    knob(135, 100, 26, "waveform", s);
    for (auto &b : buttons) {
      bool down = b.id >= 0 ? s[b.id] >= .5 : pressedAction == b.id;
      bool lit = down || b.id < 0;
      gradient(b.x - 4, b.y - 3, 28, 22, {139, 153, 150}, {52, 82, 88});
      bevel(b.x - 4, b.y - 3, 28, 22, down);
      gradient(b.x, b.y + 1, 20, 14, lit ? Color{66, 184, 208} : Color{70, 103, 108},
               lit ? Color{41, 138, 153} : Color{25, 56, 62});
      bevel(b.x, b.y + 1, 20, 14, true);
      text(b.x - 39, b.y + 22, 98, 14, b.label);
    }
    gradient(2, -46, 496, 44, {73, 108, 116}, {13, 47, 57});
    bevel(2, -46, 496, 44);
    logo();
    auto previousFont = SelectObject(dc, font);
    auto previousAlignment = SetTextAlign(dc, TA_CENTER | TA_BASELINE);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ref(themeId==theme::Id::Steel?style().primaryText:style().headerText));
    const char versionLabel[]="v" XSYNTH_VERSION;
    TextOutA(dc,versionCenter(),titleBaseline(),versionLabel,int(sizeof(versionLabel)-1));
    SetTextAlign(dc, previousAlignment);
    SelectObject(dc, previousFont);
    if (aboutOpen)
      aboutPanel();
    last = s;
  }
  void edit(int id, double value) {
    value = std::clamp(value, 0., 1.);
    if (id >= 24 && id < 27)
      value = std::round(value * 5) / 5;
    owner->change(id, value);
    if (window)
      InvalidateRect(window, nullptr, FALSE);
  }
  void patch(bool save) {
    PopupScope modal(*this);
    wchar_t path[MAX_PATH]{};
    OPENFILENAMEW f{sizeof f};
    f.hwndOwner = window;
    f.lpstrFilter = L"Xsynth patches\0*.Xpatch\0\0";
    f.lpstrFile = path;
    f.nMaxFile = MAX_PATH;
    f.lpstrDefExt = L"Xpatch";
    f.Flags =
        OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&f) : GetOpenFileNameW(&f)))
      return;
    if (save) {
      auto b = exportPatch(owner->read());
      std::ofstream out(path, std::ios::binary);
      out.write(reinterpret_cast<const char *>(b.data()), b.size());
      if (!out)
        MessageBoxW(window, L"Could not save patch.", L"Xsynth", MB_ICONERROR);
    } else {
      std::ifstream in(path, std::ios::binary | std::ios::ate);
      if (!in || in.tellg() != 209) {
        MessageBoxW(window, L"Expected a 209-byte original Xsynth patch.", L"Xsynth", MB_ICONERROR);
        return;
      }
      in.seekg(0);
      std::vector<uint8_t> b(209);
      in.read(reinterpret_cast<char *>(b.data()), 209);
      State s;
      if (!importPatch(b, s)) {
        MessageBoxW(window, L"Invalid Xsynth patch data.", L"Xsynth", MB_ICONERROR);
        return;
      }
      for (int i = 0; i < 29; ++i) {
        owner->begin(i);
        edit(i, s[i]);
        owner->end(i);
      }
    }
  }
  int hit(int x, int y) {
    for (int i = 0; i < 27; ++i) {
      int xx = i < 24 ? specs[i].x : i == 26 ? 135 : 35;
      int yy = i < 24 ? specs[i].y : i == 25 ? 340 : 100;
      if (x >= xx - 10 && x <= xx + 40 && y >= yy - 8 && y <= yy + 33)
        return i;
    }
    return -100;
  }
  int readout(int x,int y) const {
    for(int id=24;id<27;++id){int xx=id==26?135:35,yy=id==25?340:100;
      if(x>=xx-5&&x<xx+35&&y>=yy+49&&y<yy+61)return id;}
    return -1;
  }
  int action(int x,int y) const {for(auto&b:buttons)if(x>=b.x-5&&x<=b.x+25&&y>=b.y-4&&y<=b.y+21)return b.id;return -100;}
  void cycle(int id,int direction){owner->begin(id);edit(id,selector::next(id,owner->read()[id],direction,true));owner->end(id);}
  void menu(int id){PopupScope modal(*this);HMENU menu=CreatePopupMenu();int current=selector::index(id,owner->read()[id]);
    for(int i=0;i<selector::count(id);++i)AppendMenuA(menu,MF_STRING|(i==current?MF_CHECKED:0),i+1,selector::label(id,i));
    int xx=id==26?130:30,yy=id==25?401:161;POINT point{z(xx),z(yy+48)};ClientToScreen(window,&point);
    UINT chosen=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,window,nullptr);DestroyMenu(menu);
    if(chosen){owner->begin(id);edit(id,selector::value(id,int(chosen)-1));owner->end(id);}
  }
  static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<Impl *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
      self = static_cast<Impl *>(reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams);
      SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
      self->window = w;
    }
    if (!self)
      return DefWindowProcW(w, msg, wp, lp);
    if(self->modalActive&&(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP||msg==WM_LBUTTONDBLCLK||msg==WM_RBUTTONDOWN||msg==WM_RBUTTONUP||msg==WM_MOUSEMOVE||msg==WM_MOUSEWHEEL))return 0;
    if(self->swallowLeftRelease&&(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP||msg==WM_LBUTTONDBLCLK||msg==WM_MOUSEMOVE||msg==WM_RBUTTONDOWN||msg==WM_RBUTTONUP)){
      if(msg==WM_LBUTTONUP){self->swallowLeftRelease=false;self->finishPointer();}return 0;
    }
    switch (msg) {
    case WM_DPICHANGED:
    case WM_DPICHANGED_AFTERPARENT:
      if (self->owner->dpiChanged)
        self->owner->dpiChanged();
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_PRINTCLIENT:
      self->render(self->owner->read());
      BitBlt(reinterpret_cast<HDC>(wp), 0, 0, self->width, self->height,
             self->dc, 0, 0, SRCCOPY);
      return 0;
    case WM_SETCURSOR:
      if (LOWORD(lp) == HTCLIENT) {
        POINT p{};
        GetCursorPos(&p);
        ScreenToClient(w, &p);
        bool clickable = contains(self->logoBounds(), p) ||
            (self->aboutOpen && (contains(self->themeBounds(),p) || contains(self->aboutLinkBounds(AboutUrl,344),p) || contains(self->aboutLinkBounds(AboutEmail,364),p)));
        SetCursor(LoadCursor(nullptr, clickable ? IDC_HAND : IDC_ARROW));
        return TRUE;
      }
      break;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      auto target = BeginPaint(w, &ps);
      self->render(self->owner->read());
      BitBlt(target, 0, 0, self->width, self->height, self->dc, 0, 0, SRCCOPY);
      EndPaint(w, &ps);
      return 0;
    }
    case WM_TIMER:
      if (self->last != self->owner->read())
        InvalidateRect(w, nullptr, FALSE);
      return 0;
    case WM_LBUTTONDOWN: {
      self->suppressDismissDouble=false;
      POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
      if(self->aboutOpen){
        if(contains(self->themeBounds(),point))self->changeTheme(theme::Id((unsigned(self->themeId)+1)%theme::Count),true);
        else if(contains(self->aboutLinkBounds(AboutUrl,344),point))ShellExecuteW(w,L"open",AboutUrl,nullptr,nullptr,SW_SHOWNORMAL);
        else if(contains(self->aboutLinkBounds(AboutEmail,364),point))ShellExecuteW(w,L"open",AboutMailto,nullptr,nullptr,SW_SHOWNORMAL);
        else {self->aboutOpen=false;self->suppressDismissDouble=true;}
        self->swallowLeftRelease=true;SetCapture(w);InvalidateRect(w,nullptr,FALSE);return 0;
      }
      if(contains(self->logoBounds(),point)){self->finishPointer();self->aboutOpen=true;self->swallowLeftRelease=true;SetCapture(w);InvalidateRect(w,nullptr,FALSE);return 0;}
      int x=int(point.x/self->scale),y=int(point.y/self->scale)-48;
      int field=self->readout(x,y);
      if(field>=0){self->pendingMenu=field;SetCapture(w);return 0;}
      int id=self->hit(x,y);
      if(id>=0){self->drag=id;self->dragMoved=false;self->startY=point.y;self->startValue=self->owner->read()[id];self->owner->begin(id);SetCapture(w);return 0;}
      int action=self->action(x,y);
      if(action!=-100){self->pendingAction=action;self->pressedAction=action;SetCapture(w);InvalidateRect(w,nullptr,FALSE);}
      return 0;
    }
    case WM_MOUSEMOVE:
      if(self->drag>=0){int delta=self->startY-GET_Y_LPARAM(lp);
        if(std::abs(delta)>=std::max(1,self->z(3)))self->dragMoved=true;
        if(self->drag<24||self->dragMoved)self->edit(self->drag,self->startValue+delta/(150*self->scale*((wp&MK_SHIFT)?10:1)));
      }return 0;
    case WM_LBUTTONUP: {
      int x=int(GET_X_LPARAM(lp)/self->scale),y=int(GET_Y_LPARAM(lp)/self->scale)-48;
      int menu=self->pendingMenu,action=self->pendingAction;
      if(self->drag>=24&&!self->dragMoved&&self->hit(x,y)==self->drag)self->edit(self->drag,selector::next(self->drag,self->owner->read()[self->drag],1,true));
      self->finishPointer();
      if(menu>=0&&self->readout(x,y)==menu)self->menu(menu);
      else if(action&&self->action(x,y)==action){if(action<0)self->patch(action==-2);else self->cycle(action,1);}
      InvalidateRect(w,nullptr,FALSE);return 0;
    }
    case WM_CAPTURECHANGED:self->swallowLeftRelease=false;self->finishPointer();return 0;
    case WM_RBUTTONDOWN:return 0;
    case WM_RBUTTONUP: {
      if(self->aboutOpen)return 0;
      int x=int(GET_X_LPARAM(lp)/self->scale),y=int(GET_Y_LPARAM(lp)/self->scale)-48;
      int id=self->readout(x,y);if(id<0)id=self->hit(x,y);if(id<0)id=self->action(x,y);
      if(selector::count(id)){self->finishPointer();self->cycle(id,-1);return 0;}
      break;
    }
    case WM_MOUSEWHEEL: {
      if(self->aboutOpen)return 0;POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&point);
      int x=int(point.x/self->scale),y=int(point.y/self->scale)-48,id=self->readout(x,y);
      if(id<0)id=self->hit(x,y);if(id<0)id=self->action(x,y);
      int delta=GET_WHEEL_DELTA_WPARAM(wp);if(id>=0&&delta){self->owner->begin(id);
        double value=self->owner->read()[id];
        if(selector::count(id))value=selector::next(id,value,delta>0?1:-1,false);
        else value+=delta/double(WHEEL_DELTA)*((GET_KEYSTATE_WPARAM(wp)&MK_SHIFT)?.001:.01);
        self->edit(id,value);self->owner->end(id);
      }return 0;
    }
    case WM_LBUTTONDBLCLK: {
      if(self->suppressDismissDouble){self->suppressDismissDouble=false;return 0;}
      if(self->aboutOpen||contains(self->logoBounds(),POINT{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return proc(w,WM_LBUTTONDOWN,wp,lp);
      int x=int(GET_X_LPARAM(lp)/self->scale),y=int(GET_Y_LPARAM(lp)/self->scale)-48,id=self->hit(x,y);
      if(self->readout(x,y)>=0||id>=24||self->action(x,y)!=-100)return proc(w,WM_LBUTTONDOWN,wp,lp);
      if(id>=0){self->finishPointer();self->owner->begin(id);self->edit(id,defaults()[id]);self->owner->end(id);}return 0;
    }
    case WM_DESTROY:
      KillTimer(w, 1);
      self->window = nullptr;
      return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
  }
};
Editor::Editor(const wchar_t *key) : impl(std::make_unique<Impl>(this,key)) {}
Editor::~Editor() { close(); }
HWND Editor::open(HWND parent, int w, int h) {
  WNDCLASSW cls{};
  cls.hInstance = module();
  cls.lpfnWndProc = Impl::proc;
  cls.lpszClassName = L"Xsynth1999Editor";
  cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
  cls.style = CS_DBLCLKS;
  RegisterClassW(&cls);
  if(!impl->themeOverride)impl->themeId=theme::load(impl->preferenceKey.empty()?nullptr:impl->preferenceKey.c_str());
  impl->width = w;
  impl->height = h;
  impl->prepare();
  auto hwnd = CreateWindowExW(0, cls.lpszClassName, L"Xsynth", WS_CHILD | WS_VISIBLE, 0, 0, w, h,
                              parent, nullptr, module(), impl.get());
  if (hwnd)
    SetTimer(hwnd, 1, 33, nullptr);
  return hwnd;
}
void Editor::close() {
  impl->aboutOpen = false;
  if (impl->window) {
    impl->finishPointer();
    impl->swallowLeftRelease=false;
    DestroyWindow(impl->window);
  }
  // A DLL's window classes must not outlive its window procedures. If another
  // view is open, this fails harmlessly; the last view unregisters the class.
  UnregisterClassW(L"Xsynth1999Editor", module());
}
void Editor::resize(int w, int h) {
  if (w <= 0 || h <= 0)
    return;
  impl->width = w;
  impl->height = h;
  impl->prepare();
  if (impl->window) {
    SetWindowPos(impl->window, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOMOVE);
    InvalidateRect(impl->window, nullptr, FALSE);
  }
}
bool Editor::snapshot(const wchar_t *path, int percent, bool dithering, bool about) {
  impl->dithering = dithering;
  resize(500 * percent / 100, 573 * percent / 100);
  const bool previousAbout = impl->aboutOpen;
  impl->aboutOpen = about;
  impl->render(read());
  impl->aboutOpen = previousAbout;
  Gdiplus::Bitmap b(impl->image, nullptr);
  UINT size = 0, count = 0;
  Gdiplus::GetImageEncodersSize(&count, &size);
  std::vector<uint8_t> bytes(size);
  auto codecs = reinterpret_cast<Gdiplus::ImageCodecInfo *>(bytes.data());
  Gdiplus::GetImageEncoders(count, size, codecs);
  for (UINT i = 0; i < count; ++i)
    if (std::wcscmp(codecs[i].MimeType, L"image/png") == 0)
      return b.Save(path, &codecs[i].Clsid, nullptr) == Gdiplus::Ok;
  return false;
}
} // namespace xs

namespace xs {
void Editor::setTheme(theme::Id id){impl->themeOverride=true;impl->changeTheme(id,false);}
theme::Id Editor::currentTheme() const{return impl->themeId;}
}
