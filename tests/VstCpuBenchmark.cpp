// GPL-2.0-or-later. Load actual built VST3 using SDK hosting.
#include "BenchmarkCommon.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include <string>
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace bench;
int main(int argc,char** argv){
 try{
  require(argc==2,"usage: xsynth_vst_cpu <bundle path>");
  HostApplication host;std::string error;auto module=VST3::Hosting::Module::create(argv[1],error);
  if(!module)throw std::runtime_error(error);
  auto& factory=module->getFactory();factory.setHostContext(&host);
  auto classes=factory.classInfos();auto it=std::find_if(classes.begin(),classes.end(),[](auto& c){return c.category()==kVstAudioEffectClass;});
  require(it!=classes.end(),"processor class");
  header();
  for(auto c:cases)for(int mode=0;mode<3;++mode){
   auto component=factory.createInstance<IComponent>(it->ID());
   require(bool(component),"instance");
   require(component->initialize(&host)==kResultOk,"initialize");
   IAudioProcessor* raw=nullptr;
   require(component->queryInterface(IAudioProcessor::iid.toTUID(),reinterpret_cast<void**>(&raw))==kResultOk,"audio interface");
   auto processor=owned(raw);
   ProcessSetup setup{};setup.processMode=kRealtime;setup.symbolicSampleSize=kSample32;setup.maxSamplesPerBlock=c.block;setup.sampleRate=c.rate;
   SpeakerArrangement arrangement=SpeakerArr::kStereo;
   require(processor->setBusArrangements(nullptr,0,&arrangement,1)==kResultOk,"stereo");
   require(processor->setupProcessing(setup)==kResultOk,"setup");
   require(component->activateBus(kAudio,kOutput,0,true)==kResultOk,"audio bus");
   require(component->activateBus(kEvent,kInput,0,true)==kResultOk,"event bus");
   require(component->setActive(true)==kResultOk,"active");
   require(processor->setProcessing(true)==kResultOk,"processing");
   std::vector<float> l(c.block),r(c.block);float* channels[]={l.data(),r.data()};
   AudioBusBuffers bus{};bus.numChannels=2;bus.channelBuffers32=channels;
   EventList events(4);ParameterChanges changes(2);
   ProcessData data{};data.processMode=kRealtime;data.symbolicSampleSize=kSample32;data.numSamples=c.block;data.numOutputs=1;data.outputs=&bus;data.inputEvents=&events;data.inputParameterChanges=&changes;
   Stats stats;int warm=int(c.rate*.25/c.block),count=int(c.rate*10/c.block);
   stats.us.reserve(count);
   double cpu=0;
   for(int b=-warm;b<count;++b){
    if(b==0)cpu=cpuSeconds();
    events.clear();changes.clearQueue();
    if(mode&&b==-warm){Event e{};e.type=Event::kNoteOnEvent;e.noteOn.pitch=60;e.noteOn.velocity=1;e.noteOn.noteId=1;require(events.addEvent(e)==kResultOk,"note");}
    if(mode==2){int32 index=0;auto* q=changes.addParameterData(21,index);q->addPoint(0,.3+.65*(.5+.5*std::sin(b*.03)),index);}
    auto start=Clock::now();auto result=processor->process(data);auto stop=Clock::now();
    require(result==kResultOk,"process");
    if(b>=0){stats.us.push_back(std::chrono::duration<double,std::micro>(stop-start).count());for(int i=0;i<c.block;++i)stats.sample(l[i],r[i]);}
   }
   cpu=cpuSeconds()-cpu;stats.finish("VST3",c,modes[mode],cpu);
   require(processor->setProcessing(false)==kResultOk,"stop");require(component->setActive(false)==kResultOk,"deactivate");
   processor=nullptr;require(component->terminate()==kResultOk,"terminate");
  }
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;
}
