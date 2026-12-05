// Test host for the published Xsynth binary (does not replace plugin code).
#include "BenchmarkCommon.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include <cstring>
#include <type_traits>
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace bench;
struct Memory final : IBStream {
 std::vector<uint8_t> bytes; int64 pos=0;
 tresult PLUGIN_API queryInterface(const TUID iid,void** obj) override{
  if(!obj)return kInvalidArgument;*obj=nullptr;
  if(FUnknownPrivate::iidEqual(iid,IBStream::iid.toTUID())||FUnknownPrivate::iidEqual(iid,FUnknown::iid.toTUID())){*obj=static_cast<IBStream*>(this);return kResultOk;}return kNoInterface;
 }
 uint32 PLUGIN_API addRef() override{return 1;}
 uint32 PLUGIN_API release() override{return 1;}
 tresult PLUGIN_API read(void* dst,int32 count,int32* readCount) override{
  if(count<0||pos<0)return kInvalidArgument;
  auto n=int32(std::min<int64>(count,std::max<int64>(0,int64(bytes.size())-pos)));
  if(n)std::memcpy(dst,bytes.data()+pos,n);pos+=n;if(readCount)*readCount=n;return kResultOk;
 }
 tresult PLUGIN_API write(void* src,int32 count,int32* written) override{
  if(count<0||pos<0)return kInvalidArgument;
  if(pos+count>int64(bytes.size()))bytes.resize(size_t(pos+count));
  if(count)std::memcpy(bytes.data()+pos,src,count);pos+=count;if(written)*written=count;return kResultOk;
 }
 tresult PLUGIN_API seek(int64 offset,int32 mode,int64* result) override{
  if(mode<0||mode>2)return kInvalidArgument;
  auto p=offset+(mode==1?pos:mode==2?int64(bytes.size()):0);
  if(p<0)return kInvalidArgument;pos=p;if(result)*result=pos;return kResultOk;
 }
 tresult PLUGIN_API tell(int64* result) override{if(!result)return kInvalidArgument;*result=pos;return kResultOk;}
};
struct Harness {
 IPtr<IComponent> component; IPtr<IAudioProcessor> processor;
 EventList events{16};ParameterChanges changes{40};ProcessData data{};
 AudioBusBuffers bus{};std::vector<float> f0,f1;std::vector<double> d0,d1;
 float* fp[2]{};double* dp[2]{};int block,channels;double rate;bool doubles;
 long long calls=0;std::vector<double> last;
 template<class Factory,class UID> Harness(Factory& factory,const UID& id,HostApplication& host,double sr,int bs,int ch,bool use64):block(bs),channels(ch),rate(sr),doubles(use64),last(bs){
  component=factory.template createInstance<IComponent>(id);require(bool(component),"create");
  require(component->initialize(&host)==kResultOk,"initialize");
  IAudioProcessor* raw=nullptr;
  require(component->queryInterface(IAudioProcessor::iid.toTUID(),reinterpret_cast<void**>(&raw))==kResultOk,"audio interface");
  processor=owned(raw);
  auto fmt=doubles?kSample64:kSample32;
  require(processor->canProcessSampleSize(fmt)==kResultTrue,"sample format unsupported");
  SpeakerArrangement arr=channels==1?SpeakerArr::kMono:SpeakerArr::kStereo;
  require(processor->setBusArrangements(nullptr,0,&arr,1)==kResultOk,"arrangement");
  ProcessSetup setup{};setup.processMode=kRealtime;setup.symbolicSampleSize=fmt;setup.maxSamplesPerBlock=block;setup.sampleRate=rate;
  require(processor->setupProcessing(setup)==kResultOk,"setup");
  require(component->activateBus(kAudio,kOutput,0,true)==kResultOk,"audio bus");
  require(component->activateBus(kEvent,kInput,0,true)==kResultOk,"event bus");
  require(component->setActive(true)==kResultOk,"active");
  require(processor->setProcessing(true)==kResultOk,"processing");
  f0.resize(block);f1.resize(block);d0.resize(block);d1.resize(block);
  fp[0]=f0.data();fp[1]=f1.data();dp[0]=d0.data();dp[1]=d1.data();
  bus.numChannels=channels;if(doubles)bus.channelBuffers64=dp;else bus.channelBuffers32=fp;
  data.processMode=kRealtime;data.symbolicSampleSize=fmt;data.numSamples=block;data.numOutputs=1;data.outputs=&bus;data.inputEvents=&events;data.inputParameterChanges=&changes;
 }
 ~Harness(){if(processor){processor->setProcessing(false);component->setActive(false);processor=nullptr;component->terminate();}}
 void event(bool on,int pitch,int offset,int id=1){
  Event e{};e.sampleOffset=offset;e.type=on?Event::kNoteOnEvent:Event::kNoteOffEvent;
  if(on){e.noteOn.pitch=pitch;e.noteOn.velocity=0.9f;e.noteOn.noteId=id;}else{e.noteOff.pitch=pitch;e.noteOff.velocity=0;e.noteOff.noteId=id;}
  require(events.addEvent(e)==kResultOk,"event insert");
 }
 void param(int id,double val,int offset=0){int32 idx=0;auto* q=changes.addParameterData(id,idx);require(q!=nullptr,"parameter queue");require(q->addPoint(offset,val,idx)==kResultOk,"point");}
 double run(){
  std::fill(f0.begin(),f0.end(),NAN);std::fill(f1.begin(),f1.end(),NAN);std::fill(d0.begin(),d0.end(),NAN);std::fill(d1.begin(),d1.end(),NAN);
  require(processor->process(data)==kResultOk,"process");
  double peak=0;
  for(int i=0;i<block;i++){
   double a=doubles?d0[i]:f0[i],b=channels==1?a:doubles?d1[i]:f1[i];
   require(std::isfinite(a)&&std::isfinite(b),"nonfinite output");
   require(std::abs(a)<=1.000001&&std::abs(b)<=1.000001,"out-of-range audio");
   require(a==b,"stereo mismatch");last[i]=a;peak=std::max(peak,std::abs(a));
  }
  require(peak==0?bus.silenceFlags==uint64((1<<channels)-1):bus.silenceFlags==0,"silence flags");
  events.clear();changes.clearQueue();calls++;return peak;
 }
 void silence(){for(int i=0;i<64;i++)run();require(run()==0,"stuck note");}
 void panic(){param(33,1);require(run()==0,"all sounds off");}
 Memory snapshot(){Memory s;require(component->getState(&s)==kResultOk,"getState");require(s.bytes.size()==264,"state size");s.pos=0;return s;}
 void restore(Memory& s){s.pos=0;require(component->setState(&s)==kResultOk,"setState");}
};
int main(int argc,char** argv){
 try{
  require(argc==2,"usage");HostApplication host;std::string error;auto module=VST3::Hosting::Module::create(argv[1],error);
  if(!module)throw std::runtime_error(error);auto& factory=module->getFactory();factory.setHostContext(&host);
  auto classes=factory.classInfos();auto it=std::find_if(classes.begin(),classes.end(),[](auto& c){return c.category()==kVstAudioEffectClass;});require(it!=classes.end(),"processor class");
  long long total=0;int count=0;
  for(auto c:bench::cases)for(int ch:{1,2})for(bool use64:{false,true}){
   Harness h(factory,it->ID(),host,c.rate,c.block,ch,use64);
   auto initial=h.snapshot();
   require(h.run()==0,"startup not silent");
   h.event(true,60,c.block/2);
   require(h.run()>1e-6,"note on silent");
   for(int i=0;i<c.block/2;i++)require(h.last[i]==0,"note before event offset");
   h.event(false,60,0);h.run();h.silence();
   for(int i=0;i<64;i++){
    const int n=48+i%25;h.event(true,n,0,i+1);h.event(true,n+1,c.block/4,100+i);h.event(false,n+1,c.block/2,100+i);h.event(false,n,3*c.block/4,i+1);h.run();
   }
   h.silence();
   h.event(true,60,0);require(h.run()>1e-6,"retrigger silent");h.param(32,1);h.run();h.silence();
   h.event(true,60,0);require(h.run()>1e-6,"retrigger after all notes off");h.panic();
   h.event(true,64,0);require(h.run()>1e-6,"retrigger after panic");
   for(int pass=0;pass<16;pass++){
    for(int id=0;id<32;id++){h.param(id,0,0);h.param(id,0.5,c.block/2);h.param(id,1,c.block-1);}
    h.run();
   }
   auto altered=h.snapshot();require(altered.bytes!=initial.bytes,"state never changed");
   h.restore(initial);require(h.snapshot().bytes==initial.bytes,"restore differs");
   Memory bad;bad.bytes={1,2,3};require(h.component->setState(&bad)!=kResultOk,"invalid state accepted");require(h.snapshot().bytes==initial.bytes,"invalid state modified state");
   h.panic();
   Harness fresh(factory,it->ID(),host,c.rate,c.block,ch,use64);fresh.restore(initial);
   require(fresh.snapshot().bytes==initial.bytes,"fresh restore differs");
   h.event(true,60,0);fresh.event(true,60,0);
   for(int j=0;j<8;j++){h.run();fresh.run();require(h.last==fresh.last,"fresh restored audio differs");}
   h.panic();fresh.panic();
   total+=h.calls+fresh.calls;count++;
   std::cout<<"LIFECYCLE_CASE,"<<c.rate<<','<<c.block<<','<<ch<<','<<(use64?64:32)<<",PASS\n";
  }
  std::cout<<"LIFECYCLE_PASS cases="<<count<<" callbacks="<<total<<"\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;
}
