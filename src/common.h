#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincrypt.h>
#include <sddl.h>
#include <wtsapi32.h>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <bcrypt.h>
#include <shlwapi.h>
using std::wstring;
using U64=unsigned long long;
constexpr wchar_t PATHKEY[]=L"SOFTWARE\\NearKeyPC";
constexpr wchar_t LIVEKEY[]=L"SOFTWARE\\NearKeyPC\\Live";
constexpr wchar_t SERVICE[]=L"NearKeyPC";
struct Config{
 DWORD version=3;
 wchar_t sid[192]{},user[256]{};
 U64 address=0;
 BYTE pub[64]{};
 int camera=-1; wchar_t device[512]{};
 float face[3][128]{};
 DWORD policy=0;
 U64 id=0;
};
struct Ticket { U64 tick,id; DWORD session,method; };
inline bool fresh(Ticket t,const Config& c,DWORD s,U64 now=GetTickCount64()){
 return c.id && t.id==c.id && t.tick && t.session==s && now>=t.tick && now-t.tick<15000
 && ((t.method==1 && c.address)||(t.method==2 && c.camera>=0));
}
// Bits 1 and 2 select the enabled probes. Only individual successes may be
// used as grants, even when a blank Enter requested both probes.
inline DWORD requestedMethods(Ticket t,const Config& c,DWORD s,U64 now){
 if(t.method==3){
  DWORD mask=0;
  for(DWORD bit:{1u,2u}){t.method=bit;if(fresh(t,c,s,now))mask|=bit;}
  return mask;
 }
 return fresh(t,c,s,now)?t.method:0;
}
inline bool get(const wchar_t* n,void* p,DWORD bytes,const wchar_t* path=LIVEKEY){
 DWORD sz=bytes;
 return RegGetValueW(HKEY_LOCAL_MACHINE,path,n,RRF_RT_REG_BINARY,nullptr,p,&sz)==0 && sz==bytes;
}
inline bool put(const wchar_t* n,const void* p,DWORD bytes,const wchar_t* path=LIVEKEY){
 return RegSetKeyValueW(HKEY_LOCAL_MACHINE,path,n,REG_BINARY,p,bytes)==0;
}
inline void del(const wchar_t* n){ RegDeleteKeyValueW(HKEY_LOCAL_MACHINE,LIVEKEY,n); }
inline bool live(){
 HKEY k; if(RegCreateKeyExW(HKEY_LOCAL_MACHINE,LIVEKEY,0,nullptr,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,nullptr,&k,nullptr))return false;
 RegCloseKey(k);return true;
}
inline bool config(Config& c){
 return get(L"Profile",&c,sizeof c,PATHKEY)&&c.version==3&&c.id&&c.sid[0]&&c.user[0]&&c.sid[191]==0&&c.user[255]==0;
}
inline bool randomData(void* p,ULONG n){return BCryptGenRandom(nullptr,(PUCHAR)p,n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0;}
inline wstring tokenSid(HANDLE t){
 BYTE b[1024]; DWORD z; LPWSTR s=nullptr;
 if(!GetTokenInformation(t,TokenUser,b,sizeof b,&z)||!ConvertSidToStringSidW(((TOKEN_USER*)b)->User.Sid,&s))return {};
 wstring r=s;LocalFree(s);return r;
}
inline wstring dir(){
 wchar_t b[MAX_PATH]{};GetModuleFileNameW(nullptr,b,MAX_PATH);PathRemoveFileSpecW(b);return wstring(b)+L"\\";
}
inline DWORD session(){DWORD s=0;ProcessIdToSessionId(GetCurrentProcessId(),&s);return s;}
struct ClearBlob {
 DATA_BLOB b{};
 ~ClearBlob(){if(b.pbData){SecureZeroMemory(b.pbData,b.cbData);LocalFree(b.pbData);}}
};
inline bool loadSecret(const Config& c,ClearBlob& plain){
 BYTE buf[4096]; DWORD n=sizeof buf;
 if(RegGetValueW(HKEY_LOCAL_MACHINE,PATHKEY,L"Sealed",RRF_RT_REG_BINARY,nullptr,buf,&n))return false;
 DATA_BLOB in{n,buf},entropy{sizeof c,(BYTE*)&c};
 return CryptUnprotectData(&in,nullptr,&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain.b)
 && plain.b.cbData>=4 && plain.b.cbData<=1024 && !(plain.b.cbData%2) && !((wchar_t*)plain.b.pbData)[plain.b.cbData/2-1];
}
inline bool locked(DWORD s){
 LPWSTR p=nullptr;DWORD n=0;
 if(s!=WTSGetActiveConsoleSessionId()||!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,s,WTSSessionInfoEx,&p,&n))return false;
 auto info=(WTSINFOEXW*)p;
 bool ok=n>=sizeof(WTSINFOEXW)&&info->Level==1&&info->Data.WTSInfoExLevel1.SessionState==WTSActive&&info->Data.WTSInfoExLevel1.SessionFlags==WTS_SESSIONSTATE_LOCK;
 WTSFreeMemory(p);return ok;
}


// Register before reading to prevent a write between the check and the wait
// from being lost. The event carries no authority, it only wakes a reader.
struct RegistrySignal {
 HKEY key=nullptr;
 HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 bool armed=false;
 explicit RegistrySignal(const wchar_t* path=PATHKEY,HKEY base=HKEY_LOCAL_MACHINE){
  if(event&&RegOpenKeyExW(base,path,0,KEY_NOTIFY,&key)==ERROR_SUCCESS)arm();
 }
 void arm(){
  armed=key&&RegNotifyChangeKeyValue(key,TRUE,REG_NOTIFY_CHANGE_LAST_SET|REG_NOTIFY_CHANGE_NAME,event,TRUE)==ERROR_SUCCESS;
 }
 ~RegistrySignal(){if(key)RegCloseKey(key);if(event)CloseHandle(event);}
 RegistrySignal(const RegistrySignal&)=delete;
};
