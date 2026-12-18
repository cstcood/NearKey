#pragma once
#include <objidl.h>
#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")
namespace home {
using namespace Gdiplus;
using std::wstring;
constexpr int W=800,H=610;
constexpr DWORD ink=0x132d34,muted=0x526b72,pale=0xf3f6f7,teal=0x006c60,line=0xdce5e7,white=0xffffff;
struct Panel {
 bool saved=false,enabled=false,pending=false,available=false;
 wstring bound,device;
};
struct View {
 Panel phone,face;
 bool connected=false,running=false,paused=false,dirty=false;
 int busy=0;
 wstring note;
} v;
struct Pos {int id,x,y,w,h;};
constexpr Pos buttons[]={
 {102,541,17,112,36},{114,663,17,109,36},
 {101,318,238,46,28},{103,48,333,318,40},{104,48,385,318,39},
 {105,704,238,46,28},{106,434,333,318,40},{107,434,385,318,39},
 {112,662,472,91,32},{111,26,553,100,39},{113,628,548,144,44}
};
inline Color col(DWORD c){return Color(0xff000000|c);}
struct Draw {
 Graphics& g;
 Draw(Graphics& a):g(a){
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
  g.SetPixelOffsetMode(PixelOffsetModeHalf);
 }
 void box(float x,float y,float w,float h,float r,DWORD bg,DWORD edge=0,float thick=1){
  GraphicsPath p;float d=2*r;
  p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
  if(bg){SolidBrush b(col(bg));g.FillPath(&b,&p);}
  if(edge){Pen q(col(edge),thick);g.DrawPath(&q,&p);}
 }
 void dot(float x,float y,float r,DWORD color){SolidBrush b(col(color));g.FillEllipse(&b,x-r,y-r,2*r,2*r);}
 void stroke(float x,float y,float x1,float y1,DWORD color,float w=1.8f){
  Pen p(col(color),w);p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);g.DrawLine(&p,x,y,x1,y1);
 }
 void text(const wstring& s,float x,float y,float width,float height,float size,DWORD color,bool bold=false,int align=0,bool wrap=false){
  Font font(L"Microsoft YaHei UI",size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
  SolidBrush brush(col(color));StringFormat f;
  f.SetAlignment(align==1?StringAlignmentCenter:align==2?StringAlignmentFar:StringAlignmentNear);
  f.SetLineAlignment(StringAlignmentCenter);f.SetTrimming(StringTrimmingEllipsisCharacter);
  if(!wrap)f.SetFormatFlags(StringFormatFlagsNoWrap);
  g.DrawString(s.c_str(),-1,&font,RectF(x,y,width,height),&f,&brush);
 }
 void phone(float x,float y,DWORD c){
  box(x-7,y-12,14,24,3,0,c,2);stroke(x-2,y+8,x+2,y+8,c,1.6f);
 }
 void face(float x,float y,DWORD c){
  for(int a:{-1,1})for(int b:{-1,1}){
   stroke(x+11*a,y+6*b,x+11*a,y+11*b,c,2);stroke(x+6*a,y+11*b,x+11*a,y+11*b,c,2);
  }
  dot(x-4,y-3,1.4f,c);dot(x+4,y-3,1.4f,c);Pen p(col(c),2);g.DrawArc(&p,x-5,y-3,10.f,9.f,30.f,120.f);
 }
 void emblem(float x,float y){
  box(x,y,37,37,11,teal);stroke(x+11,y+26,x+11,y+11,white,3);stroke(x+11,y+11,x+26,y+26,white,3);stroke(x+26,y+26,x+26,y+11,white,3);
 }
 void card(float x,const Panel& p,bool bt){
  box(x,222,358,225,16,white,line);
  box(x+20,235,36,36,10,bt?0xe3f6f1:0xe9efff);
  if(bt)phone(x+38,253,teal);else face(x+38,253,0x405fb3);
  text(bt?L"蓝牙手机":L"人脸识别",x+66,235,120,36,18,ink,true);
  if(!bt)text(L"实验性",x+150,236,54,34,12,0x87540a);
  text(p.enabled?L"开启":L"关闭",x+232,236,48,33,13,p.enabled?teal:muted,false,2);
  auto badge=p.saved?(bt?L"已绑定":L"已录入"):(bt?L"未绑定":L"未录入");
  box(x+20,285,60,25,7,p.saved?0xe1f5ec:0xeff2f4);
  text(badge,x+20,285,60,25,13,p.saved?0x08644f:muted,true,1);
  text(p.saved?p.bound:(bt?L"尚未绑定手机":L"尚未保存人脸特征"),x+89,281,250,32,15,p.saved?ink:muted,p.saved);
  text(p.pending?L"测试通过，等待保存":bt&&p.saved&&v.running&&!v.paused?(v.connected?L"已连接 · 等待验证":L"等待连接或重试"):p.available?(bt?L"选择已配对的设备":L"选择摄像头"):(bt?L"未检测到配对设备":L"未检测到摄像头"),x+20,310,315,22,12,p.pending?0x98520a:bt&&p.saved&&v.connected?teal:muted);
 }
 void body(const View& s){
  g.Clear(col(pale));emblem(28,17);
  text(L"近钥",77,13,60,42,24,ink,true);text(L"NearKey PC",142,18,150,36,16,muted);
  const bool saved=s.phone.saved||s.face.saved;
  const bool live=saved&&s.running&&!s.paused;
  DWORD green=0x0b403f;
  box(28,71,744,112,18,green);
  // Concentric arcs around the local lock mark.
  for(int r:{42,58,76,94}){
   Pen ring(Color(55,93,195,173),1.4f);
   float angle=r==42?360.f:r==58?128.f:r==76?90.f:70.f;
   for(int a:{0,180})g.DrawArc(&ring,655-r,127-r,2*r,2*r,float(a)-angle/2,angle);
  }
  Pen shackle(col(0xa4efd8),4);
  g.DrawArc(&shackle,643,104,24,26,180,180);
  stroke(643,117,643,126,0xa4efd8,4);stroke(667,117,667,126,0xa4efd8,4);
  box(635,121,40,30,7,0xa4efd8);dot(655,134,3.4f,green);stroke(655,134,655,141,green,3);
  dot(56,108,5,live?0x78edba:0xffcf82);
  text(!s.running?L"服务未运行":s.paused?L"解锁已暂停":!saved?L"尚未启用解锁":L"解锁已启用",72,86,180,43,25,white,true);
  if(s.dirty){box(257,96,82,25,9,0xfbe5b6);text(L"有未保存修改",257,96,82,25,12,0x774209,true,1);}
  wstring desc=!s.running?L"请检查 NearKeyPC 服务。原有的 Windows 登录方式仍可使用。":s.paused?L"请使用原有方式登录，检查账户后重新保存。":!saved?L"先绑定手机或录入人脸，再保存设置。":s.phone.saved&&s.face.saved?L"手机或人脸任一通过即可解锁":s.phone.saved?L"使用已绑定的蓝牙手机解锁":L"使用已录入的人脸解锁";
  if(live)desc+=L"   ·   在近钥登录界面按 Enter";
  text(desc,51,130,503,31,15,0xd0e9e5);
  text(L"解锁方式",29,188,160,30,16,ink,true);
  text(L"开关和设备变更在保存后生效",406,188,365,30,13,muted,false,2);
  card(28,s.phone,true);card(414,s.face,false);
  box(28,459,744,59,12,0xe8eff1);
  text(s.note,46,462,602,53,14,0x314e55,false,0,true);
  stroke(29,535,771,535,line,1);
  text(s.dirty?L"保存时需要验证 Windows 账户密码":s.phone.saved?L"手机在附近时，他人也可能唤醒并进入电脑。":s.face.saved?L"普通摄像头可能被照片或视频骗过。":L"已有的 Windows 登录方式会保留。",137,548,474,44,13,muted,false,2);
 }
 wstring title(int id,const View& s){
  const auto& p=id>=105?s.face:s.phone;
  switch(id){
   case 102:return L"刷新设备";case 114:return L"账户检查";
   case 101:case 105:return p.enabled?L"已开启":L"已关闭";
   case 103:case 106:return p.device.empty()?(id==103?L"请先在系统设置中配对手机":L"未找到摄像头"):p.device;
   case 104:return s.busy==1?L"正在连接手机…":L"绑定并测试";
   case 107:return s.busy==2?L"正在识别人脸…":s.face.saved?L"重新录入并测试":L"录入并测试";
   case 111:return L"清除绑定";case 112:return L"查看状态";case 113:return L"保存设置";
   default:return {};
  }
 }
 void button(const Pos& p,const View& s,bool down=false,bool focus=false,bool disabled=false){
  int id=p.id;float w=(float)p.w,h=(float)p.h;
  bool combo=id==103||id==106,card=id>=103&&id<=107;
  g.Clear(col(card||id==101?white:id==112?0xe8eff1:pale));
  if(id==101||id==105){
   bool on=id==101?s.phone.enabled:s.face.enabled;
   box(2,3,w-4,h-6,11,on?teal:0x9baeb2);
   dot(on?w-13:13,h/2,8,white);
  }else{
   DWORD fill=id==113?teal:id==104||id==107?0xe4f4ef:id==112||id==111?0:white;
   if(down)fill=id==113?0x005145:0xd4e7e4;
   DWORD foreground=id==113?white:id==111?0xac423e:combo?ink:teal;
   if(disabled&&id!=113)foreground=0x85989d;
   if(fill)box(1,1,w-2,h-2,9,fill,combo||id==102||id==114?0xcbd9db:0);
   text(title(id,s),combo?13.f:0.f,0,combo?w-44:w,h,id==113?16.f:14.f,foreground,!combo,combo?0:1);
   if(combo){stroke(w-25,18,w-20,23,muted);stroke(w-20,23,w-15,18,muted);}
  }
  if(focus)box(2,2,w-4,h-4,9,0,id==113?0x92ebdc:0x4276ca,2);
 }
};
}
