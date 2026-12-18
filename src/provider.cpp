#include "common.h"
#include <initguid.h>
#include <shlguid.h>
#include <credentialprovider.h>
#include <propkey.h>
#include <ntsecapi.h>
#include <wincred.h>
#include <wrl/client.h>
#include <atomic>
using Microsoft::WRL::ComPtr;
constexpr GUID cls={0xe7613f5e,0xc814,0x42b4,{0x82,0x07,0x2e,0xd9,0x32,0xf6,0x45,0x19}};
#define HR STDMETHODIMP
#define REFS std::atomic<ULONG> refs{1}; ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;} ULONG STDMETHODCALLTYPE Release() override{ULONG n=--refs;if(!n)delete this;return n;}
bool ready(const Config& c,Ticket& ticket){
 DWORD paused;
 return !get(L"Paused",&paused,sizeof paused,PATHKEY)&&get(L"Grant",&ticket,sizeof ticket)&&fresh(ticket,c,session())&&locked(session());
}
HRESULT serialize(wchar_t* name,wchar_t* password,bool local,CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* out){
 HANDLE h=nullptr;char label[]="Negotiate";LSA_STRING pack{9,10,label};ULONG package=0;
 if(LsaConnectUntrusted(&h))return E_FAIL;
 NTSTATUS status=LsaLookupAuthenticationPackage(h,&pack,&package);LsaDeregisterLogonProcess(h);
 if(status)return E_FAIL;
 DWORD flags=CRED_PACK_PROTECTED_CREDENTIALS|(local?0:CRED_PACK_ID_PROVIDER_CREDENTIALS);
 DWORD n=0;CredPackAuthenticationBufferW(flags,name,password,nullptr,&n);
 if(!n||n>65536)return E_FAIL;
 auto p=(BYTE*)CoTaskMemAlloc(n);if(!p)return E_OUTOFMEMORY;
 DWORD size=n;
 if(!CredPackAuthenticationBufferW(flags,name,password,p,&size)){SecureZeroMemory(p,n);CoTaskMemFree(p);return E_FAIL;}
 out->clsidCredentialProvider=cls;out->ulAuthenticationPackage=package;out->cbSerialization=size;out->rgbSerialization=p;return S_OK;
}
struct Tile final:ICredentialProviderCredential2{
 REFS
 Config c;wstring name;bool local;
 // The optional one-letter method selector doubles as the native Enter target.
 // Retain only a method code, never the supplied string.
 DWORD method=3;
 Tile(Config& config,const wchar_t* username,bool isLocal):c(config),name(username),local(isLocal){}
 HR QueryInterface(REFIID id,void** pp) override{
  if(!pp)return E_POINTER;*pp=nullptr;
  if(id!=IID_IUnknown&&id!=__uuidof(ICredentialProviderCredential)&&id!=__uuidof(ICredentialProviderCredential2))return E_NOINTERFACE;
  *pp=static_cast<ICredentialProviderCredential2*>(this);AddRef();return S_OK;
 }
 HR Advise(ICredentialProviderCredentialEvents*)override{return S_OK;}
 HR UnAdvise()override{return S_OK;}
 HR SetSelected(BOOL* b)override{Ticket grant{};*b=ready(c,grant);return S_OK;}
 HR SetDeselected()override{method=3;return S_OK;}
 HR GetUserSid(LPWSTR* out)override{return SHStrDupW(c.sid,out);}
 HR GetFieldState(DWORD n,CREDENTIAL_PROVIDER_FIELD_STATE* s,CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE* i)override{
  if(n>5)return E_INVALIDARG;
  *s=n>=4?CPFS_HIDDEN:n==0?CPFS_DISPLAY_IN_BOTH:CPFS_DISPLAY_IN_SELECTED_TILE;
  *i=n==2?CPFIS_FOCUSED:CPFIS_NONE;return S_OK;
 }
 HR GetStringValue(DWORD n,LPWSTR* s)override{
  if(n==0||n==5)return SHStrDupW(L"近钥 · NearKey",s);
  if(n==1)return SHStrDupW(c.address?(c.camera>=0?L"直接按 Enter 验证 · 可选 B 手机 / F 人脸":L"直接按 Enter 验证手机，无需输入"):L"直接按 Enter 验证人脸，无需输入",s);
  if(n==2)return SHStrDupW(L"",s);
  if(n==3)return SHStrDupW(L"开始验证",s);return E_INVALIDARG;
 }
 HR GetBitmapValue(DWORD n,HBITMAP* out)override{
  if(n!=4)return E_INVALIDARG;
  DWORD pix[48*48]{};
  for(int y=0;y<48;y++)for(int x=0;x<48;x++){
   bool inside=(x>=10&&x<=37&&y>=9&&y<=38);
   bool letter=inside&&(x<16||x>31||abs(x-y)<=3);
   pix[y*48+x]=letter?0xffedfff9:0xff00675c;
  }
  BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),48,-48,1,32,BI_RGB};
  void* bits=nullptr;*out=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&bits,nullptr,0);
  if(!*out)return E_OUTOFMEMORY;memcpy(bits,pix,sizeof pix);return S_OK;
 }
 HR GetCheckboxValue(DWORD,BOOL*,LPWSTR*)override{return E_NOTIMPL;}
 HR GetSubmitButtonValue(DWORD n,DWORD* adjacent)override{*adjacent=2;return n==3?S_OK:E_INVALIDARG;}
 HR GetComboBoxValueCount(DWORD,DWORD*,DWORD*)override{return E_NOTIMPL;}
 HR GetComboBoxValueAt(DWORD,DWORD,LPWSTR*)override{return E_NOTIMPL;}
 HR SetStringValue(DWORD field,LPCWSTR text)override{
  if(field!=2)return E_INVALIDARG;
  method=3;
  if(!text||!*text)return S_OK;
  if(!text[1]&&c.address&&(*text==L'B'||*text==L'b'))method=1;
  else if(!text[1]&&c.camera>=0&&(*text==L'F'||*text==L'f'))method=2;
  else method=0;
  return S_OK;
 }
 HR SetCheckboxValue(DWORD,BOOL)override{return E_NOTIMPL;}
 HR SetComboBoxSelectedValue(DWORD,DWORD)override{return E_NOTIMPL;}
 HR CommandLinkClicked(DWORD)override{return E_NOTIMPL;}
 HR GetSerialization(CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE* result,CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* out,LPWSTR* msg,CREDENTIAL_PROVIDER_STATUS_ICON* icon)override{
  *result=CPGSR_NO_CREDENTIAL_NOT_FINISHED;*out={};*msg=nullptr;*icon=CPSI_NONE;
  Config current{};DWORD paused;
  if(!locked(session())||!config(current)||current.id!=c.id||get(L"Paused",&paused,sizeof paused,PATHKEY))return S_OK;
  if(!method){
   *icon=CPSI_WARNING;
   return SHStrDupW(L"请清空输入框后按 Enter。近钥不需要密码或 PIN。",msg);
  }
  Ticket t{};
  if(!ready(c,t)){
   Ticket req{GetTickCount64(),c.id,session(),method};
   put(L"Request",&req,sizeof req);return S_OK;
  }
  if(RegDeleteKeyValueW(HKEY_LOCAL_MACHINE,LIVEKEY,L"Grant")!=ERROR_SUCCESS)return S_OK;
  ClearBlob plain;
  if(!loadSecret(c,plain)||!locked(session()))return E_FAIL;
  HRESULT hr=serialize(name.data(),(wchar_t*)plain.b.pbData,local,out);
  if(SUCCEEDED(hr))*result=CPGSR_RETURN_CREDENTIAL_FINISHED;
  return hr;
 }
 HR ReportResult(NTSTATUS status,NTSTATUS,LPWSTR* msg,CREDENTIAL_PROVIDER_STATUS_ICON* icon)override{
  *msg=nullptr;*icon=CPSI_NONE;
  if(status<0){DWORD one=1;put(L"Paused",&one,sizeof one,PATHKEY);*icon=CPSI_ERROR;
   SHStrDupW(L"近钥已暂停，请用原有方式登录后重新配置。",msg);}
  return S_OK;
 }
};
struct Watch{
 HANDLE end;ICredentialProviderEvents* sink;UINT_PTR ctx;
 static DWORD WINAPI thread(void* param){
  std::unique_ptr<Watch> w((Watch*)param);CoInitializeEx(nullptr,COINIT_MULTITHREADED);U64 last=0;
  RegistrySignal signal;
  HANDLE waits[]={w->end,signal.event};
  while(WaitForSingleObject(w->end,0)==WAIT_TIMEOUT){
   Config c{};Ticket t{};
   if(config(c)&&ready(c,t)&&t.tick!=last){
    last=t.tick;
    if(WaitForSingleObject(w->end,0)==WAIT_TIMEOUT)w->sink->CredentialsChanged(w->ctx);
   }
   DWORD which=WaitForMultipleObjects(signal.armed?2:1,waits,FALSE,signal.armed?5000:300);
   if(which==WAIT_OBJECT_0||which==WAIT_FAILED)break;
   if(which==WAIT_OBJECT_0+1||!signal.armed)signal.arm();
  }
  w->sink->Release();CloseHandle(w->end);CoUninitialize();return 0;
 }
};
struct Provider final:ICredentialProvider,ICredentialProviderSetUserArray{
 REFS
 ComPtr<ICredentialProviderUserArray> users;ComPtr<Tile> tile;HANDLE cancel=nullptr;
 ~Provider(){UnAdvise();}
 HR QueryInterface(REFIID id,void** pp)override{
  if(!pp)return E_POINTER;*pp=nullptr;
  if(id==IID_IUnknown||id==__uuidof(ICredentialProvider))*pp=static_cast<ICredentialProvider*>(this);
  else if(id==__uuidof(ICredentialProviderSetUserArray))*pp=static_cast<ICredentialProviderSetUserArray*>(this);
  else return E_NOINTERFACE;AddRef();return S_OK;
 }
 HR SetUsageScenario(CREDENTIAL_PROVIDER_USAGE_SCENARIO s,DWORD)override{
  return (s==CPUS_LOGON||s==CPUS_UNLOCK_WORKSTATION)&&session()==WTSGetActiveConsoleSessionId()?S_OK:E_NOTIMPL;
 }
 HR SetSerialization(const CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION*)override{return E_NOTIMPL;}
 HR SetUserArray(ICredentialProviderUserArray* a)override{users=a;tile.Reset();return S_OK;}
 HR Advise(ICredentialProviderEvents* events,UINT_PTR ctx)override{
  UnAdvise();if(!events)return E_POINTER;
  cancel=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!cancel)return E_FAIL;
  HANDLE copy=nullptr;
  if(!DuplicateHandle(GetCurrentProcess(),cancel,GetCurrentProcess(),&copy,0,FALSE,DUPLICATE_SAME_ACCESS))return E_FAIL;
  events->AddRef();auto w=new Watch{copy,events,ctx};
  auto th=CreateThread(nullptr,0,Watch::thread,w,0,nullptr);
  if(!th){events->Release();CloseHandle(copy);delete w;return E_FAIL;}
  CloseHandle(th);return S_OK;
 }
 HR UnAdvise()override{if(cancel){SetEvent(cancel);CloseHandle(cancel);cancel=nullptr;}return S_OK;}
 HR GetFieldDescriptorCount(DWORD* n)override{*n=6;return S_OK;}
 HR GetFieldDescriptorAt(DWORD n,CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** out)override{
  if(n>=6)return E_INVALIDARG;
  auto d=(CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR*)CoTaskMemAlloc(sizeof(CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR));if(!d)return E_OUTOFMEMORY;
  *d={};d->dwFieldID=n;d->cpft=n==0?CPFT_LARGE_TEXT:n==1?CPFT_SMALL_TEXT:CPFT_SUBMIT_BUTTON;
  // Mask accidental typing on the secure desktop. No password is requested.
  if(n==2)d->cpft=CPFT_PASSWORD_TEXT;
  if(n==4){d->cpft=CPFT_TILE_IMAGE;d->guidFieldType=CPFG_CREDENTIAL_PROVIDER_LOGO;}
  if(n==5){d->cpft=CPFT_SMALL_TEXT;d->guidFieldType=CPFG_CREDENTIAL_PROVIDER_LABEL;}
  auto hr=SHStrDupW(n==0?L"近钥":n==1?L"手机 / 人脸":n==2?L"留空按 Enter，无需密码":L"验证",&d->pszLabel);
  if(FAILED(hr)){CoTaskMemFree(d);return hr;}*out=d;return S_OK;
 }
 HR GetCredentialCount(DWORD* count,DWORD* def,BOOL* automatic)override{
  *count=0;*def=CREDENTIAL_PROVIDER_NO_DEFAULT;*automatic=FALSE;
  DWORD n=0,paused;Config c{};
  if(!users||!config(c)||get(L"Paused",&paused,sizeof paused,PATHKEY)||FAILED(users->GetCount(&n)))return S_OK;
  if(tile&&tile->c.id!=c.id)tile.Reset();
  for(DWORD i=0;!tile&&i<n;i++){
   ComPtr<ICredentialProviderUser> u;LPWSTR sid=nullptr,name=nullptr;GUID provider{};
   if(SUCCEEDED(users->GetAt(i,&u))&&u&&SUCCEEDED(u->GetSid(&sid))&&sid&&!wcscmp(sid,c.sid)
    &&SUCCEEDED(u->GetProviderID(&provider))&&SUCCEEDED(u->GetStringValue(PKEY_Identity_QualifiedUserName,&name))&&name)
    tile.Attach(new Tile(c,name,provider==Identity_LocalUserProvider));
   CoTaskMemFree(sid);CoTaskMemFree(name);
  }
  if(tile){
   *count=1;Ticket t{};
   if(locked(session()))*def=0;
   if(ready(c,t)){*def=0;*automatic=TRUE;}
  }return S_OK;
 }
 HR GetCredentialAt(DWORD n,ICredentialProviderCredential** out)override{
  if(n||!tile)return E_INVALIDARG;return tile.CopyTo(out);
 }
};
struct Factory final:IClassFactory{
 REFS
 HR QueryInterface(REFIID id,void** pp)override{
  *pp=nullptr;if(id!=IID_IUnknown&&id!=IID_IClassFactory)return E_NOINTERFACE;
  *pp=static_cast<IClassFactory*>(this);AddRef();return S_OK;
 }
 HR CreateInstance(IUnknown* outer,REFIID id,void** pp)override{
  if(outer)return CLASS_E_NOAGGREGATION;auto p=new Provider;
  HRESULT hr=p->QueryInterface(id,pp);p->Release();return hr;
 }
 HR LockServer(BOOL)override{return S_OK;}
};
STDAPI DllCanUnloadNow(){return S_FALSE;}
STDAPI DllGetClassObject(REFCLSID id,REFIID iid,void** pp){
 if(id!=cls)return CLASS_E_CLASSNOTAVAILABLE;auto f=new Factory;
 auto hr=f->QueryInterface(iid,pp);f->Release();return hr;
}
