#pragma once
#include "renderer-identity.hpp"
// Owned VGM external-process adapter. No emulation or third-party renderer code.
namespace v049 {
namespace fs=std::filesystem;
using json=nlohmann::json;

// Filesystem diagnostics may use the Windows ANSI code page; JSON requires UTF-8.
inline std::string errorUtf8(const char* text){
 std::string s=text?text:"VGM I/O error";
 if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0)>0)return s;
 int n=MultiByteToWideChar(CP_ACP,0,s.data(),int(s.size()),nullptr,0);if(n<=0)return "VGM I/O error";
 std::wstring w(n,L'\0');MultiByteToWideChar(CP_ACP,0,s.data(),int(s.size()),w.data(),n);
 n=WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);if(n<=0)return "VGM I/O error";
 std::string out(n,'\0');WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),out.data(),n,nullptr,nullptr);return out;
}

inline uint32_t u32(const unsigned char*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint16_t u16(const unsigned char*p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
struct Wave {
 fs::path path;uint64_t offset=0,bytes=0,sourceFrames=0,frames=0,available=0;uint32_t rate=0,channels=0;bool final=false;HANDLE handle=INVALID_HANDLE_VALUE;
 std::vector<unsigned char> raw(uint64_t at,size_t n){if(n>262144)throw std::runtime_error("WAV block limit");std::vector<unsigned char>b(n);LARGE_INTEGER p;p.QuadPart=at;if(!SetFilePointerEx(handle,p,nullptr,FILE_BEGIN))throw std::runtime_error("WAV seek failed");DWORD got=0;if(n&&!ReadFile(handle,b.data(),DWORD(n),&got,nullptr))throw std::runtime_error("WAV read failed");b.resize(got);return b;}
 explicit Wave(fs::path p,bool live=false):path(p){
  handle=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);if(handle==INVALID_HANDLE_VALUE)throw std::runtime_error("WAV_PENDING");
  try{auto size=fs::file_size(p);auto h=raw(0,std::min<uint64_t>(size,65536));if(h.size()<12)throw std::runtime_error("WAV_PENDING");if(std::string((char*)h.data(),4)!="RIFF"||std::string((char*)h.data()+8,4)!="WAVE")throw std::runtime_error("WAV RIFF format invalid");if(!live&&uint64_t(u32(h.data()+4))+8!=size)throw std::runtime_error("WAV final RIFF size invalid");bool fmt=false,data=false;uint64_t at=12;
  while(at+8<=size){auto c=raw(at,8);if(c.size()<8)throw std::runtime_error("WAV_PENDING");uint64_t n=u32(c.data()+4),body=at+8;auto name=std::string((char*)c.data(),4);
   if(name=="fmt "){if(fmt||n<16||n>4096)throw std::runtime_error("WAV fmt invalid");auto b=raw(body,n);if(b.size()<n)throw std::runtime_error("WAV_PENDING");auto tag=u16(b.data());channels=u16(b.data()+2);rate=u32(b.data()+4);if((channels!=1&&channels!=2)||(rate!=44100&&rate!=48000)||u16(b.data()+14)!=16||u16(b.data()+12)!=channels*2||u32(b.data()+8)!=rate*channels*2)throw std::runtime_error("WAV PCM format invalid");if(tag==0xfffe){const unsigned char guid[]={1,0,0,0,0,0,16,0,128,0,0,170,0,56,155,113};if(n<40||u16(b.data()+16)<22||u16(b.data()+18)!=16||!std::equal(guid,guid+16,b.data()+24))throw std::runtime_error("WAV extensible invalid");auto mask=u32(b.data()+20);if(mask&&mask!=(channels==1?4u:3u))throw std::runtime_error("WAV channels invalid");}else if(tag!=1)throw std::runtime_error("WAV non PCM");fmt=true;}
   if(name=="data"){if(!fmt||data)throw std::runtime_error("WAV data invalid");if(!n||n==0xffffffff)throw std::runtime_error(live?"WAV_PENDING":"WAV unresolved length");offset=body;bytes=n;data=true;if(live)break;}
   if(body+n>size)throw std::runtime_error(live?"WAV_PENDING":"WAV incomplete");at=body+n+(n&1);if(!data&&at>65536)throw std::runtime_error("WAV header limit");
  }
  if(!fmt||!data)throw std::runtime_error(live?"WAV_PENDING":"WAV incomplete header");if(!bytes||bytes%(channels*2)||(!live&&at!=size))throw std::runtime_error("WAV data length invalid");sourceFrames=bytes/(channels*2);frames=sourceFrames*48000/rate;final=!live;refresh();
  }catch(...){CloseHandle(handle);handle=INVALID_HANDLE_VALUE;throw;}
 }
 ~Wave(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
 void refresh(){auto size=fs::file_size(path);auto n=std::min<uint64_t>(bytes,size>offset?size-offset:0)/(channels*2);available=n==sourceFrames?frames:(n>1?(n-1)*48000/rate:0);}
 json info()const{return{{"rate",48000},{"sourceRate",rate},{"channels",channels},{"frames",frames},{"seconds",double(frames)/48000},{"availableFrames",available},{"finalVerified",final},{"dataBytes",bytes},{"fileBytes",fs::file_size(path)}};}
 std::vector<unsigned char>read(uint64_t start,size_t count){
  refresh();if(start>frames||count>16384)throw std::runtime_error("WAV read range invalid");count=std::min<uint64_t>(count,available>start?available-start:0);if(!count)return{};
  uint64_t a=start*rate/48000,z=std::min(sourceFrames-1,(start+count-1)*rate/48000+1);auto b=raw(offset+a*channels*2,(z-a+1)*channels*2);if(b.size()!=(z-a+1)*channels*2)throw std::runtime_error("WAV physical read incomplete");std::vector<unsigned char>out(count*channels*2);
  for(size_t i=0;i<count;i++){uint64_t q=(start+i)*rate,frame=q/48000;double t=double(q%48000)/48000;for(size_t c=0;c<channels;c++){auto get=[&](uint64_t n){size_t off=((std::min(n,sourceFrames-1)-a)*channels+c)*2;return int16_t(u16(b.data()+off));};int v=std::lround(get(frame)*(1-t)+get(frame+1)*t);auto off=(i*channels+c)*2;out[off]=v&255;out[off+1]=(v>>8)&255;}}return out;
 }
};
struct Handle{HANDLE h=nullptr;~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}operator HANDLE()const{return h;}};

#include "vgm-stability-v068.hpp"
struct Job{
 Handle job,process,thread,out,err,in,errRead;v068::Capture&capture;
 Job(const fs::path&exe,const fs::path&input,const fs::path&dir,v068::Capture&c,bool lpf):capture(c){
  job.h=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION l{};l.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;if(!job.h||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&l,sizeof(l)))throw std::runtime_error("VGM Job Object初期化失敗");
  SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};out.h=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);in.h=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);if(!CreatePipe(&errRead.h,&err.h,&sa,16384)||!SetHandleInformation(errRead,HANDLE_FLAG_INHERIT,0)||out.h==INVALID_HANDLE_VALUE||in.h==INVALID_HANDLE_VALUE)throw std::runtime_error("VGM診断パイプを作成できません");
  SIZE_T n=0;InitializeProcThreadAttributeList(nullptr,1,0,&n);std::vector<unsigned char>storage(n);STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;si.StartupInfo.hStdInput=in;si.StartupInfo.hStdOutput=out;si.StartupInfo.hStdError=err;si.lpAttributeList=(PPROC_THREAD_ATTRIBUTE_LIST)storage.data();if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&n))throw std::runtime_error("VGM起動属性を初期化できません");HANDLE handles[]={in,out,err};BOOL attrs=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,sizeof(handles),nullptr,nullptr);
  auto cmd=native_audio::arg(exe.wstring())+L" --samplerate 48000 --bps 16 --loops 1 --fade 0 --lpf "+std::wstring(lpf?L"1":L"0")+L" -- "+native_audio::arg(input.wstring())+L" "+native_audio::arg((dir/L"audio.wav").wstring());PROCESS_INFORMATION pi{};
  BOOL ok=attrs&&CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_SUSPENDED|CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,dir.c_str(),&si.StartupInfo,&pi);DWORD e=GetLastError();DeleteProcThreadAttributeList(si.lpAttributeList);if(!ok)throw std::runtime_error("VGM変換を起動できません Win32="+std::to_string(e));process.h=pi.hProcess;thread.h=pi.hThread;
  if(!AssignProcessToJobObject(job,process)){TerminateProcess(process,1);WaitForSingleObject(process,5000);throw std::runtime_error("VGMプロセスのJob割り当て失敗");}if(ResumeThread(thread)==DWORD(-1)){TerminateJobObject(job,1);WaitForSingleObject(process,5000);throw std::runtime_error("VGMプロセス開始失敗");}CloseHandle(err.h);err.h=nullptr;
 }
 void drain(){char buffer[4096];DWORD remaining=65536;while(remaining){DWORD available=0,got=0;if(!PeekNamedPipe(errRead,nullptr,0,nullptr,&available,nullptr)||!available)break;DWORD n=std::min<DWORD>(available,std::min<DWORD>(sizeof(buffer),remaining));if(!ReadFile(errRead,buffer,n,&got,nullptr)||!got)break;capture.append(buffer,got);remaining-=got;}}
 void kill(){if(job.h)TerminateJobObject(job,1);if(process.h)WaitForSingleObject(process,5000);}
 ~Job(){kill();try{drain();}catch(...){}}
};
class Manager{
 fs::path app,base,dir;std::unique_ptr<v068::Store>store;Handle ownerLock;std::thread worker;std::atomic<bool>cancelled{false};std::mutex mx,waveMx;json state={{"state","idle"}};std::unique_ptr<Wave>wav;std::string token;
 void publish(json s){std::lock_guard<std::mutex>g(mx);state=std::move(s);}
 void erase(){std::lock_guard<std::mutex> lock(waveMx);wav.reset();if(ownerLock.h&&ownerLock.h!=INVALID_HANDLE_VALUE){CloseHandle(ownerLock.h);ownerLock.h=nullptr;}if(!dir.empty()){auto r=store->remove(dir,true);if(r["action"]!="reclaimed")store->log({{"event","cleanup_failure"},{"result",r}});}dir.clear();}

public:
 Manager(fs::path a,fs::path d):app(a),base(fs::absolute(d).lexically_normal()){store=std::make_unique<v068::Store>(base);}
 ~Manager(){stop();}
 json stop(const std::string&id=""){if(!id.empty()&&id!=token)return{{"cancelled",false}};cancelled=true;if(worker.joinable())worker.join();erase();publish({{"state","idle"}});return{{"cancelled",true}};}
 json recoveryReport()const{return store->lastRecovery;}
 json start(const fs::path&file,const std::string&id,unsigned timeout=120000,bool lpf=false){try{return startImpl(file,id,timeout,lpf);}catch(const std::exception&e){auto detail=v068::privateText(errorUtf8(e.what()),file,dir);auto d=v068::hostDescription(detail);store->log({{"event","start_error"},{"category",d.code},{"message",d.message},{"detail",detail}});throw std::runtime_error(d.message);}}
 json startImpl(const fs::path&file,const std::string&id,unsigned timeout,bool lpf){
  stop();auto exe=app/L"msxvgm2wav.exe";if(!fs::is_regular_file(exe))throw std::runtime_error("VGM再生に必要な同梱ファイルが見つかりません。アプリを展開し直してください。MGS再生は利用できます。");
  std::ifstream f(file,std::ios::binary);std::vector<unsigned char>head(0x100);f.read((char*)head.data(),head.size());auto n=f.gcount();if(n<64||std::string((char*)head.data(),4)!="Vgm ")throw std::runtime_error("VGM入力が不正です");auto data=u32(head.data()+8)>=0x150?uint64_t(0x34)+u32(head.data()+0x34):0x40;if(data==0x34)data=0x40;if(data<0x40||data>fs::file_size(file))throw std::runtime_error("VGMデータ位置が不正です");
  if(fs::file_size(exe)>16*1024*1024)throw std::runtime_error("VGM再生用の同梱ファイルの内容が一致しません。アプリを展開し直してください。");
  native_audio::StreamingHash h;std::ifstream ef(exe,std::ios::binary);while(ef){std::vector<unsigned char>b(65536);ef.read((char*)b.data(),b.size());b.resize(ef.gcount());if(!b.empty())h.update(b);}auto toolHash=h.digest();if(toolHash!=renderer_identity::SHA256)throw std::runtime_error("VGM再生用の同梱ファイルの内容が一致しません。アプリを展開し直してください。");
  json chips=json::array();const std::map<unsigned,std::string>fields={{0x0c,"SN76489"},{0x10,"YM2413"},{0x2c,"YM2612"},{0x30,"YM2151"},{0x38,"SegaPCM"},{0x40,"RF5C68"},{0x44,"YM2203"},{0x48,"YM2608"},{0x4c,"YM2610"},{0x50,"YM3812"},{0x54,"YM3526"},{0x58,"Y8950"},{0x5c,"YMF262"},{0x60,"YMF278B"},{0x64,"YMF271"},{0x68,"YMZ280B"},{0x6c,"RF5C164"},{0x70,"PWM"},{0x74,"AY8910"},{0x80,"GameBoy"},{0x84,"NES"},{0x88,"MultiPCM"},{0x8c,"uPD7759"},{0x90,"OKIM6258"},{0x98,"OKIM6295"},{0x9c,"K051649"},{0xa0,"K054539"},{0xa4,"HuC6280"},{0xa8,"C140"},{0xac,"K053260"},{0xb0,"POKEY"},{0xb4,"QSound"},{0xb8,"SCSP"},{0xc0,"WonderSwan"},{0xc4,"VSU"},{0xc8,"SAA1099"},{0xcc,"ES5503"},{0xd0,"ES5506"},{0xd8,"X1-010"},{0xdc,"C352"},{0xe0,"GA20"}};
  for(auto&[off,name]:fields)if(off+4<=data&&off+4<=size_t(n)&&u32(head.data()+off)){chips.push_back(name);if(name!="AY8910"&&name!="YM2413"&&name!="K051649")throw std::runtime_error("このVGMには未対応の音源が含まれています："+name);}
  GUID guid{};if(FAILED(CoCreateGuid(&guid)))throw std::runtime_error("VGM一時ID生成失敗");wchar_t text[40];StringFromGUID2(guid,text,40);std::error_code createError;fs::create_directories(base,createError);if(createError)throw std::runtime_error("VGM作業フォルダを作成できません code="+std::to_string(createError.value()));auto fresh=base/(L"vgm-"+std::wstring(text));bool created=fs::create_directory(fresh,createError);if(createError)throw std::runtime_error("VGM一時フォルダを作成できません code="+std::to_string(createError.value()));if(!created)throw std::runtime_error("VGM一時フォルダ衝突");dir=fresh;ownerLock.h=store->claim(dir);token=id;cancelled=false;publish({{"state","converting"},{"token",id},{"chips",chips},{"rendererSHA256",toolHash}});
  worker=std::thread([this,exe,file,id,timeout,chips,toolHash,lpf]{auto began=GetTickCount64();json result={{"token",id},{"chips",chips},{"rendererSHA256",toolHash},{"lpf",lpf}};v068::Capture capture;DWORD rendererExit=STILL_ACTIVE;try{Job job(exe,file,dir,capture,lpf);DWORD code=0;PROCESS_MEMORY_COUNTERS pm{};pm.cb=sizeof(pm);while(WaitForSingleObject(job.process,20)==WAIT_TIMEOUT){job.drain();if(cancelled)throw std::runtime_error("VGM変換をキャンセルしました");if(GetTickCount64()-began>timeout)throw std::runtime_error("VGM変換がタイムアウトしました");auto p=dir/L"audio.wav";if(fs::exists(p)&&fs::file_size(p)>2ULL*1024*1024*1024)throw std::runtime_error("変換WAVが2GiB上限を超えました");if(fs::exists(p)){json progress;{std::lock_guard<std::mutex> lock(waveMx);if(!wav){try{wav=std::make_unique<Wave>(p,true);}catch(const std::exception&e){if(std::string(e.what())!="WAV_PENDING")throw;}}if(wav){wav->refresh();progress=wav->info();}}if(!progress.is_null()){progress.update(result);progress["state"]="converting";progress["convertMillis"]=GetTickCount64()-began;publish(progress);}}}GetProcessMemoryInfo(job.process,&pm,sizeof(pm));result["rendererPeakWorkingSetBytes"]=uint64_t(pm.PeakWorkingSetSize);FILETIME ct,et,kt,ut;if(GetProcessTimes(job.process,&ct,&et,&kt,&ut)){ULARGE_INTEGER k{},u{};k.LowPart=kt.dwLowDateTime;k.HighPart=kt.dwHighDateTime;u.LowPart=ut.dwLowDateTime;u.HighPart=ut.dwHighDateTime;result["rendererCpuMillis"]=double(k.QuadPart+u.QuadPart)/10000;}job.drain();GetExitCodeProcess(job.process,&code);rendererExit=code;result["exitCode"]=code;if(cancelled)throw std::runtime_error("VGM変換をキャンセルしました");if(code)throw std::runtime_error("msxvgm2wavが異常終了しました code="+std::to_string(code));job.kill();if(fs::file_size(dir/L"audio.wav")>2ULL*1024*1024*1024)throw std::runtime_error("変換WAVが2GiB上限を超えました");{std::lock_guard<std::mutex> lock(waveMx);auto completed=std::make_unique<Wave>(dir/L"audio.wav");if(wav&&(wav->frames!=completed->frames||wav->channels!=completed->channels||wav->rate!=completed->rate||wav->offset!=completed->offset))throw std::runtime_error("WAV header changed");wav=std::move(completed);result.update(wav->info());}result["state"]="ready";
 json diagnosis;const std::string prefix="MSXVGM_RESULT ";auto at=capture.bytes.find(prefix);
 if(at!=std::string::npos){auto end=capture.bytes.find('\n',at);auto parsed=json::parse(capture.bytes.substr(at+prefix.size(),end==std::string::npos?std::string::npos:end-at-prefix.size()),nullptr,false);
 if(parsed.is_object()&&parsed.contains("version")&&parsed["version"]==1&&parsed.contains("renderKind")&&parsed["renderKind"].is_string()&&parsed.contains("ignoredUndeclaredWrites")&&parsed["ignoredUndeclaredWrites"].is_object()){
  auto kind=parsed["renderKind"].get<std::string>();bool valid=kind=="normal"||kind=="compatibility";json counts=json::object();for(auto key:{"PSG","OPLL","SCC"}){if(!parsed["ignoredUndeclaredWrites"].contains(key)||!parsed["ignoredUndeclaredWrites"][key].is_number_unsigned())valid=false;else counts[key]=parsed["ignoredUndeclaredWrites"][key];}
  if(valid)diagnosis={{"version",1},{"renderKind",kind},{"ignoredUndeclaredWrites",counts}};
 }}
 if(!diagnosis.is_null())result["rendererDiagnostics"]=diagnosis;
 store->log({{"event","renderer_completed"},{"exitCode",0},{"diagnostics",diagnosis},{"stderr",v068::privateText(capture.bytes,file,dir)},{"stderrBytes",capture.total},{"truncated",capture.truncated}});
 }catch(const std::exception&e){auto detail=v068::privateText(capture.bytes,file,dir);auto hostDetail=v068::privateText(errorUtf8(e.what()),file,dir);auto description=rendererExit!=STILL_ACTIVE&&rendererExit!=0?v068::describe(rendererExit,detail):v068::hostDescription(hostDetail);result["state"]=description.code=="cancelled"?"cancelled":"error";result["errorCode"]=description.code;result["message"]=description.message;result["stderrBytes"]=capture.total;result["stderrTruncated"]=capture.truncated;store->log({{"event","renderer_error"},{"category",description.code},{"message",description.message},{"exitCode",rendererExit==STILL_ACTIVE?json(nullptr):json(rendererExit)},{"stderr",detail},{"detail",hostDetail},{"stderrBytes",capture.total},{"truncated",capture.truncated}});{std::lock_guard<std::mutex> lock(waveMx);wav.reset();}std::error_code ec;fs::remove(dir/L"audio.wav",ec);}result["convertMillis"]=GetTickCount64()-began;publish(result);});return{{"token",id}};
 }
 json status(const std::string&id){std::lock_guard<std::mutex>g(mx);if(id!=token)return{{"state","cancelled"}};return state;}
 json read(const std::string&id,uint64_t start,size_t count){auto s=status(id);std::lock_guard<std::mutex> lock(waveMx);if((s["state"]!="ready"&&s["state"]!="converting")||!wav)throw std::runtime_error("VGM WAVの準備が完了していません");auto pcm=wav->read(start,count);return{{"pcm64",native_audio::base64(pcm)},{"start",start},{"frames",pcm.size()/(wav->channels*2)},{"channels",wav->channels}};}
};
}
