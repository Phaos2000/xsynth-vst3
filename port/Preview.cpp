#include "Editor.h"
#include <shellapi.h>
#include <string>
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, LPWSTR, int) {
  xs::State state = xs::defaults();
  xs::Editor editor(nullptr);
  editor.read = [&] { return state; };
  editor.begin = editor.end = [](int) {};
  editor.change = [&](int i, double n) { state[i] = n; };
  int argc = 0;
  auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  for(int i=1;i<argc;++i)if(std::wcscmp(argv[i],L"--theme")==0){
    if(++i>=argc){LocalFree(argv);return 2;}bool found=false;
    for(unsigned n=0;n<xs::theme::Count;++n){const char *name=xs::theme::Names[n];std::wstring wide(name,name+std::strlen(name));if(_wcsicmp(argv[i],wide.c_str())==0){editor.setTheme(xs::theme::Id(n));found=true;break;}}
    if(!found){LocalFree(argv);return 2;}
  }
  if (argc >= 3 && std::wcscmp(argv[1], L"--snapshot") == 0) {
    bool dither = true, about = false;
    for (int i = 4; i < argc; ++i) {
      if (std::wcscmp(argv[i], L"--no-dither") == 0) dither = false;
      if (std::wcscmp(argv[i], L"--about") == 0) about = true;
    }
    bool ok = editor.snapshot(
        argv[2], argc > 3 ? _wtoi(argv[3]) : 100, dither, about);
    LocalFree(argv);
    return ok ? 0 : 1;
  }
  LocalFree(argv);
  WNDCLASSW c{};
  c.hInstance = h;
  c.lpszClassName = L"XsynthPreview";
  c.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
    if (m == WM_DESTROY) {
      PostQuitMessage(0);
      return 0;
    }
    return DefWindowProcW(w, m, a, b);
  };
  RegisterClassW(&c);
  RECT r{0, 0, 1000, 1146};
  AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE);
  auto w = CreateWindowW(c.lpszClassName, L"Xsynth GUI milestone",
                         WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT,
                         CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                         nullptr, nullptr, h, nullptr);
  editor.open(w, 1000, 1146);
  ShowWindow(w, SW_SHOW);
  MSG m;
  while (GetMessageW(&m, nullptr, 0, 0) > 0) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
  return 0;
}
