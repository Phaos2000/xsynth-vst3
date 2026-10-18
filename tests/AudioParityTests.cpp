// GPL-2.0-or-later. Compare frozen and candidate DLLs through the VST3 ABI.
#define NOMINMAX
#include "Core.h"
#include "Version.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace Steinberg;using namespace Steinberg::Vst;
void require(bool b,const char*m){if(!b)throw std::runtime_error(m);}
struct Module {
 HMODULE dll{};IPluginFactory*factory{};IComponent*component{};IAudioProcessor*processor{};HostApplication host;
 Module(const char*path){dll=LoadLibraryA(path);require(dll!=nullptr,"Load DLL");auto init=reinterpret_cast<bool(*)()>(GetProcAddress(dll,"InitDll"));if(init)require(init(),"Init DLL");
  auto get=reinterpret_cast<IPluginFactory*(*)()>(GetProcAddress(dll,"GetPluginFactory"));require(get!=nullptr,"Factory export");factory=get();
  const FUID expected[]={FUID(0x741A5B21,0x3D184DA2,0xB528D09F,0xA0801021),FUID(0x741A5B21,0x3D184DA2,0xB528D09F,0xA0801022)};
  require(factory->countClasses()==2,"Class count changed");PClassInfo info{};for(int i=0;i<2;++i){factory->getClassInfo(i,&info);require(std::memcmp(info.cid,expected[i].toTUID(),16)==0,"Faithful class ID changed");require(std::strcmp(info.name,i?"Xsynth Controller":"Xsynth")==0,"Product name changed");}
  IPluginFactory2*f2{};require(factory->queryInterface(IPluginFactory2::iid.toTUID(),reinterpret_cast<void**>(&f2))==kResultOk,"Factory2");PClassInfo2 detail{};f2->getClassInfo2(0,&detail);require(std::strcmp(detail.version,XSYNTH_VERSION)==0,"Version changed");f2->release();
  factory->getClassInfo(0,&info);require(factory->createInstance(info.cid,IComponent::iid.toTUID(),reinterpret_cast<void**>(&component))==kResultOk,"Create processor");require(component->initialize(&host)==kResultOk,"Initialize processor");require(component->queryInterface(IAudioProcessor::iid.toTUID(),reinterpret_cast<void**>(&processor))==kResultOk,"Processor interface");
  factory->getClassInfo(1,&info);IEditController*c{};require(factory->createInstance(info.cid,IEditController::iid.toTUID(),reinterpret_cast<void**>(&c))==kResultOk,"Create controller");require(c->initialize(&host)==kResultOk,"Initialize controller");require(c->getParameterCount()==34,"Parameter count changed");
  for(int i=0;i<34;++i){ParameterInfo p{};require(c->getParameterInfo(i,p)==kResultOk&&p.id==unsigned(i),"Parameter IDs changed");}
  for(int id:{0,2}){require(c->setParamNormalized(id,.123456789)==kResultOk,"Continuous pitch restore");require(c->getParamNormalized(id)==.123456789,"Pitch automation quantized");}
  c->terminate();c->release();component->activateBus(kAudio,kOutput,0,true);component->activateBus(kEvent,kInput,0,true);
 }
 ~Module(){processor->release();component->terminate();component->release();factory->release();auto exit=reinterpret_cast<bool(*)()>(GetProcAddress(dll,"ExitDll"));if(exit)exit();FreeLibrary(dll);}
 template<class T>std::vector<T> render(const xs::State&s,int rate,int block,int pitch){
  ProcessSetup setup{};setup.processMode=kOffline;setup.symbolicSampleSize=sizeof(T)==4?kSample32:kSample64;setup.maxSamplesPerBlock=512;setup.sampleRate=rate;require(processor->setupProcessing(setup)==kResultOk,"Setup processing");
  auto bytes=xs::encode(s);MemoryStream input(bytes.data(),bytes.size());require(component->setState(&input)==kResultOk,"Set processor state");MemoryStream saved;require(component->getState(&saved)==kResultOk&&saved.getSize()==bytes.size()&&!std::memcmp(saved.getData(),bytes.data(),bytes.size()),"Preset bytes changed");
  component->setActive(true);processor->setProcessing(true);std::vector<T> out;out.reserve(16384);T left[512]{},right[512]{};T*channels[]={left,right};AudioBusBuffers bus{};bus.numChannels=2;if constexpr(sizeof(T)==4)bus.channelBuffers32=channels;else bus.channelBuffers64=channels;
  for(int offset=0;offset<8192;offset+=block){int n=std::min(block,8192-offset);EventList events;ParameterChanges changes;
   for(int k=0;k<6;++k){const int times[]={17,1100,2200,3300,4400,5500};if(times[k]<offset||times[k]>=offset+n)continue;Event e{};e.sampleOffset=times[k]-offset;
    if(k<3){e.type=Event::kNoteOnEvent;e.noteOn.pitch=int16(pitch+(k==1?7:k==2?12:0));e.noteOn.velocity=1;e.noteOn.noteId=k;}
    else{e.type=Event::kNoteOffEvent;e.noteOff.pitch=int16(pitch+(k==3?12:k==4?7:0));e.noteOff.noteId=5-k;}events.addEvent(e);}
   for(int k=0;k<8;++k){const int times[]={800,1500,2300,3100,3900,4700,6200,7100},ids[]={30,31,21,30,31,22,29,29};const double values[]={.371,.62,.183,.5,0,.41,0,1};if(times[k]>=offset&&times[k]<offset+n){int32 index{};auto*q=changes.addParameterData(ids[k],index);q->addPoint(times[k]-offset,values[k],index);}}
   ProcessContext context{};context.sampleRate=rate;context.state=offset<7800?ProcessContext::kPlaying:0;ProcessData data{};data.processMode=kOffline;data.symbolicSampleSize=setup.symbolicSampleSize;data.numSamples=n;data.numOutputs=1;data.outputs=&bus;data.inputEvents=&events;data.inputParameterChanges=&changes;data.processContext=&context;
   require(processor->process(data)==kResultOk,"Process");for(int i=0;i<n;++i){require(std::isfinite(left[i])&&left[i]==right[i],"Invalid stereo audio");out.push_back(left[i]);out.push_back(right[i]);}
  }
  processor->setProcessing(false);component->setActive(false);return out;
 }
};
int main(int argc,char**argv){try{require(argc==4,"Expected before DLL, candidate DLL, source root");Module before(argv[1]),after(argv[2]);std::vector<xs::State>states{xs::defaults()};
 for(auto&f:std::filesystem::directory_iterator(argv[3]))if(f.path().extension()==".Xpatch"){std::ifstream in(f.path(),std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(in)),{});xs::State s;require(xs::importPatch(b,s),"Original patch import");states.push_back(s);}
 for(int wave=0;wave<6;++wave){auto s=xs::defaults();s[24]=wave/5.;s[25]=(5-wave)/5.;s[26]=wave/5.;s[27]=wave%2;s[28]=(wave/2)%2;s[5]=.2;s[6]=.3;s[8]=.35;s[9]=.13;s[10]=.37;s[12]=.29;s[14]=.1;s[15]=.11;s[16]=.21;s[18]=.34;s[20]=.08;s[21]=.075;s[22]=.63;states.push_back(s);}
 size_t cases=0,samples=0;for(auto&s:states)for(int rate:{44100,48000,96000})for(int block:{17,128,512})for(int note:{36,60,72}){
  auto a=before.render<float>(s,rate,block,note),b=after.render<float>(s,rate,block,note);require(a.size()==b.size()&&!std::memcmp(a.data(),b.data(),a.size()*sizeof(float)),"STOP: float audio differs");samples+=a.size();++cases;
  auto c=before.render<double>(s,rate,block,note),d=after.render<double>(s,rate,block,note);require(c.size()==d.size()&&!std::memcmp(c.data(),d.data(),c.size()*sizeof(double)),"STOP: double audio differs");samples+=c.size();++cases;
 }
 std::cout<<"PASS "<<cases<<" paired DLL renders, "<<samples<<" stereo samples, zero differing samples; 32/64-bit, 3 rates, 3 block sizes, notes/priority/sync/waves/envelopes/filter/glide/MIDI modulation, factory patches, exact state bytes/IDs/version\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
