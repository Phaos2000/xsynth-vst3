// Exercise the exact released Audio Unit through Apple's host API.
#include "BenchmarkCommon.h"
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <string>
using namespace bench;
void ok(OSStatus rc,const char* msg){if(rc!=noErr)throw std::runtime_error(std::string(msg)+": "+std::to_string(rc));}
struct Harness{
 AudioUnit unit=nullptr;double rate;int block;std::vector<float> l,r;AudioTimeStamp stamp{};
 struct Buffers{UInt32 mNumberBuffers;AudioBuffer mBuffers[2];} buffers{};
 long long calls=0;
 Harness(AudioComponent comp,double sr,int bs):rate(sr),block(bs),l(bs),r(bs){
  ok(AudioComponentInstanceNew(comp,&unit),"create AU");
  AudioStreamBasicDescription fmt{};fmt.mSampleRate=rate;fmt.mFormatID=kAudioFormatLinearPCM;fmt.mFormatFlags=kAudioFormatFlagIsFloat|kAudioFormatFlagIsPacked|kAudioFormatFlagIsNonInterleaved|kAudioFormatFlagsNativeEndian;
  fmt.mBytesPerPacket=fmt.mBytesPerFrame=sizeof(float);fmt.mFramesPerPacket=1;fmt.mChannelsPerFrame=2;fmt.mBitsPerChannel=32;
  ok(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Output,0,&fmt,sizeof(fmt)),"stream format");
  UInt32 frames=block;ok(AudioUnitSetProperty(unit,kAudioUnitProperty_MaximumFramesPerSlice,kAudioUnitScope_Global,0,&frames,sizeof(frames)),"max frames");
  ok(AudioUnitInitialize(unit),"initialize");
  buffers.mNumberBuffers=2;buffers.mBuffers[0]={1,UInt32(block*sizeof(float)),l.data()};buffers.mBuffers[1]={1,UInt32(block*sizeof(float)),r.data()};
  stamp.mFlags=kAudioTimeStampSampleTimeValid;
 }
 ~Harness(){if(unit){AudioUnitUninitialize(unit);AudioComponentInstanceDispose(unit);}}
 void midi(UInt32 status,UInt32 a,UInt32 b,UInt32 offset=0){ok(MusicDeviceMIDIEvent(unit,status,a,b,offset),"MIDI event");}
 double run(){
  buffers.mBuffers[0].mData=l.data();buffers.mBuffers[1].mData=r.data();
  buffers.mBuffers[0].mDataByteSize=buffers.mBuffers[1].mDataByteSize=UInt32(block*sizeof(float));
  std::fill(l.begin(),l.end(),NAN);std::fill(r.begin(),r.end(),NAN);
  AudioUnitRenderActionFlags flags=0;
  ok(AudioUnitRender(unit,&flags,&stamp,0,block,reinterpret_cast<AudioBufferList*>(&buffers)),"render");
  stamp.mSampleTime+=block;calls++;
  float* a=static_cast<float*>(buffers.mBuffers[0].mData);float* b=static_cast<float*>(buffers.mBuffers[1].mData);
  require(a&&b,"render buffers");double peak=0;
  for(int i=0;i<block;i++){require(std::isfinite(a[i])&&std::isfinite(b[i]),"nonfinite");require(std::abs(a[i])<=1.000001&&std::abs(b[i])<=1.000001,"range");require(a[i]==b[i],"stereo mismatch");peak=std::max(peak,std::abs(double(a[i])));}
  return peak;
 }
 void silence(){for(int i=0;i<64;i++)run();require(run()==0,"stuck note");}
 AudioUnitParameterInfo paramInfo(AudioUnitParameterID id){AudioUnitParameterInfo info{};UInt32 n=sizeof(info);ok(AudioUnitGetProperty(unit,kAudioUnitProperty_ParameterInfo,kAudioUnitScope_Global,id,&info,&n),"parameter info");return info;}
 void param(AudioUnitParameterID id,double norm){auto info=paramInfo(id);ok(AudioUnitSetParameter(unit,id,kAudioUnitScope_Global,0,info.minValue+norm*(info.maxValue-info.minValue),0),"set parameter");}
 float get(AudioUnitParameterID id){AudioUnitParameterValue v=0;ok(AudioUnitGetParameter(unit,id,kAudioUnitScope_Global,0,&v),"get parameter");return v;}
 CFPropertyListRef snapshot(){CFPropertyListRef result=nullptr;UInt32 size=sizeof(result);ok(AudioUnitGetProperty(unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&result,&size),"get class info");require(result!=nullptr,"empty class info");return result;}
 void restore(CFPropertyListRef value){ok(AudioUnitSetProperty(unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&value,sizeof(value)),"restore class info");}
};
int main(){
 try{
  AudioComponentDescription d{};d.componentType=kAudioUnitType_MusicDevice;d.componentSubType=0x5873796e;d.componentManufacturer=0x50686f73;
  auto comp=AudioComponentFindNext(nullptr,&d);require(comp!=nullptr,"registration");
  long long total=0;int count=0;
  for(auto c:cases){
   Harness h(comp,c.rate,c.block);
   auto saved=h.snapshot();std::vector<float> defaults;for(int id=0;id<32;id++)defaults.push_back(h.get(id));require(h.run()==0,"startup not silent");
   h.midi(0x90,60,127,c.block/2);require(h.run()>1e-6,"note on silent");
   auto* a=static_cast<float*>(h.buffers.mBuffers[0].mData);
   for(int i=0;i<c.block/2;i++)require(a[i]==0,"note before event offset");
   h.midi(0x80,60,0);h.run();h.silence();
   for(int i=0;i<64;i++){
    int n=48+i%25;h.midi(0x90,n,116);h.midi(0x90,n+1,116,c.block/4);h.midi(0x80,n+1,0,c.block/2);h.midi(0x80,n,0,3*c.block/4);h.run();
   }
   h.silence();h.midi(0x90,60,127);require(h.run()>1e-6,"retrigger silent");
   h.midi(0xB0,123,0);h.run();h.silence();
   h.midi(0x90,60,127);require(h.run()>1e-6,"retrigger after all notes off");h.midi(0xB0,120,0);require(h.run()==0,"all sounds off");
   h.midi(0x90,64,127);require(h.run()>1e-6,"retrigger after panic");
   for(int pass=0;pass<12;pass++){for(int id=0;id<32;id++)h.param(id,double(pass%3)/2);h.run();}
   auto altered=h.get(21);h.param(21,.3);h.run();require(h.get(21)!=altered,"parameter failed to change");
   h.restore(saved);h.run();
   Harness fresh(comp,c.rate,c.block);fresh.restore(saved);fresh.run();
   for(int id=0;id<32;id++){require(std::abs(h.get(id)-defaults[id])<1e-4,"restored parameter differs from default");require(std::abs(fresh.get(id)-defaults[id])<1e-4,"fresh restored parameter differs");}
   CFRelease(saved);h.midi(0xB0,120,0);require(h.run()==0,"old instance panic");fresh.midi(0xB0,120,0);require(fresh.run()==0,"fresh instance panic");
   h.midi(0x90,60,127);fresh.midi(0x90,60,127);
   for(int i=0;i<8;i++){h.run();fresh.run();auto* a=static_cast<float*>(h.buffers.mBuffers[0].mData);auto* b=static_cast<float*>(fresh.buffers.mBuffers[0].mData);for(int j=0;j<c.block;j++)require(a[j]==b[j],"fresh restored audio differs");}
   h.midi(0xB0,120,0);h.run();fresh.midi(0xB0,120,0);fresh.run();
   total+=h.calls+fresh.calls;count++;std::cout<<"AU_LIFECYCLE_CASE,"<<c.rate<<','<<c.block<<",PASS\n";
  }
  std::cout<<"AU_LIFECYCLE_PASS cases="<<count<<" callbacks="<<total<<"\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;
}
