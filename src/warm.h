#pragma once
#include "phone.h"
#include <thread>
#include <mutex>
#include <atomic>

// The connection may be warm, but each request has a separate sequence ID.
// A late reply cannot complete a cancelled or superseded request.
struct WarmPhone {
 HANDLE kick=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 HANDLE done=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 HANDLE exitEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 std::mutex guard;
 Config target{};
 U64 sequence=0,pending=0,finished=0,until=0;
 int outcome=12;
 std::atomic<bool> online{false};
 bool publish=false;
 explicit WarmPhone(bool show=false):publish(show){}
 ~WarmPhone(){if(kick)CloseHandle(kick);if(done)CloseHandle(done);if(exitEvent)CloseHandle(exitEvent);}
 bool valid()const{return kick&&done&&exitEvent;}
 void update(const Config& c){
  std::lock_guard<std::mutex> l(guard);
  if(c.id==target.id&&c.address==target.address)return;
  target=c;pending=finished=0;SetEvent(kick);
 }
 U64 request(U64 expiry){
  std::lock_guard<std::mutex> l(guard);
  finished=0;until=expiry;pending=++sequence;SetEvent(kick);return pending;
 }
 void discard(){std::lock_guard<std::mutex> l(guard);pending=finished=0;}
 int collect(U64 id){
  std::lock_guard<std::mutex> l(guard);
  if(!id||finished!=id)return -1;
  finished=0;return outcome;
 }
 bool current(U64 id){
  std::lock_guard<std::mutex> l(guard);
  return pending==id&&GetTickCount64()<until&&WaitForSingleObject(exitEvent,0)!=WAIT_OBJECT_0;
 }
 void finish(U64 id,int rc){
  std::lock_guard<std::mutex> l(guard);
  if(!id||pending!=id)return;
  pending=0;outcome=GetTickCount64()<until?rc:90;finished=id;SetEvent(done);
 }
 void state(bool up){
  if(online.exchange(up)==up)return;
  if(publish){DWORD flag=up?1:0;put(L"Connected",&flag,sizeof flag);}
 }
 void run(){
  RadioLink link;
  HANDLE signals[]={exitEvent,kick};U64 bound=0,nextTry=0,lastUse=0;DWORD gap=1000;
  bool legacy=false;
  while(WaitForSingleObject(exitEvent,0)==WAIT_TIMEOUT){
   U64 id;Config c;
   {std::lock_guard<std::mutex> l(guard);id=pending;c=target;}
   if(!c.address||bound!=c.id){
    link.close();state(false);bound=c.id;gap=1000;nextTry=0;legacy=false;
   }
   if(!c.address){WaitForMultipleObjects(2,signals,FALSE,INFINITE);continue;}
   if(id&&!current(id)){finish(id,90);continue;}
   if(online&&!link.alive()){link.close();state(false);nextTry=0;}
   U64 now=GetTickCount64();
   if(!online&&!id&&now<nextTry){
    WaitForMultipleObjects(2,signals,FALSE,(DWORD)(nextTry-now));continue;
   }
   if(!online){
    if(legacy&&id){int rc=phone(c,false);finish(id,rc);continue;}
    int rc=link.open(c.address,true);
    if(rc){
     legacy=rc==15;
     nextTry=GetTickCount64()+(legacy?120000:gap);
     gap=std::min<DWORD>(gap*2,30000);
     if(id&&!legacy)finish(id,rc);
     continue;
    }
    legacy=false;gap=1000;lastUse=GetTickCount64();state(true);continue;
   }
   if(id){
    // Recheck expiry after a slow reconnect. Retry transport errors only.
    int rc=link.sign(c);
    if(rc==12&&current(id)){
     state(false);rc=link.open(c.address,true);
     if(!rc){state(true);rc=current(id)?link.sign(c):90;}
    }
    if(rc&&rc!=13){link.close();state(false);nextTry=GetTickCount64()+1500;}
    lastUse=GetTickCount64();finish(id,rc);
   }else{
    // A one-byte echo checks the idle transport only. This branch cannot publish a sign-in result.
    DWORD wait=2000;
    if(link.fast){
     if(now-lastUse>=12000){
      BYTE pulse=6;
      BYTE echo=0;
      if(!exchange(link.sock,&pulse,1,true)||(link.duplex&&(!exchange(link.sock,&echo,1,false)||echo!=6))){
       link.close();state(false);continue;
      }
      lastUse=GetTickCount64();
     }else wait=(DWORD)std::min<U64>(2000,12000-(now-lastUse));
    }
    WaitForMultipleObjects(2,signals,FALSE,wait);
   }
  }
  state(false);
 }
 void shutdown(std::thread& worker){
  discard();SetEvent(exitEvent);
  if(!worker.joinable())return;
  auto h=worker.native_handle();
  if(WaitForSingleObject(h,500)==WAIT_TIMEOUT)CancelSynchronousIo(h);
  if(WaitForSingleObject(h,1800)==WAIT_OBJECT_0)worker.join();
  else worker.detach(); // The worker owns a shared_ptr until the OS returns from connect.
 }
};
