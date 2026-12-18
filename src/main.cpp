#include "phone.h"
#include "face.h"
#include "service.h"
#include "home.h"
#include <thread>
#include <fstream>
#include <lm.h>
#include <winevt.h>
#pragma comment(lib,"wevtapi.lib")
#include <shellapi.h>
#include <shlobj.h>
#pragma comment(lib,"netapi32.lib")
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
HWND ui;
Config edit{};
std::vector<U64> phones;
std::vector<Camera> cams;
bool busy=false;

using home::v;
std::vector<wstring> phoneNames;
int choicePhone=-1,choiceFace=-1;
float scale=1;
int px(int i){return (int)(i*scale+0.5f);}
void repaint(){
 InvalidateRect(ui,nullptr,FALSE);
 for(auto& pos:home::buttons){
  auto h=GetDlgItem(ui,pos.id);if(h){
   home::Panel& panel=pos.id==101?v.phone:v.face;
   wstring label;
   switch(pos.id){
   case 101:case 105:label=(pos.id==101?L"蓝牙手机":L"人脸识别")+wstring(panel.enabled?L"已开启":L"已关闭");break;
   case 103:label=v.phone.device;break;case 106:label=v.face.device;break;
   }
   if(!label.empty())SetWindowTextW(h,label.c_str());
   InvalidateRect(h,nullptr,FALSE);
  }
 }
}
void say(const wstring& s){v.note=s;repaint();}
bool checked(int n){return (n==101?v.phone:v.face).enabled;}
int indexOf(int n){return n==103?choicePhone:choiceFace;}
void check(int n,bool b){(n==101?v.phone:v.face).enabled=b;}
bool running(){
 auto manager=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT);if(!manager)return false;
 auto svc=OpenServiceW(manager,SERVICE,SERVICE_QUERY_STATUS);
 SERVICE_STATUS state{};
 bool ok=svc&&QueryServiceStatus(svc,&state)&&state.dwCurrentState==SERVICE_RUNNING;
 if(svc)CloseServiceHandle(svc);CloseServiceHandle(manager);return ok;
}
void syncView(){
 Config saved{};if(!config(saved))saved=Config{};
 DWORD paused=0;
 v.paused=get(L"Paused",&paused,sizeof paused,PATHKEY);
 v.running=running();DWORD link=0;v.connected=v.running&&get(L"Connected",&link,sizeof link)&&link==1;
 v.phone.saved=saved.address!=0;v.face.saved=saved.camera>=0;
 wchar_t fallback[64]{};swprintf_s(fallback,L"设备尾号 %04X · 未在列表中",(unsigned)(saved.address&0xffff));
 v.phone.bound=fallback;v.face.bound=L"摄像头未在列表中";
 for(size_t i=0;i<phones.size();++i)if(phones[i]==saved.address)v.phone.bound=phoneNames[i];
 for(auto& cam:cams)if(cam.path==saved.device)v.face.bound=cam.label;
 v.phone.available=!phones.empty();v.face.available=!cams.empty();
 v.phone.device=choicePhone>=0?phoneNames[choicePhone]:L"";
 v.face.device=choiceFace>=0?cams[choiceFace].label:L"";
 v.dirty=v.phone.enabled!=v.phone.saved||v.face.enabled!=v.face.saved||v.phone.pending||v.face.pending;
}
void deviceMenu(bool bt){
 const int id=bt?103:106;int count=(int)(bt?phoneNames.size():cams.size());
 if(!count){say(bt?L"请先在 Windows 蓝牙设置中配对手机，再刷新设备。":L"未检测到兼容的实体摄像头，请检查连接后刷新。");return;}
 HMENU m=CreatePopupMenu();
 for(int i=0;i<count;i++){
  wstring name=bt?phoneNames[i]:cams[i].label;
  if(bt){wchar_t suffix[20];swprintf_s(suffix,L"   ·  %04X",(unsigned)(phones[i]&0xffff));name+=suffix;}
  for(size_t a=0;(a=name.find(L'&',a))!=wstring::npos;a+=2)name.insert(a,1,L'&');
  AppendMenuW(m,MF_STRING|(indexOf(id)==i?MF_CHECKED:0),i+1,name.c_str());
 }
 RECT r{};GetWindowRect(GetDlgItem(ui,id),&r);
 int picked=TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,ui,nullptr);DestroyMenu(m);
 if(picked>0&&picked<=count){
  (bt?choicePhone:choiceFace)=picked-1;
  syncView();
  say(bt?L"选择设备不会更改现有绑定。点击“绑定并测试”并核对手机指纹。":L"人脸录入会开启摄像头。请在光线充足时正视镜头并缓慢转头。");
 }
}
void refresh(){
 phones.clear();phoneNames.clear();cams=cameras();

 BLUETOOTH_DEVICE_SEARCH_PARAMS search{sizeof search,TRUE,FALSE,FALSE,FALSE,FALSE,0,nullptr};
 BLUETOOTH_DEVICE_INFO d{sizeof d};auto h=BluetoothFindFirstDevice(&search,&d);
 int a=0,b=0;
 if(h){do{
  if(d.fAuthenticated){
   if(d.Address.ullLong==edit.address)a=(int)phones.size();
   phones.push_back(d.Address.ullLong);
   phoneNames.push_back(d.szName[0]?d.szName:L"已配对设备");
  }
 }while(BluetoothFindNextDevice(h,&d));BluetoothFindDeviceClose(h);}
 for(int i=0;i<(int)cams.size();i++){
  if(cams[i].path==edit.device)b=i;

 }
 choicePhone=phones.empty()?-1:a;choiceFace=cams.empty()?-1:b;syncView();
}
bool unsealFaces(Config& c){
 BYTE buf[4096];DWORD n=sizeof buf;
 if(RegGetValueW(HKEY_LOCAL_MACHINE,PATHKEY,L"Template",RRF_RT_REG_BINARY,nullptr,buf,&n))return false;
 ClearBlob f;DATA_BLOB in{n,buf},e{sizeof c,(BYTE*)&c};
 if(!CryptUnprotectData(&in,nullptr,&e,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&f.b)||f.b.cbData!=sizeof c.face)return false;
 memcpy(c.face,f.b.pbData,sizeof c.face);return true;
}
bool seal(const Config& c,void* p,DWORD n,ClearBlob& out){
 DATA_BLOB in{n,(BYTE*)p},e{sizeof c,(BYTE*)&c};
 return CryptProtectData(&in,L"NearKey",&e,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN|CRYPTPROTECT_LOCAL_MACHINE,&out.b);
}
void erase(){
 RegDeleteKeyValueW(HKEY_LOCAL_MACHINE,PATHKEY,L"Profile");
 RegDeleteKeyValueW(HKEY_LOCAL_MACHINE,PATHKEY,L"Sealed");
 RegDeleteKeyValueW(HKEY_LOCAL_MACHINE,PATHKEY,L"Template");
 RegDeleteKeyValueW(HKEY_LOCAL_MACHINE,PATHKEY,L"Paused");del(L"Grant");del(L"Request");
}
wstring currentSid(){
 HANDLE t;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&t))return {};
 auto sid=tokenSid(t);CloseHandle(t);return sid;
}
struct Profile {
 wstring sam,sid;
 bool linked=false,helloHint=false;
};
Profile profile(){
 Profile p;wchar_t name[256]{};DWORD n=256;
 if(!GetUserNameW(name,&n))return {};
 LPBYTE data=nullptr;
 if(NetUserGetInfo(nullptr,name,23,&data)!=NERR_Success)return {};
 auto u=reinterpret_cast<USER_INFO_23*>(data);
 LPWSTR sid=nullptr;
 if(u->usri23_name&&u->usri23_user_sid&&ConvertSidToStringSidW(u->usri23_user_sid,&sid)){
  p.sid=sid;LocalFree(sid);p.sam=u->usri23_name;
 }
 NetApiBufferFree(data);data=nullptr;
 if(p.sam.empty()||p.sam.size()>=256||p.sid.empty()||p.sid!=currentSid())return {};
 if(!NetUserGetInfo(nullptr,p.sam.c_str(),24,&data)){
  p.linked=reinterpret_cast<USER_INFO_24*>(data)->usri24_internet_identity!=FALSE;
  NetApiBufferFree(data);
 }
 DWORD value=0,size=sizeof value;
 p.helloHint=p.linked&&!RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\PasswordLess\\Device",L"DevicePasswordLessBuildVersion",RRF_RT_REG_DWORD,nullptr,&value,&size)&&value==2;
 return p;
}
struct EventHandle {
 EVT_HANDLE h=nullptr;
 ~EventHandle(){if(h)EvtClose(h);}
};
wstring statusMeaning(DWORD s){
 switch(s){
  case 0xc0000064:return L"Windows 没有识别提交的账户名。";
  case 0xc000006a:return L"Windows 没有接受该账户的密码。请确认 Windows 自带密码登录可用。";
  case 0xc0000234:return L"账户被锁定，请停止尝试。";
  case 0xc0000072:return L"账户已停用。";
  case 0xc000015b:return L"该账户没有相应的登录权限。";
  case 0xc000005e:return L"没有可用的登录服务器。";
  default:return L"仅凭此状态不能确定具体原因。";
 }
}
// Query only the most recent failure from this installed executable. Never render account fields.
wstring recentFailure(){
 const wstring none=L"未找到可读取的近钥失败记录。";
 auto path=dir()+L"NearKey.exe";
 if(path.find(L'\'')!=wstring::npos)return none;
 auto query=L"*[System[(EventID=4625) and TimeCreated[timediff(@SystemTime) <= 86400000]] and EventData[Data[@Name='ProcessName']='"+path+L"']]";
 EventHandle results{EvtQuery(nullptr,L"Security",query.c_str(),EvtQueryChannelPath|EvtQueryReverseDirection)},ev;
 DWORD count=0;
 if(!results.h||!EvtNext(results.h,1,&ev.h,500,0,&count)||count!=1)return none;
 LPCWSTR fields[]={L"Event/EventData/Data[@Name='Status']",L"Event/EventData/Data[@Name='SubStatus']"};
 EventHandle ctx{EvtCreateRenderContext(2,fields,EvtRenderContextValues)};
 EVT_VARIANT entries[64]{};DWORD used=0;
 if(!ctx.h||!EvtRender(ctx.h,ev.h,EvtRenderEventValues,sizeof entries,entries,&used,&count)||count!=2)return none;
 auto code=[](EVT_VARIANT& v)->DWORD{
   if(v.Type==EvtVarTypeUInt32||v.Type==EvtVarTypeHexInt32)return v.UInt32Val;
   if(v.Type==EvtVarTypeString&&v.StringVal)return wcstoul(v.StringVal,nullptr,0);
   return 0;
 };
 DWORD primary=code(entries[0]),detail=code(entries[1]);if(!primary&&!detail)return none;
 wchar_t text[120];swprintf_s(text,L"过去 24 小时内的最近一次近钥失败（可能来自旧版本）\n0x%08X / 0x%08X\n",primary,detail);
 return wstring(text)+statusMeaning(detail?detail:primary);
}
void diagnoseAccount(){
 Profile p=profile();
 wstring text=p.sam.empty()?L"无法确认当前用户的本机账户映射。":p.linked?L"微软账户与本机用户的身份标识一致。":L"已确认当前本地用户。";
 if(p.helloHint)text+=L"\n检测到仅允许 Windows Hello 登录的配置提示。请在“设置 → 账户 → 登录选项”中核实。此提示本身不能确定 1326 的原因。";
 text+=L"\n\n"+recentFailure()+L"\n\n本次检查没有验证密码。若系统不提供密码登录，请保留原有登录方式，勿反复尝试。";
 MessageBoxW(ui,text.c_str(),L"近钥 · 账户检查",MB_OK|MB_ICONINFORMATION);
}

