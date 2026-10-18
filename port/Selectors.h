// GPL-2.0-or-later. Faithful editor choices only; no new synth parameters.
#pragma once
#include "Core.h"
namespace xs::selector {
inline constexpr const char *Waves[]={"SIN","TRI","SAW+","SAW-","SQR","PUL"};
inline constexpr const char *OnOff[]={"OFF","ON"};
inline constexpr const char *Slopes[]={"12 dB/oct","24 dB/oct"};
constexpr int count(int id){return id>=24&&id<27?6:id>=27&&id<30?2:0;}
inline int index(int id,double value){return int(std::round(std::clamp(value,0.,1.)*(count(id)-1)));}
inline double value(int id,int item){return double(std::clamp(item,0,count(id)-1))/(count(id)-1);}
inline const char *label(int id,int item){return (id<27?Waves:id==28?Slopes:OnOff)[item];}
inline double next(int id,double current,int direction,bool wrap){int n=count(id),k=index(id,current)+direction;return value(id,wrap?(k+n)%n:std::clamp(k,0,n-1));}
}
