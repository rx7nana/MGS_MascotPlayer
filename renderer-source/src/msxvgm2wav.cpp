// v066 independent isolated candidate. Format handling written from the public VGM specification.
// Third-party emulator implementations remain unmodified under B/vendor/.
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <array>
#include <memory>
#include <iostream>
#include <stdexcept>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <cstring>
#include "emu2149.h"
#include "emu2413.h"
#include "emu2212.h"
#include "ay_shared.hpp"
namespace fs=std::filesystem;
static void require(bool b,const char*m){if(!b)throw std::runtime_error(m);}
static uint32_t le(const std::vector<uint8_t>&b,size_t p){require(p<=b.size()&&b.size()-p>=4,"truncated integer");return uint32_t(b[p])|uint32_t(b[p+1])<<8|uint32_t(b[p+2])<<16|uint32_t(b[p+3])<<24;}
enum class Chip:uint8_t{PSG,OPLL,SCC};
static const char* chipName(Chip c){return c==Chip::PSG?"PSG":c==Chip::OPLL?"OPLL":"SCC";}
struct ChipSpec{Chip kind;uint8_t instance;uint32_t clock;bool enhanced;};
struct RegisterWrite{Chip kind;uint8_t instance,command;uint16_t address;uint8_t value;};
struct Input{
 std::vector<uint8_t>b;size_t start=0,loop=0;uint32_t ver=0,ay=0,opll=0,scc=0,total=0;uint8_t aytype=0,flags=0;bool plus=false;double gain=1;
 ChipSpec chip(Chip k,uint8_t instance)const{return {k,instance,instance?0u:k==Chip::PSG?ay:k==Chip::OPLL?opll:scc,k==Chip::SCC&&plus};}
 explicit Input(const fs::path&p){
  auto n=fs::file_size(p);require(n>=64&&n<=256ull*1024*1024,"input size outside 64 bytes..256 MiB");b.resize(size_t(n));std::ifstream f(p,std::ios::binary);require(bool(f.read((char*)b.data(),b.size())),"input read failed");require(std::memcmp(b.data(),"Vgm ",4)==0,"not uncompressed VGM");require(uint64_t(le(b,4))+4==n,"EOF offset does not match file size");ver=le(b,8);require(ver>=0x100&&ver<=0x171,"unsupported VGM version");start=ver>=0x150?(le(b,0x34)?uint64_t(le(b,0x34))+0x34:0x40):0x40;require(start>=64&&start<b.size(),"invalid data start");
  auto field=[&](size_t o){return o+4<=start?le(b,o):0u;};opll=field(0x10);ay=field(0x74);scc=field(0x9c);plus=bool(scc&0x80000000);require(!plus||(scc&0x3fffffff),"invalid header SCC+ mode without clock");require(!(opll&0xc0000000)&&!(ay&0xc0000000)&&!(scc&0x40000000),"dual/variant chip unsupported");scc&=0x3fffffff;
  for(uint32_t c:{ay,opll,scc})require(c==0||(c>=100000&&c<=20000000),"clock outside supported range");require(ay||opll||scc,"no supported chip declared");
  // Clock fields of other families are rejected, even when no writes are encountered.
  for(size_t o:{0x0cu,0x2cu,0x30u,0x38u,0x40u,0x44u,0x48u,0x4cu,0x50u,0x54u,0x58u,0x5cu,0x60u,0x64u,0x68u,0x6cu,0x70u,0x80u,0x84u,0x88u,0x8cu,0x90u,0x98u,0xa0u,0xa4u,0xa8u,0xacu,0xb0u,0xb4u,0xb8u,0xc0u,0xc4u,0xc8u,0xccu,0xd0u,0xd8u,0xdcu,0xe0u})require(field(o)==0,"unsupported declared chip");
  require(field(0xbc)==0,"extra header not supported");if(ay&&start>0x79){aytype=b[0x78];flags=b[0x79];require(aytype==0||aytype==1||aytype==2||aytype==0x10,"AY variant unsupported");require(!(flags&~0x13),"AY Discrete/Raw/pan/reserved flags unsupported; not ignored");}
  if(start>0x7c){int v=b[0x7c];if(v>192)v-=256;if(v==-63)v=-64;gain=std::pow(2.0,v/32.0);}
  total=le(b,0x18);if(le(b,0x1c)){loop=uint64_t(le(b,0x1c))+0x1c;require(loop>=start&&loop<b.size(),"invalid loop offset");}
  if(le(b,0x14)){uint64_t g=uint64_t(le(b,0x14))+0x14;require(g+12<=b.size()&&std::memcmp(b.data()+g,"Gd3 ",4)==0,"bad GD3");require(le(b,g+8)%2==0&&uint64_t(le(b,g+8))<=b.size()-g-12,"bad GD3 length");}
 }
};
// Decode register addressing independently of whether a core exists.
static RegisterWrite decodeWrite(uint8_t c,const uint8_t*args){
 if(c==0xa0){uint8_t reg=args[0]&0x7f;require(reg<16,"invalid PSG register");return {Chip::PSG,uint8_t(args[0]>>7),c,reg,args[1]};}
 if(c==0x51||c==0xa1){require(args[0]<0x40,"invalid OPLL register");return {Chip::OPLL,uint8_t(c==0xa1),0x51,args[0],args[1]};}
 uint8_t port=args[0]&0x7f,reg=args[1];require(port<6,"invalid SCC port");
 require((port==0&&reg<128)||(port==1&&reg<10)||(port==2&&reg<5)||(port==3&&reg==0)||(port==4&&reg<160)||(port==5&&reg==0),"invalid SCC register");
 return {Chip::SCC,uint8_t(args[0]>>7),c,uint16_t(uint16_t(port)<<8|reg),args[2]};
}
static void cancellation();
struct Scan{uint64_t ticks=0,writes=0,commands=0,skips=0,blocks=0;std::array<std::array<uint64_t,2>,3> ignored{};std::array<uint64_t,3> applied{};bool loopSeen=false;};
template<class Wait,class Write>Scan scan(const Input&i,uint64_t cap,Wait wait,Write write){
 Scan s;size_t p=i.start;bool ended=false;
 auto need=[&](size_t n){require(n<=i.b.size()-p,"truncated command");};
 while(p<i.b.size()){
  size_t offset=p;if(p==i.loop)s.loopSeen=true;uint8_t c=i.b[p++];s.commands++;if((s.commands&4095)==0)cancellation();uint32_t n=0;
  if(c==0x66){ended=true;break;}
  if(c==0x00)continue; // Public VGM NOP: one byte, no time or core-state change.
  if(c==0x61){need(2);n=i.b[p]|uint32_t(i.b[p+1])<<8;p+=2;}
  else if(c==0x62)n=735;
  else if(c==0x63)n=882;
  else if(c>=0x70&&c<=0x7f)n=(c&15)+1;
  else if(c==0xa0||c==0x51||c==0xa1||c==0xd2){
   const size_t length=c==0xd2?3:2;need(length);RegisterWrite event;
   try{event=decodeWrite(c,i.b.data()+p);}catch(const std::exception&e){throw std::runtime_error(std::string(e.what())+"; bytePosition="+std::to_string(offset)+" command="+std::to_string(c));}
   p+=length;auto spec=i.chip(event.kind,event.instance);
   if(!spec.clock){++s.ignored[size_t(event.kind)][event.instance];}
   else{require(event.kind!=Chip::SCC||(event.address>>8)!=4||spec.enhanced,"invalid SCC register/mode");write(s.ticks,s.writes,event.command,event.address,event.value,offset);++s.writes;++s.applied[size_t(event.kind)];}
  }
  else if(c==0x67){need(6);require(i.b[p++]==0x66,"bad data block marker");uint8_t type=i.b[p++];uint32_t len=le(i.b,p);p+=4;require(!(len&0x80000000)&&len<=16u*1024*1024,"data block size limit");need(len);require(type<0x40,"compressed/table/ROM/RAM blocks outside MSX PoC scope");p+=len;s.blocks++;}
  else{size_t skip=0;if(c>=0x32&&c<=0x3e)skip=1;else if(c>=0x40&&c<=0x4e)skip=i.ver<0x161?1:2;else if((c>=0xc9&&c<=0xcf)||(c>=0xd7&&c<=0xdf))skip=3;else if(c>=0xe2)skip=4;else throw std::runtime_error("unsupported/unknown command at byte "+std::to_string(offset)+": "+std::to_string(c));need(skip);p+=skip;s.skips++;}
  if(n){require(s.ticks<=cap&&n<=cap-s.ticks,"output duration limit");s.ticks+=n;wait(s.ticks);}
 }
 require(ended,"end command missing");require(!i.loop||s.loopSeen,"loop offset not on executed command boundary");require(!i.total||i.total==s.ticks,"header sample count mismatch");return s;
}

