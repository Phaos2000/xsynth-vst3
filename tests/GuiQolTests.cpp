// GPL-2.0-or-later. Faithful GUI-only interaction and six-theme regression.
#include "Editor.h"
#include "Selectors.h"
#include "TitleBitmap.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
void check(bool b,const char*m){if(!b)throw std::runtime_error(m);}
#include "UiFixtures.h"
std::vector<uint32_t> capture(HWND w,int width,int height){BITMAPINFO i{};i.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);i.bmiHeader.biWidth=width;i.bmiHeader.biHeight=-height;i.bmiHeader.biPlanes=1;i.bmiHeader.biBitCount=32;HDC dc=CreateCompatibleDC(nullptr);void*data{};auto bitmap=CreateDIBSection(dc,&i,DIB_RGB_COLORS,&data,nullptr,0);auto old=SelectObject(dc,bitmap);SendMessageW(w,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT);GdiFlush();auto*p=static_cast<uint32_t*>(data);std::vector<uint32_t>result(p,p+width*height);SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);return result;}
struct TestKey{std::wstring path=L"Software\\Phaos\\XsynthGuiQolTest-"+std::to_wstring(GetCurrentProcessId());~TestKey(){RegDeleteTreeW(HKEY_CURRENT_USER,path.c_str());}};
int main(int argc,char**argv){try{using namespace xs;check(argc==2,"Expected test-output directory");std::filesystem::create_directories(argv[1]);UiFixtures fixtures;TestKey key;State state=defaults();int begins=0,ends=0,edits=0;std::vector<int>changed;Editor editor(key.path.c_str());
 editor.read=[&]{return state;};editor.begin=[&](int){++begins;};editor.end=[&](int){++ends;};editor.change=[&](int id,double value){state[id]=value;++edits;changed.push_back(id);};
 check(editor.currentTheme()==theme::Id::Steel,"Missing preference must default to STEEL");
 HWND parent=CreateWindowW(L"STATIC",L"Faithful UI test",WS_POPUP,0,0,1200,1300,nullptr,nullptr,nullptr,nullptr);HWND w=editor.open(parent);check(w!=nullptr,"Open editor");size_t selectors=0,knobs=0;
 for(int percent:{100,125,150,200}){double scale=percent/100.;int width=500*percent/100,height=573*percent/100;editor.resize(width,height);
  auto point=[&](int x,int y){return MAKELPARAM(int(std::round(x*scale)),int(std::round(y*scale)));};
  auto click=[&](int x,int y,bool right=false){SendMessageW(w,right?WM_RBUTTONDOWN:WM_LBUTTONDOWN,right?MK_RBUTTON:MK_LBUTTON,point(x,y));SendMessageW(w,right?WM_RBUTTONUP:WM_LBUTTONUP,0,point(x,y));};
  auto wheel=[&](int x,int y,int delta,int keys=0){POINT p{int(std::round(x*scale)),int(std::round(y*scale))};ClientToScreen(w,&p);SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(keys,short(delta)),MAKELPARAM(p.x,p.y));};
  auto pump=[&]{MSG m{};while(PeekMessageW(&m,w,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}};
  for(unsigned t=0;t<theme::Count;++t){editor.setTheme(theme::Id(t));auto before=state;int count=edits;
   auto image=capture(w,width,height);check(before==state&&count==edits,"Rendering changed synth state");
   int step=std::max(1,int(std::floor(scale))),inset=(int(std::round(48*scale))-title::Height*step)/2;
   for(int y=0;y<title::Height;++y)for(int x=0;x<title::Width;++x){auto pixel=title::Pixels[y*title::Width+x];if(!(pixel>>24))continue;for(int dy=0;dy<step;++dy)for(int dx=0;dx<step;++dx)check((image[(inset+y*step+dy)*width+inset+x*step+dx]&0xffffff)==theme::title(pixel&0xffffff,theme::Id(t)),"Title not exact integer bitmap");}
   click(60,24);auto opened=capture(w,width,height);check(opened!=image,"About did not open");int linkBefore=webCalls,mailBefore=mailCalls;
   click(250,351);click(250,351);click(250,371);click(250,371);check(webCalls==linkBefore+2&&mailCalls==mailBefore+2,"Website/email activation");check(capture(w,width,height)==opened,"Links dismissed About");
   click(250,499);check(editor.currentTheme()==theme::Id((t+1)%theme::Count),"Theme cycle");check(theme::load(key.path.c_str())==editor.currentTheme(),"Theme not persisted");auto themed=capture(w,width,height);check(themed!=opened,"Theme failed to redraw");
   click(250,490,true);check(capture(w,width,height)==themed,"Right-click dismissed About");
   click(50,190);check(capture(w,width,height)!=themed,"About did not dismiss");check(before==state&&count==edits,"About/theme clicked through to synth");
   editor.setTheme(theme::Id(t));check(capture(w,width,height)==image,"Dismiss did not restore main panel");
   // All 24 continuous knobs preserve normalized laws, direction and defaults.
   for(int id=0;id<24;++id){int x=specs[id].x+15,y=specs[id].y+48+15;state[id]=.5;auto initial=state;
    for(int fine=0;fine<2;++fine){state[id]=.5;int modifier=MK_LBUTTON|(fine?MK_SHIFT:0);SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,point(x,y));SendMessageW(w,WM_MOUSEMOVE,modifier,point(x,y-15));SendMessageW(w,WM_LBUTTONUP,0,point(x,y-15));check(std::abs(state[id]-(.5+(std::round(y*scale)-std::round((y-15)*scale))/(150*scale*(fine?10:1))))<1.e-10,"Vertical/Shift knob law");}
    state[id]=.5;SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,point(x,y));SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,point(x,y+15));SendMessageW(w,WM_LBUTTONUP,0,point(x,y+15));check(std::abs(state[id]-(.5+(std::round(y*scale)-std::round((y+15)*scale))/(150*scale)))<1.e-10,"Down must decrease");
    state[id]=.5;wheel(x,y,120);check(std::abs(state[id]-.51)<1.e-10,"Continuous wheel law");wheel(x,y,-120,MK_SHIFT);check(std::abs(state[id]-.509)<1.e-10,"Fine wheel law");
    SendMessageW(w,WM_LBUTTONDBLCLK,MK_LBUTTON,point(x,y));SendMessageW(w,WM_LBUTTONUP,0,point(x,y));check(state[id]==defaults()[id],"Default reset");initial[id]=state[id];check(initial==state,"Knob changed another parameter");++knobs;
   }
   for(int id=24;id<30;++id){int x=id==26?150:id<26?50:id==28||id==29?450:50,y=id==25?403:id<27?163:id==27?536:id==28?226:426;
    for(int start=0;start<selector::count(id);++start){state[id]=selector::value(id,start);auto before=state;
     for(int dir:{1,-1}){state[id]=before[id];int expected=start;for(int k=0;k<selector::count(id)+1;++k){wheel(x,y,dir*120);expected=std::clamp(expected+dir,0,selector::count(id)-1);if(state[id]!=selector::value(id,expected))std::cerr<<"wheel id="<<id<<" start="<<start<<" dir="<<dir<<" step="<<k<<" expected="<<selector::value(id,expected)<<" actual="<<state[id]<<" scale="<<percent<<" theme="<<t<<"\n";check(state[id]==selector::value(id,expected),"Incomplete/out-of-order/clamping selector wheel");}}
     state[id]=before[id];click(x,y);check(state[id]==selector::next(id,before[id],1,true),"Left-click selector cycle");click(x,y,true);check(state[id]==before[id],"Right-click selector reverse");
     if(id<27){int readX=id==26?150:50,readY=id==25?443:203;state[id]=before[id];expectedChecked=start;menuChoice=start+1;injectMenuInput=true;int calls=menuCalls;
      SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,point(readX,readY));check(menuCalls==calls,"Popup opened before initiating release");SendMessageW(w,WM_LBUTTONUP,0,point(readX,readY));pump();check(menuCalls==calls+1&&state[id]==before[id],"Popup mapping or click-through");
      for(int chosen=0;chosen<6;++chosen){expectedChecked=selector::index(id,state[id]);menuChoice=chosen+1;click(readX,readY);pump();check(state[id]==chosen/5.,"Popup selected wrong normalized shape");wheel(x,y,120);check(state[id]==std::min(5,chosen+1)/5.,"Menu/wheel coherence");}
      expectedChecked=selector::index(id,state[id]);menuChoice=0;auto cancel=state;click(readX,readY);pump();check(state==cancel,"Cancel changed state");injectMenuInput=false;
     }
     before[id]=state[id];check(before==state,"Selector changed unrelated control");++selectors;
    }
   }
   auto prior=state;click(199,60,true);check(state==prior,"Background right-click changed state");check(begins==ends,"Unbalanced host gestures");
  }
 }
 editor.resize(500,573);auto click=[&](int x,int y){SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(x,y));};
 // Rapid native double-click sequences must not dismiss links/theme or reach DSP.
 auto noEdit=state;int oldEdits=edits;click(60,24);int webBefore=webCalls;
 click(250,351);SendMessageW(w,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(250,351));SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(250,351));check(webCalls==webBefore+2,"Rapid website double-click lost activation");
 auto themeBefore=unsigned(editor.currentTheme());click(250,499);SendMessageW(w,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(250,499));SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(250,499));check(unsigned(editor.currentTheme())==(themeBefore+2)%theme::Count,"Rapid theme double-click/dismissal");
 click(50,93);SendMessageW(w,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(50,93));SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(50,93));check(state==noEdit&&edits==oldEdits,"About double-click dismissed through to knob");
 // Popup dismissal while physically held consumes the matching release only.
 expectedChecked=selector::index(24,state[24]);menuChoice=0;heldMouse=true;click(50,203);check(GetCapture()==w,"Held popup dismissal capture");SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(50,93));heldMouse=false;SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(50,93));check(state==noEdit&&GetCapture()!=w,"Held popup dismissal click-through");
 // Native original patch bytes/format remain exactly the existing codec's bytes.
 filePath=std::filesystem::absolute(std::filesystem::path(argv[1])/"gui-roundtrip.Xpatch").wstring();auto encoded=exportPatch(state);click(350,536);
 std::ifstream input(filePath,std::ios::binary);std::vector<uint8_t>saved((std::istreambuf_iterator<char>(input)),{});check(saved==encoded&&saved.size()==209,"GUI save changed original patch bytes");State expected{};check(importPatch(saved,expected),"Saved patch import");state[0]=.123;click(250,536);for(int i=0;i<29;++i)check(state[i]==expected[i],"GUI load changed faithful mapping");
 cancelFile=true;auto cancelled=state;click(250,536);check(state==cancelled,"Cancelled file dialog changed state");cancelFile=false;check(fileCalls==3&&begins==ends,"File actions/gestures");
 editor.close();Editor reopened(key.path.c_str());check(reopened.currentTheme()==theme::load(key.path.c_str()),"New instance lost theme");Editor isolated(nullptr);check(isolated.currentTheme()==theme::Id::Steel,"Preview must not load preferences");
 HKEY registry{};check(RegCreateKeyExW(HKEY_CURRENT_USER,key.path.c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&registry,nullptr)==ERROR_SUCCESS,"Test preference key");DWORD invalid=99;RegSetValueExW(registry,L"Theme",0,REG_DWORD,reinterpret_cast<BYTE*>(&invalid),sizeof invalid);RegCloseKey(registry);check(theme::load(key.path.c_str())==theme::Id::Steel,"Invalid theme fallback");
 DestroyWindow(parent);std::cout<<"PASS "<<knobs<<" continuous knob cases, "<<selectors<<" selector starting values; complete menu/wheel/click/reverse traversal; 6 themes x 4 scales, integer titles, About/link isolation, per-user persistence and fallback; balanced gestures; no audio/state edits from presentation\n";
 }catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
