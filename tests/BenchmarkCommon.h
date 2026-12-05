// GPL-2.0-or-later. Single-threaded realtime callback benchmark.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <sys/resource.h>
#endif
namespace bench {
inline void require(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
using Clock=std::chrono::steady_clock;
inline double cpuSeconds(){
#ifdef _WIN32
 FILETIME c,e,k,u; require(GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u)!=0,"GetProcessTimes");
 auto s=[](FILETIME t){return ((double)t.dwHighDateTime*4294967296.0+t.dwLowDateTime)*1e-7;};return s(k)+s(u);
#else
 rusage a{}; require(getrusage(RUSAGE_SELF,&a)==0,"getrusage");
 return a.ru_utime.tv_sec+a.ru_stime.tv_sec+1e-6*(a.ru_utime.tv_usec+a.ru_stime.tv_usec);
#endif
}
struct Case {double rate;int block;};
constexpr Case cases[]={{44100,64},{48000,128},{48000,512},{96000,256}};
constexpr const char* modes[]={"idle","held","automation"};
inline void header(){std::cout<<"format,rate,block,mode,callbacks,audio_seconds,process_cpu_pct,callback_mean_pct,callback_p99_pct,callback_max_pct,deadline_misses,rms\n";}
struct Stats {
 std::vector<double> us; double energy=0;size_t samples=0;
 void sample(float l,float r){require(std::isfinite(l)&&std::isfinite(r),"nonfinite output");energy+=double(l)*l+double(r)*r;samples+=2;}
 void finish(const char* format,Case c,const char* mode,double cpu){
  require(samples>0&&!us.empty(),"empty measurement");
  double rms=std::sqrt(energy/samples); require(std::string(mode)=="idle"?rms==0:rms>1e-5,"unexpected audio level");
  double deadline=1e6*c.block/c.rate,total=0;size_t misses=0;
  for(double v:us){total+=v;misses+=v>deadline;}
  std::sort(us.begin(),us.end());double sec=us.size()*c.block/c.rate;
  std::cout<<format<<','<<c.rate<<','<<c.block<<','<<mode<<','<<us.size()<<','<<sec<<','<<100*cpu/sec<<','<<100*total/us.size()/deadline<<','<<100*us[size_t((us.size()-1)*.99)]/deadline<<','<<100*us.back()/deadline<<','<<misses<<','<<rms<<'\n';
 }
};
}