static volatile LONG cancelled=0;
static fs::path cancelFile;
static BOOL WINAPI ctrl(DWORD c){if(c==CTRL_C_EVENT||c==CTRL_BREAK_EVENT||c==CTRL_CLOSE_EVENT){InterlockedExchange(&cancelled,1);return TRUE;}return FALSE;}
static void cancellation(){if(cancelled||(!cancelFile.empty()&&fs::exists(cancelFile)))throw std::runtime_error("cancelled");}
struct LiveWav {
 HANDLE h=INVALID_HANDLE_VALUE;fs::path p;bool complete=false;
 explicit LiveWav(const fs::path&path):p(path){h=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);require(h!=INVALID_HANDLE_VALUE,"cannot create new WAV; existing files preserved");}
 void write(const char*data,size_t n){DWORD done=0;require(n<=0xffffffffu&&WriteFile(h,data,DWORD(n),&done,nullptr)&&done==n,"WAV write failed");}
 // WriteFile has no userspace stream buffer: readers see each appended block.
 // Physical disk synchronization is done once on successful completion.
 void flush(){}
 void seekp(uint64_t n){LARGE_INTEGER pos;pos.QuadPart=n;require(SetFilePointerEx(h,pos,nullptr,FILE_BEGIN)!=0,"WAV seek failed");}
 void finish(){require(FlushFileBuffers(h)!=0,"WAV final flush failed");require(CloseHandle(h)!=0,"WAV close failed");h=INVALID_HANDLE_VALUE;complete=true;}
 ~LiveWav(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);if(!complete){std::error_code e;fs::remove(p,e);}}
};
static void u16(LiveWav&f,uint16_t v){char a[2]={char(v),char(v>>8)};f.write(a,2);}
static void u32(LiveWav&f,uint32_t v){u16(f,uint16_t(v));u16(f,uint16_t(v>>16));}
struct ChipRuntime{ChipSpec spec;bool created=false;bool supported=true;uint64_t writes=0,nonzeroSamples=0;};
struct SoundBank{
 const Input&i;std::array<ChipRuntime,3>chips;uint64_t frame=0,eventTick=0;
 std::unique_ptr<PSG,decltype(&PSG_delete)>p{nullptr,PSG_delete};
 std::unique_ptr<OPLL,decltype(&OPLL_delete)>o{nullptr,OPLL_delete};
 std::unique_ptr<SCC,decltype(&SCC_delete)>s{nullptr,SCC_delete};std::unique_ptr<SharedAY>shared;
 SoundBank(const Input&input,uint32_t rate):i(input){
  for(size_t n=0;n<3;++n)chips[n].spec=i.chip(Chip(n),0);
  p.reset(i.ay?PSG_new(i.ay,rate):nullptr);o.reset(i.opll?OPLL_new(i.opll,rate):nullptr);s.reset(i.scc?SCC_new(i.scc*2,rate):nullptr);
  require((!i.ay||p)&&(!i.opll||o)&&(!i.scc||s),"core allocation failed");
  if(p){PSG_setVolumeMode(p.get(),i.aytype==0x10?1:2);PSG_setClockDivider(p.get(),i.aytype==0x10&&bool(i.flags&0x10));PSG_reset(p.get());PSG_setQuality(p.get(),1);if(i.flags&2){PSG_setRate(p.get(),i.ay);PSG_setQuality(p.get(),0);}}
  if(o){OPLL_reset(o.get());OPLL_resetPatch(o.get(),0);}
  if(s){SCC_reset(s.get());SCC_set_type(s.get(),i.plus?SCC_ENHANCED:SCC_STANDARD);SCC_writeReg(s.get(),0xe0,i.plus?1:0);SCC_set_quality(s.get(),0);}
  if(p&&(i.flags&2))shared=std::make_unique<SharedAY>(i.aytype==0x10,i.ay,rate);
  chips[0].created=bool(p);chips[1].created=bool(o);chips[2].created=bool(s);
 }
 double sample(bool balanced){
  double pv=p?(shared?shared->sample(*p):PSG_calc(p.get())):0;double ov=o?OPLL_calc(o.get()):0;double sv=s?SCC_calc(s.get()):0;
  if(pv!=0)++chips[0].nonzeroSamples;if(ov!=0)++chips[1].nonzeroSamples;if(sv!=0)++chips[2].nonzeroSamples;++frame;
  return (balanced?(2*pv+4*ov+4*sv)*0.25:pv+ov+sv)*i.gain;
 }
 void apply(uint64_t tick,uint8_t cmd,uint16_t a,uint8_t d){eventTick=tick;
  if(cmd==0xa0){PSG_writeReg(p.get(),a,d);++chips[0].writes;}
  else if(cmd==0x51){OPLL_writeReg(o.get(),a,d);++chips[1].writes;}
  else{uint8_t port=a>>8,reg=a&255;uint32_t mapped=port==1?0xc0+reg:port==2?0xd0+reg:port==3?0xe1:port==5?0xe2:reg;SCC_writeReg(s.get(),mapped,d);if(port==0&&i.plus&&reg>=0x60&&reg<0x80)SCC_writeReg(s.get(),reg+0x20,d);++chips[2].writes;}
 }
};
// RC low-pass on the final generated mix; matches libkss RCF recurrence.
// One persistent state per output channel, reset only for a new conversion.
struct RcLowPass {
 double a; std::array<double,2> y{};
 explicit RcLowPass(uint32_t rate):a(1.0/3870.0/(15.0/1.0e9)/rate){require(a>0&&a<1,"LPF coefficient outside stable range");}
 double apply(double x,size_t channel=0){require(channel<y.size(),"LPF channel invalid");y[channel]+=a*(x-y[channel]);return std::trunc(y[channel]);}
};
int wmain(int argc,wchar_t**argv){try{
 SetConsoleCtrlHandler(ctrl,TRUE);
 fs::path input,output,trace;bool balanced=false,lpf=false;uint32_t rate=44100,maxSeconds=7200;std::vector<std::wstring>pos;
 for(int a=1;a<argc;a++){std::wstring arg=argv[a];if(arg==L"--") {while(++a<argc)pos.push_back(argv[a]);break;}if(arg.rfind(L"--",0)==0){require(a+1<argc,"option needs value");std::wstring val=argv[++a];size_t used=0;if(arg==L"--trace"){trace=val;continue;}if(arg==L"--cancel-file"){cancelFile=val;continue;}if(arg==L"--mix"){require(val==L"legacy"||val==L"balanced","mix must be legacy or balanced");balanced=val==L"balanced";continue;}auto n=std::stoul(val,&used);require(used==val.size(),"invalid integer option");if(arg==L"--lpf"){require(n<=1,"lpf must be 0 or 1");lpf=n!=0;}else if(arg==L"--rate"||arg==L"--samplerate"){require(n==44100||n==48000,"rate must be 44100 or 48000");rate=uint32_t(n);}else if(arg==L"--loops")require(n==1,"PoC renders exactly one pass");else if(arg==L"--fade")require(n==0,"fade delegated to player");else if(arg==L"--bps")require(n==16,"PCM16 only");else if(arg==L"--max-seconds"){require(n>=1&&n<=7200,"duration cap 1..7200 seconds");maxSeconds=uint32_t(n);}else throw std::runtime_error("unknown option");}else pos.push_back(arg);}
 require(pos.size()==2,"usage: msxvgm2wav.exe [--rate 44100|48000 --loops 1 --fade 0 --trace FILE] input.vgm output.wav");input=pos[0];output=pos[1];require(!fs::exists(output),"output already exists; refusing overwrite");cancellation();Input i(input);uint64_t cap=uint64_t(maxSeconds)*44100;auto check=scan(i,cap,[](uint64_t){cancellation();},[](auto...){ });cancellation();uint64_t frames=check.ticks*rate/44100;require(frames<=(0xffffffffull-36)/2,"RIFF size limit");
 SoundBank bank(i,rate);RcLowPass rc(rate);
 cancellation();LiveWav wav(output);wav.write("RIFF",4);u32(wav,36+uint32_t(frames*2));wav.write("WAVEfmt ",8);u32(wav,16);u16(wav,1);u16(wav,1);u32(wav,rate);u32(wav,rate*2);u16(wav,2);u16(wav,16);wav.write("data",4);u32(wav,uint32_t(frames*2));wav.flush();
 std::ofstream log;if(!trace.empty()){require(!fs::exists(trace),"trace exists");log.open(trace);require(bool(log),"trace open failed");log<<"tick,ordinal,command,register,value,offset\n";}
 std::array<int16_t,4096>block{};size_t used=0;uint64_t generated=0,clipped=0;
 auto flush=[&](){if(used){wav.write((char*)block.data(),used*2);wav.flush();cancellation();used=0;}};
 scan(i,cap,[&](uint64_t tick){uint64_t target=tick*rate/44100;while(generated<target){double mixed=bank.sample(balanced);if(lpf)mixed=rc.apply(mixed);if(mixed>32767||mixed<-32768)clipped++;block[used++]=int16_t(std::clamp(mixed,-32768.0,32767.0));generated++;if(used==block.size())flush();}},[&](uint64_t tick,uint64_t ord,uint8_t cmd,uint16_t a,uint8_t d,size_t off){if(log)log<<tick<<','<<ord<<','<<unsigned(cmd)<<','<<a<<','<<unsigned(d)<<','<<off<<'\n';bank.apply(tick,cmd,a,d);});flush();
 require(generated==frames,"frame count mismatch");wav.seekp(4);u32(wav,36+uint32_t(generated*2));wav.seekp(40);u32(wav,uint32_t(generated*2));wav.finish();
 uint64_t ignored=0;for(const auto&counts:check.ignored)ignored+=counts[0]+counts[1];
 std::cerr<<"MSXVGM_RESULT {\"version\":1,\"renderKind\":\""<<(ignored?"compatibility":"normal")<<"\",\"ignoredUndeclaredWrites\":{";
 for(size_t n=0;n<3;++n){if(n)std::cerr<<',';std::cerr<<'\"'<<chipName(Chip(n))<<"\":"<<(check.ignored[n][0]+check.ignored[n][1]);}
 std::cerr<<"},\"ignoredByInstance\":[";for(size_t n=0;n<3;++n){if(n)std::cerr<<',';std::cerr<<'['<<check.ignored[n][0]<<','<<check.ignored[n][1]<<']';}std::cerr<<"],\"chips\":[";
 for(size_t n=0;n<3;++n){if(n)std::cerr<<',';const auto&ch=bank.chips[n];std::cerr<<"{\"name\":\""<<chipName(Chip(n))<<"\",\"clock\":"<<ch.spec.clock<<",\"instance\":0,\"coreCreated\":"<<(ch.created?"true":"false")<<",\"writes\":"<<ch.writes<<",\"nonzeroSamples\":"<<ch.nonzeroSamples<<'}';}std::cerr<<"]}\n";
 std::cout<<"{\"ticks\":"<<check.ticks<<",\"frames\":"<<frames<<",\"rate\":"<<rate<<",\"channels\":1,\"writes\":"<<check.writes<<",\"reserved_skipped\":"<<check.skips<<",\"blocks_skipped\":"<<check.blocks<<",\"clipped_samples\":"<<clipped<<",\"input_bytes\":"<<i.b.size()<<",\"scc_plus\":"<<(i.plus?"true":"false")<<"}\n";return 0;
 }catch(const std::exception&e){std::cerr<<"msxvgm2wav: "<<e.what()<<"\n";return std::string(e.what())=="cancelled"?3:2;}}
