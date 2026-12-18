#pragma once
#include "warm.h"
#include <atomic>
#include <powrprof.h>
#include <dbt.h>
#include <wtsapi32.h>

namespace svc {
SERVICE_STATUS_HANDLE handle;
HANDLE stop,activity;
std::atomic<bool> sleeping{false};
std::atomic<int> screen{-1};
std::atomic<U64> wake{0};
std::atomic<unsigned> cancel{0};
void reset(){wake=0;cancel++;}
void report(DWORD state){
 SERVICE_STATUS s{};s.dwServiceType=SERVICE_WIN32_OWN_PROCESS;s.dwCurrentState=state;
 if(state==SERVICE_RUNNING)s.dwControlsAccepted=SERVICE_ACCEPT_STOP|SERVICE_ACCEPT_SESSIONCHANGE|SERVICE_ACCEPT_POWEREVENT|SERVICE_ACCEPT_SHUTDOWN;
 if(state==SERVICE_STOP_PENDING||state==SERVICE_START_PENDING){s.dwWaitHint=4000;s.dwCheckPoint=1;}
 SetServiceStatus(handle,&s);
}
DWORD WINAPI control(DWORD event,DWORD code,void* data,void*){
 if(event==SERVICE_CONTROL_STOP||event==SERVICE_CONTROL_SHUTDOWN){report(SERVICE_STOP_PENDING);SetEvent(stop);}
 if(event==SERVICE_CONTROL_SESSIONCHANGE){
  if(code!=WTS_SESSION_LOCK)reset();
 }
 if(event==SERVICE_CONTROL_POWEREVENT){
  if(code==PBT_APMSUSPEND){sleeping=true;screen=0;reset();}
  if(code==PBT_APMRESUMEAUTOMATIC||code==PBT_APMRESUMESUSPEND)sleeping=false;
  if(code==PBT_APMRESUMESUSPEND){screen=1;wake=GetTickCount64();}
  if(code==PBT_POWERSETTINGCHANGE&&data){
   auto p=(POWERBROADCAST_SETTING*)data;
   if(p->PowerSetting==GUID_CONSOLE_DISPLAY_STATE&&p->DataLength==sizeof(DWORD)){
    int now=p->Data[0];if(now==0){screen=0;reset();}
    else if(now==1&&screen.exchange(1)==0)wake=GetTickCount64();
   }
  }
 }
 SetEvent(activity);return NO_ERROR;
}
bool owner(DWORD sessionId,const Config& c){
 HANDLE t=nullptr;if(!WTSQueryUserToken(sessionId,&t))return false;
 auto sid=tokenSid(t);CloseHandle(t);return sid==c.sid;
}
struct Job{
 HANDLE child=nullptr;
 void start(){
  auto file=dir()+L"NearKey.exe";wstring cmd=L"\""+file+L"\" /face";
  STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
  if(CreateProcessW(file.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,dir().c_str(),&si,&pi)){
   CloseHandle(pi.hThread);child=pi.hProcess;
  }
 }
 int poll(){
  if(!child||WaitForSingleObject(child,0)!=WAIT_OBJECT_0)return -1;
  DWORD v=99;GetExitCodeProcess(child,&v);CloseHandle(child);child=nullptr;return (int)v;
 }
 void close(){if(child){TerminateProcess(child,99);CloseHandle(child);child=nullptr;}}
 ~Job(){close();}
};
void diagnostic(DWORD code){DWORD r[]={code,GetTickCount()};put(L"Result",r,sizeof r);}
void loop(){
 auto phoneLink=std::make_shared<WarmPhone>(true);
 if(!phoneLink->valid())return;
 del(L"Connected");del(L"Grant");del(L"Request");
 RegistrySignal signal;
 std::thread worker([phoneLink]{phoneLink->run();});
 DWORD s=0;unsigned seen=cancel;
 U64 last=0,started=0,phoneID=0,checkedOwner=0,known=0;
 Config c{};Job camera;
 bool facePending=false,wasLocked=false,authorized=false;
 auto cancelAttempt=[&](){
  facePending=false;camera.close();phoneLink->discard();phoneID=started=0;
 };
 auto clear=[&](){cancelAttempt();del(L"Grant");};
 auto step=[&](){
  U64 now=GetTickCount64();
  DWORD active=WTSGetActiveConsoleSessionId();
  if(seen!=cancel||s!=active){
   seen=cancel;s=active;clear();last=0;checkedOwner=0;authorized=false;
  }
  Config liveConfig{};DWORD paused=0;
  bool valid=s&&s!=0xffffffff&&!sleeping&&config(liveConfig)&&!get(L"Paused",&paused,sizeof paused,PATHKEY);
  if(valid&&(known!=liveConfig.id||!checkedOwner||now-checkedOwner>=10000)){
   authorized=owner(s,liveConfig);checkedOwner=now;
  }
  if(!valid||!authorized){
   if(known||started){clear();phoneLink->update(Config{});}
   known=checkedOwner=0;wasLocked=false;return;
  }
  if(known!=liveConfig.id){
   if(known)clear();
   known=liveConfig.id;phoneLink->update(liveConfig);
  }
  if(screen==0)return;
  if(!locked(s)){
   if(started||wasLocked){clear();del(L"Request");}
   wasLocked=false;return;
  }
  wasLocked=true;
  Ticket req{};bool manual=get(L"Request",&req,sizeof req);
  if(manual)del(L"Request");
  now=GetTickCount64();
  U64 w=wake.exchange(0);
  bool automatic=w&&now>=w&&now-w<7000;
  if(!started&&(automatic||manual)&&(!last||now-last>=600)){
   if(!owner(s,liveConfig))return;
   const DWORD methods=automatic?3:requestedMethods(req,liveConfig,s,now);
   if(!methods)return;
   clear();started=last=now;c=liveConfig;diagnostic(1);
   if(c.address&&(methods&1))phoneID=phoneLink->request(started+14000);
   facePending=c.camera>=0&&(methods&2);
  }
  if(!started)return;
  if(now-started>=14000){clear();diagnostic(90);return;}
  int result=phoneID?phoneLink->collect(phoneID):-1;
  DWORD method=0;
  if(result>=0){
   phoneID=0;
   if(!result)method=1;else diagnostic(result);
  }
  // Give a warm phone a small head start to avoid starting the camera on
  // every fast success. Face-only requests still start immediately.
  if(!method&&facePending&&(!phoneID||now-started>=180)){
   facePending=false;camera.start();
  }
  if(!method){
   int code=camera.poll();
   if(code==73)method=2;else if(code>=0)diagnostic(code);
  }
  if(method){
   Config cur{};
   if(seen==cancel&&screen!=0&&GetTickCount64()-started<14000&&config(cur)&&cur.id==c.id&&
     !get(L"Paused",&paused,sizeof paused,PATHKEY)&&locked(s)&&owner(s,c)){
    Ticket grant{GetTickCount64(),c.id,s,method};
    if(put(L"Grant",&grant,sizeof grant))diagnostic(99+method);
   }
   cancelAttempt();
  }else if(!phoneID&&!camera.child&&!facePending)started=0;
 };
 while(WaitForSingleObject(stop,0)==WAIT_TIMEOUT){
  step();
  HANDLE waits[]={stop,activity,phoneLink->done,signal.event,camera.child};
  DWORD n=3;
  if(signal.armed)waits[n++]=signal.event;
  if(camera.child)waits[n++]=camera.child;
  DWORD timeout=signal.armed?2500:220;
  if(started){
   auto elapsed=GetTickCount64()-started;
   if(facePending)timeout=elapsed>=180?0:DWORD(180-elapsed);
   else timeout=elapsed>=14000?0:std::min<DWORD>(timeout,DWORD(14000-elapsed));
  }
  auto result=WaitForMultipleObjects(n,waits,FALSE,timeout);
  if(result==WAIT_OBJECT_0||result==WAIT_FAILED)break;
  if(!signal.armed||result==WAIT_OBJECT_0+3)signal.arm();
 }
 clear();phoneLink->shutdown(worker);del(L"Connected");
}

void WINAPI mainProc(DWORD,LPWSTR*){
 stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);activity=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 handle=RegisterServiceCtrlHandlerExW(SERVICE,control,nullptr);if(!handle)return;
 report(SERVICE_START_PENDING);if(!stop||!activity||!live()){report(SERVICE_STOPPED);return;}
 report(SERVICE_RUNNING);
 auto notify=RegisterPowerSettingNotification(handle,&GUID_CONSOLE_DISPLAY_STATE,DEVICE_NOTIFY_SERVICE_HANDLE);
 loop();if(notify)UnregisterPowerSettingNotification(notify);report(SERVICE_STOPPED);CloseHandle(stop);CloseHandle(activity);
}
int run(){SERVICE_TABLE_ENTRYW table[]={{const_cast<LPWSTR>(SERVICE),mainProc},{}};return StartServiceCtrlDispatcherW(table)?0:GetLastError();}
}
