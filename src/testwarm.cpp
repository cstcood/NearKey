#include "warm.h"
#include <cstdio>
#include <chrono>
int wmain(){
 auto w=std::make_shared<WarmPhone>();if(!w->valid())return 1;
 Config c{};c.id=6;w->update(c);
 U64 a=w->request(GetTickCount64()+5000);
 w->discard();w->finish(a,0);
 if(w->collect(a)!=-1||WaitForSingleObject(w->done,0)!=WAIT_TIMEOUT)return 2;
 U64 b=w->request(GetTickCount64()+5000),d=w->request(GetTickCount64()+5000);
 w->finish(b,0);if(w->collect(d)!=-1)return 3;
 w->finish(d,13);if(w->collect(d)!=13||w->collect(d)!=-1)return 4;
 U64 old=w->request(GetTickCount64());w->finish(old,0);if(w->collect(old)!=90)return 5;
 U64 stale=w->request(GetTickCount64()+5000);c.id++;w->update(c);w->finish(stale,0);
 if(w->collect(stale)!=-1)return 6;
 printf("Cancel, expiry, superseded request, one-time result, config update: PASS\n");
 std::thread t([w]{w->run();});w->shutdown(t);
 if(t.joinable())return 7;
 wstring path=L"Software\\NearKeyEventTest-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
 HKEY k=nullptr;DWORD how=0;
 LONG error=RegCreateKeyExW(HKEY_CURRENT_USER,path.c_str(),0,nullptr,REG_OPTION_VOLATILE,KEY_WRITE|KEY_READ,nullptr,&k,&how);
 if(error||how!=REG_CREATED_NEW_KEY){printf("No test key, error=%ld\n",error);return 8;}
 int rc=0;
 {
  RegistrySignal a(path.c_str(),HKEY_CURRENT_USER),b(path.c_str(),HKEY_CURRENT_USER);
  auto start=std::chrono::steady_clock::now();
  for(DWORD i=0;i<100;i++){
   if(!a.armed||!b.armed||RegSetValueExW(k,L"Test",0,REG_DWORD,(BYTE*)&i,sizeof i)){rc=9;break;}
   HANDLE handles[]={a.event,b.event};
   if(WaitForMultipleObjects(2,handles,TRUE,500)!=WAIT_OBJECT_0){rc=10;break;}
   a.arm();b.arm();
  }
  if(!rc)printf("Two event watchers, 100 registry updates: PASS (%.3f ms total)\n",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
 }
 RegCloseKey(k);RegDeleteKeyW(HKEY_CURRENT_USER,path.c_str());return rc;
}
