// GPL-2.0-or-later. Test the registered AUv2 by Apple's audio API.
#include "BenchmarkCommon.h"
#include <AudioToolbox/AudioToolbox.h>
#include <string>
using namespace bench;
void ok(OSStatus rc,const char* msg){if(rc!=noErr)throw std::runtime_error(std::string(msg)+": "+std::to_string(rc));}
int main(){
 try{
  AudioComponentDescription desc{};desc.componentType=kAudioUnitType_MusicDevice;desc.componentSubType=0x5873796e;desc.componentManufacturer=0x50686f73;
  auto comp=AudioComponentFindNext(nullptr,&desc);require(comp!=nullptr,"AU registration");
  header();
  for(auto c:cases)for(int mode=0;mode<3;++mode){
   AudioUnit unit=nullptr;ok(AudioComponentInstanceNew(comp,&unit),"create AU");
   AudioStreamBasicDescription fmt{};fmt.mSampleRate=c.rate;fmt.mFormatID=kAudioFormatLinearPCM;fmt.mFormatFlags=kAudioFormatFlagIsFloat|kAudioFormatFlagIsPacked|kAudioFormatFlagIsNonInterleaved|kAudioFormatFlagsNativeEndian;
   fmt.mBytesPerPacket=fmt.mBytesPerFrame=sizeof(float);fmt.mFramesPerPacket=1;fmt.mChannelsPerFrame=2;fmt.mBitsPerChannel=32;
   ok(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Output,0,&fmt,sizeof(fmt)),"stream format");
   UInt32 frames=c.block;ok(AudioUnitSetProperty(unit,kAudioUnitProperty_MaximumFramesPerSlice,kAudioUnitScope_Global,0,&frames,sizeof(frames)),"max frames");
   ok(AudioUnitInitialize(unit),"initialize");
   AudioUnitParameterInfo info{};UInt32 infoSize=sizeof(info);
   if(mode==2)ok(AudioUnitGetProperty(unit,kAudioUnitProperty_ParameterInfo,kAudioUnitScope_Global,21,&info,&infoSize),"cutoff info");
   std::vector<float> l(c.block),r(c.block);
   struct Buffers{UInt32 mNumberBuffers;AudioBuffer mBuffers[2];} buffers{};
   buffers.mNumberBuffers=2;buffers.mBuffers[0]={1,UInt32(c.block*sizeof(float)),l.data()};buffers.mBuffers[1]={1,UInt32(c.block*sizeof(float)),r.data()};
   Stats stats;int warm=int(c.rate*.25/c.block),count=int(c.rate*10/c.block);stats.us.reserve(count);double cpu=0;
   AudioTimeStamp stamp{};stamp.mFlags=kAudioTimeStampSampleTimeValid;
   for(int b=-warm;b<count;++b){
    if(b==0)cpu=cpuSeconds();
    if(mode&&b==-warm)ok(MusicDeviceMIDIEvent(unit,0x90,60,127,0),"note on");
    if(mode==2){double v=.3+.65*(.5+.5*std::sin(b*.03));ok(AudioUnitSetParameter(unit,21,kAudioUnitScope_Global,0,info.minValue+v*(info.maxValue-info.minValue),0),"cutoff");}
    stamp.mSampleTime=double(b+warm)*c.block;AudioUnitRenderActionFlags flags=0;
    buffers.mBuffers[0].mData=l.data();buffers.mBuffers[1].mData=r.data();buffers.mBuffers[0].mDataByteSize=buffers.mBuffers[1].mDataByteSize=UInt32(c.block*sizeof(float));
    auto start=Clock::now();auto rc=AudioUnitRender(unit,&flags,&stamp,0,c.block,reinterpret_cast<AudioBufferList*>(&buffers));auto stop=Clock::now();
    ok(rc,"render");
    if(b>=0){stats.us.push_back(std::chrono::duration<double,std::micro>(stop-start).count());auto* a=static_cast<float*>(buffers.mBuffers[0].mData);auto* z=static_cast<float*>(buffers.mBuffers[1].mData);require(a&&z,"render buffers");for(int i=0;i<c.block;++i)stats.sample(a[i],z[i]);}
   }
   cpu=cpuSeconds()-cpu;stats.finish("AUv2",c,modes[mode],cpu);
   ok(AudioUnitUninitialize(unit),"uninitialize");ok(AudioComponentInstanceDispose(unit),"dispose");
  }
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;
}
