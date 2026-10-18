// GPL-2.0-or-later. Test-process IAT substitutions; never patch the plugin DLL.
#pragma once
#include <shellapi.h>
#include <commdlg.h>
inline int menuChoice=0,menuCalls=0,expectedWave=-1,expectedChecked=-1,webCalls=0,mailCalls=0,fileCalls=0;
inline bool heldMouse=false,injectMenuInput=false,cancelFile=false;
inline std::wstring filePath;
inline SHORT WINAPI fakeAsync(int key){return key==VK_LBUTTON&&heldMouse?SHORT(0x8000):0;}
inline BOOL WINAPI fakeMenu(HMENU menu,UINT flags,int,int,int,HWND window,const RECT*){
 ++menuCalls;check(flags&TPM_RETURNCMD,"Menu must return selection");check(GetMenuItemCount(menu)==6,"Complete faithful waveform menu");
 const char*labels[]={"SIN","TRI","SAW+","SAW-","SQR","PUL"};
 for(int i=0;i<6;++i){char text[64]{};GetMenuStringA(menu,i,text,sizeof text,MF_BYPOSITION);check(std::string(text)==labels[i]&&GetMenuItemID(menu,i)==UINT(i+1),"Canonical waveform order");check(bool(GetMenuState(menu,i,MF_BYPOSITION)&MF_CHECKED)==(i==expectedChecked),"Menu checked mapping");}
 if(injectMenuInput){SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(50,93));SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(50,63));SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(50,63));PostMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(50,93));PostMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(50,93));}
 return menuChoice;
}
inline HINSTANCE WINAPI fakeLink(HWND,LPCWSTR operation,LPCWSTR target,LPCWSTR,LPCWSTR,int){check(operation&&std::wstring(operation)==L"open","Link operation");if(std::wstring(target)==L"https://phaos.neocities.org/")++webCalls;else if(std::wstring(target)==L"mailto:phaos2000@pm.me")++mailCalls;else check(false,"Unexpected external link");return reinterpret_cast<HINSTANCE>(33);}
inline BOOL WINAPI fakeFile(LPOPENFILENAMEW p){++fileCalls;check(std::wstring(p->lpstrDefExt)==L"Xpatch","Faithful preset format changed");if(cancelFile)return FALSE;wcscpy_s(p->lpstrFile,p->nMaxFile,filePath.c_str());return TRUE;}
class UiFixtures {
 struct Entry{ULONG_PTR*slot;ULONG_PTR original;};std::vector<Entry> entries;
public:
 UiFixtures(){auto*base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));auto*dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);auto*nt=reinterpret_cast<IMAGE_NT_HEADERS*>(base+dos->e_lfanew);auto dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];auto*imports=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+dir.VirtualAddress);
  for(;imports->Name;++imports){if(!imports->OriginalFirstThunk)continue;auto*names=reinterpret_cast<IMAGE_THUNK_DATA*>(base+imports->OriginalFirstThunk);auto*slots=reinterpret_cast<IMAGE_THUNK_DATA*>(base+imports->FirstThunk);
   for(;names->u1.AddressOfData;++names,++slots){if(IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))continue;auto*name=reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base+names->u1.AddressOfData)->Name;ULONG_PTR replacement=0;
    if(!std::strcmp(reinterpret_cast<char*>(name),"TrackPopupMenu"))replacement=reinterpret_cast<ULONG_PTR>(fakeMenu);
    if(!std::strcmp(reinterpret_cast<char*>(name),"ShellExecuteW"))replacement=reinterpret_cast<ULONG_PTR>(fakeLink);
    if(!std::strcmp(reinterpret_cast<char*>(name),"GetAsyncKeyState"))replacement=reinterpret_cast<ULONG_PTR>(fakeAsync);
    if(!std::strcmp(reinterpret_cast<char*>(name),"GetOpenFileNameW")||!std::strcmp(reinterpret_cast<char*>(name),"GetSaveFileNameW"))replacement=reinterpret_cast<ULONG_PTR>(fakeFile);
    if(replacement){auto*slot=&slots->u1.Function;DWORD old{};check(VirtualProtect(slot,sizeof *slot,PAGE_READWRITE,&old)!=0,"Protect test IAT");entries.push_back({slot,*slot});*slot=replacement;DWORD ignored{};VirtualProtect(slot,sizeof *slot,old,&ignored);}
   }
  }
  check(entries.size()==5,"Expected UI fixture imports");
 }
 ~UiFixtures(){for(auto&e:entries){DWORD old{},ignored{};VirtualProtect(e.slot,sizeof *e.slot,PAGE_READWRITE,&old);*e.slot=e.original;VirtualProtect(e.slot,sizeof *e.slot,old,&ignored);}}
};