struct Confirm {
 wchar_t pass[512]{};
 wstring account,change;
 ~Confirm(){SecureZeroMemory(pass,sizeof pass);}
};
INT_PTR CALLBACK confirm(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  auto c=(Confirm*)lp;SetWindowLongPtrW(w,DWLP_USER,lp);
  SetDlgItemTextW(w,108,c->account.c_str());SetDlgItemTextW(w,115,c->change.c_str());
  SendDlgItemMessageW(w,109,EM_SETLIMITTEXT,511,0);return TRUE;
 }
 if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){SetDlgItemTextW(w,109,L"");EndDialog(w,0);return TRUE;}
 if(msg==WM_COMMAND&&LOWORD(wp)==IDOK){
  auto c=(Confirm*)GetWindowLongPtrW(w,DWLP_USER);
  if(!GetDlgItemTextW(w,109,c->pass,512)){SetFocus(GetDlgItem(w,109));return TRUE;}
  SetDlgItemTextW(w,109,L"");EndDialog(w,1);return TRUE;
 }
 return FALSE;
}
bool save(){
 bool bt=checked(101),face=checked(105);
 if(!bt&&!face){say(L"至少选择一种方式。要停用请点“清除绑定”。");return false;}
 if(bt&&(!edit.address||indexOf(103)<0||phones[indexOf(103)]!=edit.address)){say(L"请先绑定所选手机并核对指纹。");return false;}
 if(face&&(edit.camera<0||indexOf(106)<0||cams[indexOf(106)].path!=edit.device)){say(L"请先在所选摄像头上录入人脸。");return false;}
 Config c=edit;if(!bt){c.address=0;SecureZeroMemory(c.pub,sizeof c.pub);}
 if(!face){c.camera=-1;SecureZeroMemory(c.device,sizeof c.device);}
 SecureZeroMemory(c.face,sizeof c.face);
 if(!randomData(&c.id,sizeof c.id)||!c.id)return false;
 const auto p=profile();
 if(p.sam.empty()){say(L"未能确认当前 Windows 用户，未尝试登录。");return false;}
 Confirm consent;
 consent.account=(p.linked?L"微软账户  ·  ":L"本地账户  ·  ")+p.sam;
 consent.change=bt?(face?L"启用手机和人脸，其中任一验证通过即可解锁。":L"仅启用蓝牙手机。"):L"仅启用人脸识别。";
 if(!bt&&v.phone.saved)consent.change+=L"保存后将移除手机绑定。";
 if(!face&&v.face.saved)consent.change+=L"保存后将移除已录入的人脸。";
 if(DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(200),ui,confirm,(LPARAM)&consent)!=1)return false;
 auto& pass=consent.pass;auto count=(DWORD)wcslen(pass);
 HANDLE token=nullptr;
 // One interactive check, pinned to the local SAM identity of this token.
 bool ok=LogonUserW(p.sam.c_str(),L".",pass,LOGON32_LOGON_INTERACTIVE,LOGON32_PROVIDER_DEFAULT,&token)!=FALSE;
 DWORD code=ok?ERROR_SUCCESS:GetLastError();const auto& sid=p.sid;
 if(ok){ok=!sid.empty()&&tokenSid(token)==sid;CloseHandle(token);if(!ok)code=ERROR_ACCESS_DENIED;}
 ClearBlob sealed,tpl;
 if(ok){
  wcscpy_s(c.sid,sid.c_str());wcscpy_s(c.user,p.sam.c_str());
  ok=seal(c,pass,(count+1)*sizeof(wchar_t),sealed);
  if(!ok)code=GetLastError();
 }
 SecureZeroMemory(pass,sizeof pass);
 if(!ok){say(code==ERROR_LOGON_FAILURE?L"Windows 拒绝了密码登录（1326）。未保存、未重试。请点“账户检查”查看原因。":L"无法完成账户验证或加密，未更改设置。错误 "+std::to_wstring(code)+L"。");return false;}
 if(face&&!seal(c,edit.face,sizeof edit.face,tpl)){say(L"无法保护人脸数据，未更改设置。");return false;}
 erase();
 if(!put(L"Sealed",sealed.b.pbData,sealed.b.cbData,PATHKEY)||(face&&!put(L"Template",tpl.b.pbData,tpl.b.cbData,PATHKEY))||!put(L"Profile",&c,sizeof c,PATHKEY)){
  erase();say(L"写入失败，近钥已停用。请检查安装和权限。");return false;}
 ClearBlob test;
 if(!loadSecret(c,test)){erase();say(L"加密验证失败，已停用。");return false;}
 if(face)memcpy(c.face,edit.face,sizeof c.face);edit=c;v.phone.pending=v.face.pending=false;syncView();
 say(L"已保存。按 Win + L 锁定，在近钥登录界面留空按 Enter 验证。");return true;
}
wstring message(int code){
 switch(code){
 case 1:return L"正在验证，或上次验证尚未完成。";
 case 10:return L"所选手机尚未通过系统蓝牙配对。";
 case 11:case 12:return L"未连接到手机。请检查手机端服务、配对和后台耗电设置。";
 case 13:return L"手机未授权或签名无效。请检查所选电脑及手机锁屏设置。";
 case 15:return L"长连接不可用，请检查手机端版本和蓝牙状态。";
 case 14:return L"手机密钥已变化，请重新绑定并核对指纹。";
 case 20:case 21:case 22:return L"无法打开已选摄像头。检查隐私权限、设备占用或锁屏时的驱动限制。";
 case 23:return L"未通过人脸验证。请改善光线，单人面对镜头并轻微转头。";
 case 24:return L"模型读取或图像处理失败，请检查安装文件。";
 case 90:return L"验证超时，请检查手机和摄像头。";
 case 100:return L"最近一次验证通过 · 蓝牙手机";
 case 101:return L"最近一次验证通过 · 人脸识别";
 default:return L"无验证记录，或验证组件未正常启动。";
 }
}
void status(){
 DWORD p=0,r[2]{};Config c{};
 if(!config(c)){say(L"尚未启用。请先完成手机绑定或人脸录入，再保存设置。");return;}
 if(get(L"Paused",&p,sizeof p,PATHKEY)){say(L"Windows 拒绝登录，自动验证已暂停。请重新输入正确的账户密码并保存。");return;}
 if(get(L"Result",r,sizeof r))say(message(r[0]));else say(L"设备已保存。按 Win + L 锁定，在近钥登录界面按 Enter 验证。");
}
void job(bool bt){
 int i=indexOf(bt?103:106);
 if(i<0){say(bt?L"请先在 Windows 设置中配对手机，之后点“刷新设备”。":L"没有检测到 USB 内置或外置实体摄像头。");return;}
 Config candidate=edit;
 if(bt){candidate.address=phones[i];say(L"连接手机中… 请确认手机端已开启，且已选择本电脑。");}
 else{
  if(cams[i].path.size()>=512)return;
  candidate.camera=cams[i].index;wcscpy_s(candidate.device,cams[i].path.c_str());
  say(L"正在录入并复验。请持续面对镜头，缓慢向两侧转头约 10 秒。");
 }
 busy=true;v.busy=bt?1:2;for(auto& item:home::buttons)EnableWindow(GetDlgItem(ui,item.id),FALSE);repaint();
 std::thread([candidate,bt]()mutable{
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  int code=bt?phone(candidate,true):vision(candidate,true);
  if(!bt&&!code)code=vision(candidate,false);
  CoUninitialize();SendMessageW(ui,WM_APP+1,code+(bt?1000:0),(LPARAM)&candidate);
  SecureZeroMemory(&candidate,sizeof candidate);
 }).detach();
}

