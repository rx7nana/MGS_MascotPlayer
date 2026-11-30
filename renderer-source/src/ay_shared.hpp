#pragma once
// Shared-load resistance parameters/model: MAME ay8910.cpp, Couriersud,
// BSD-3-Clause. See licenses/ay-shared-BSD.txt. Adapter authored for v066.
// No libvgm/VGMPlay implementation is used. Emulator cores are unchanged.
#include <array>
#include <vector>
#include <algorithm>
#include <cstdint>
#include "emu2149.h"
struct SharedAY {
 bool ym; uint64_t phase=0; uint32_t clock,rate;
 std::vector<float> lut;
 static constexpr double ay[16]={15950,15350,15090,14760,14275,13620,12890,11370,10600,8590,7190,5985,4820,3945,3017,2345};
 static constexpr double yf[16]={73770,37586,27458,21451,15864,12371,8922,6796,4763,3521,2403,1737,1123,762,438,251};
 static constexpr double ye[32]={103350,73770,52657,37586,32125,27458,24269,21451,18447,15864,14009,12371,10506,8922,7787,6796,5689,4763,4095,3521,2909,2403,2043,1737,1397,1123,925,762,578,438,332,251};
 explicit SharedAY(bool isYm,uint32_t clk,uint32_t hz):ym(isYm),clock(clk),rate(hz),lut(262144){
  double lo=1,hi=0;
  for(unsigned key=0;key<lut.size();++key){
   unsigned env=key>>15,n=0;double source=0;
   for(unsigned ch=0;ch<3;ch++){
    bool e=bool(env&(1u<<ch));unsigned level=(key>>(5*ch))&31;
    if(!ym)level=std::min(level,15u);else if(!e)level=std::min(level,15u);
    n+=ym||e||level!=0;source+=1.0/(ym?(e?ye[level]:yf[level]):ay[level]);
   }
   source+=n/(ym?630.0:800000.0);
   double value=source/(source+3.0/(ym?801.0:8000000.0)+1.0/1000.0);
   lut[key]=float(value);lo=std::min(lo,value);hi=std::max(hi,value);
  }
  // Fixed normalization of physical shared-load voltage, not per-file normalization.
  // One PSG receives the same maximum budget as the legacy three-channel core.
  for(float&v:lut)v=float((v-lo)/(hi-lo)*12240.0);
 }
 unsigned index(const PSG&p)const{
  unsigned key=0;bool noise=bool(p.noise_seed&1);
  for(unsigned ch=0;ch<3;ch++){
   bool e=bool(p.volume[ch]&32);
   bool gate=(p.tmask[ch]||p.edge[ch])&&(p.nmask[ch]||noise)&&!(p.mask&PSG_MASK_CH(ch));
   unsigned level=gate?(e?(ym?p.env_ptr:p.env_ptr>>1):((p.volume[ch]&31)>>1)):0;
   key|=level<<(5*ch);key|=unsigned(e)<<(15+ch);
  }
  return key;
 }
 double sample(PSG&p){
  // emu2149 quality=0 at rate=master clock has an exact 1/8 (or 1/16) step.
  // Average every master-clock gate state, with rational output-rate accumulation.
  // Mixing is performed BEFORE averaging, so nonlinearity is not applied to filtered channels.
  phase+=clock;uint64_t count=phase/rate;phase%=rate;double sum=0;
  for(uint64_t n=0;n<count;n++){PSG_calc(&p);sum+=lut[index(p)];}
  return count?sum/count:lut[index(p)];
 }
};