void layout(HWND w){
 const auto dpi=GetDpiForWindow(w);
 RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
 int aw=area.right-area.left,ah=area.bottom-area.top;
 scale=std::min({dpi/96.f,(aw-30.f)/home::W,(ah-80.f)/home::H});
 RECT r{0,0,px(home::W),px(home::H)};
 AdjustWindowRectExForDpi(&r,GetWindowLongW(w,GWL_STYLE),FALSE,GetWindowLongW(w,GWL_EXSTYLE),dpi);
 int width=r.right-r.left,height=r.bottom-r.top;
 SetWindowPos(w,nullptr,area.left+(aw-width)/2,area.top+(ah-height)/2,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
 for(auto& pos:home::buttons){
  auto ctrl=GetDlgItem(w,pos.id);
  if(!ctrl){

   Gdiplus::Bitmap sample(2,2);Gdiplus::Graphics g(&sample);home::Draw painter(g);
   ctrl=CreateWindowExW(0,L"BUTTON",painter.title(pos.id,v).c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,1,1,w,(HMENU)(INT_PTR)pos.id,GetModuleHandleW(nullptr),nullptr);
  }
  SetWindowPos(ctrl,nullptr,px(pos.x),px(pos.y),px(pos.w),px(pos.h),SWP_NOZORDER|SWP_NOACTIVATE);
 }
}
void paint(HDC hdc,int w,int h,const home::Pos* ctl,DWORD state){
 if(w<=0||h<=0)return;
 Gdiplus::Bitmap buffer(w,h,PixelFormat32bppPARGB);
 {Gdiplus::Graphics g(&buffer);g.ScaleTransform(scale,scale);home::Draw d(g);
  if(ctl)d.button(*ctl,v,state&ODS_SELECTED,(state&ODS_FOCUS)&&!(state&ODS_NOFOCUSRECT),state&ODS_DISABLED);
  else d.body(v);
 }
 Gdiplus::Graphics display(hdc);display.DrawImage(&buffer,0,0,w,h);
}
INT_PTR CALLBACK dialog(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  ui=wnd;auto p=profile();
  if(config(edit)&&edit.camera>=0&&!unsealFaces(edit))edit.camera=-1;
  check(101,edit.address!=0);check(105,edit.camera>=0);refresh();layout(ui);status();
  if(p.helloHint&&!v.phone.saved&&!v.face.saved)say(L"请先点“账户检查”，确认系统允许密码登录。");
  SetTimer(ui,20,1800,nullptr);
  SetFocus(GetDlgItem(ui,102));return FALSE;
 }
 if(msg==WM_TIMER&&wp==20&&!busy){
  bool before=v.running,paused=v.paused,connected=v.connected;syncView();if(before!=v.running||paused!=v.paused||connected!=v.connected)repaint();return TRUE;
 }
 if(msg==WM_ERASEBKGND)return TRUE;
 if(msg==WM_PAINT){
  PAINTSTRUCT ps;HDC dc=BeginPaint(wnd,&ps);RECT rc;GetClientRect(wnd,&rc);
  paint(dc,rc.right,rc.bottom,nullptr,0);EndPaint(wnd,&ps);return TRUE;
 }
 if(msg==WM_DRAWITEM){
  auto info=(DRAWITEMSTRUCT*)lp;
  for(auto& pos:home::buttons)if(pos.id==(int)info->CtlID){
   paint(info->hDC,info->rcItem.right,info->rcItem.bottom,&pos,info->itemState);return TRUE;
  }
 }
 if(msg==WM_CLOSE|| (msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){if(!busy)EndDialog(wnd,0);return TRUE;}
 if(msg==WM_APP+1){
  busy=false;v.busy=0;for(auto& item:home::buttons)EnableWindow(GetDlgItem(ui,item.id),TRUE);
  Config& candidate=*(Config*)lp;bool bt=wp>=1000;int code=wp%1000;
  if(code)say(message(code));
  else if(bt){
   auto fp=fingerprint(candidate.pub);
   if(!fp.empty()&&MessageBoxW(wnd,(L"请对照手机上的密钥指纹\n\n"+fp+L"\n\n两边完全一致吗？").c_str(),L"核对手机",MB_YESNO|MB_DEFBUTTON2)==IDYES){
    edit=candidate;check(101,true);v.phone.pending=true;syncView();say(L"手机签名验证通过。请点“保存设置”完成配置。");
   }else say(L"已取消绑定。");
  }else{edit=candidate;check(105,true);v.face.pending=true;syncView();say(L"人脸录入与复验通过。请点“保存设置”完成配置。");}
  return TRUE;
 }
 if(msg==WM_COMMAND&&!busy&&HIWORD(wp)==BN_CLICKED){
  switch(LOWORD(wp)){
   case 101:case 105:{
    int id=LOWORD(wp);check(id,!checked(id));syncView();
    say(!checked(id)?L"关闭后点“保存设置”才会生效，并移除对应绑定。":id==105?L"普通摄像头可能被照片或视频骗过，请谨慎使用。":L"蓝牙可能穿墙。手机在附近时，其他人也可能唤醒电脑。");break;}
   case 103:case 106:deviceMenu(LOWORD(wp)==103);break;
   case 102:refresh();say(L"已刷新。下拉列表显示本机配对设备，只有通过验证并保存的手机才是钥匙。");break;
   case 104:job(true);break;case 107:job(false);break;
   case 111:if(MessageBoxW(wnd,L"清除本机全部近钥配置、加密密码和人脸特征？",L"停用近钥",MB_YESNO|MB_DEFBUTTON2)==IDYES){
    erase();edit=Config{};check(101,false);check(105,false);v.phone.pending=v.face.pending=false;syncView();status();}break;
   case 112:syncView();status();break;case 113:save();break;case 114:diagnoseAccount();break;
  }
 }return FALSE;
}
int selftest(){
 try{
  Config c{};c.id=7;c.address=1;Ticket t{9000,7,1,1};
  if(!fresh(t,c,1,9200)||fresh(t,c,2,9300)||fresh(t,c,1,24000)||fresh(t,c,1,8900))return 51;
  t.id=2;if(fresh(t,c,1,9200))return 52;
  Engine engine;float f[128]{},pose;
  if(engine.feature(cv::Mat::zeros(320,320,CV_8UC3),f,pose))return 53;
  cv::Mat crop(112,112,CV_8UC3),feat;cv::randu(crop,0,255);engine.rec->feature(crop,feat);if(feat.total()!=128)return 54;
  f[1]=1;if(matchFace(c.face,f))return 55;c.face[0][1]=c.face[1][1]=1;if(!matchFace(c.face,f))return 56;
  std::ifstream in("signature.bin",std::ios::binary);BYTE data[164];if(!in.read((char*)data,164))return 57;
  if(!verify(data,data+64,data+100))return 58;data[68]^=1;if(verify(data,data+64,data+100))return 59;
  wchar_t demo[]=L"mock-password";ClearBlob sealed,plain;
  if(!seal(c,demo,sizeof demo,sealed))return 60;
  DATA_BLOB entropy{sizeof c,(BYTE*)&c};
  if(!CryptUnprotectData(&sealed.b,nullptr,&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain.b)||plain.b.cbData!=sizeof demo||memcmp(plain.b.pbData,demo,sizeof demo))return 61;
  return 0;
 }catch(...){return 62;}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR arg,int){
 wstring command(arg?arg:L"");StrTrimW(command.data(),L" \t\r\n");arg=command.data();
 SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);SetCurrentDirectoryW(dir().c_str());
 if(!wcscmp(arg,L"/service"))return svc::run();
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 if(!wcscmp(arg,L"/selftest"))return selftest();
 if(!wcscmp(arg,L"/checkaccount")){
  auto p=profile();
  if(p.sam.empty())return 10;
  if(statusMeaning(0xc0000064)==statusMeaning(0xc000006a))return 11;
  return p.linked?(p.helloHint?3:2):1;
 }
 if(!wcscmp(arg,L"/inventory")){
  int count=(int)cameras().size();
  BLUETOOTH_FIND_RADIO_PARAMS p{sizeof p};HANDLE radio=nullptr;
  auto h=BluetoothFindFirstRadio(&p,&radio);
  if(h){BluetoothFindRadioClose(h);CloseHandle(radio);}
  return (count>0?1:0)|(h?2:0);
 }
 if(!wcscmp(arg,L"/phone")||!wcscmp(arg,L"/face")){
  Config c{};if(!config(c))return 80;
  int result;
  if(!wcscmp(arg,L"/phone"))result=phone(c,false);
  else{if(c.camera<0||!unsealFaces(c))return 81;result=vision(c,false);}
  return result==0?73:result;
 }
 if(*arg)return ERROR_INVALID_PARAMETER;
 if(!IsUserAnAdmin()){
  SHELLEXECUTEINFOW s{sizeof s};s.lpVerb=L"runas";auto path=dir()+L"NearKey.exe";s.lpFile=path.c_str();s.nShow=SW_SHOWNORMAL;
  ShellExecuteExW(&s);return 0;
 }
 HKEY k;if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,PATHKEY,0,KEY_WRITE,&k)){MessageBoxW(nullptr,L"请先运行安装脚本。",L"近钥",0);return 1;}RegCloseKey(k);
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
 Gdiplus::GdiplusStartupInput gs;ULONG_PTR token=0;
 if(Gdiplus::GdiplusStartup(&token,&gs,nullptr)!=Gdiplus::Ok)return 91;
 DialogBoxW(instance,MAKEINTRESOURCEW(100),nullptr,dialog);
 Gdiplus::GdiplusShutdown(token);CoUninitialize();return 0;
}
