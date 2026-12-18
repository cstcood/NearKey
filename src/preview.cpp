#include "common.h"
#include "home.h"
using namespace home;
int wmain(){
 ULONG_PTR token;GdiplusStartupInput startup;GdiplusStartup(&token,&startup,nullptr);
 v.connected=true;v.running=true;v.phone={true,true,false,true,L"Xiaomi 15 Pro",L"Xiaomi 15 Pro"};
 v.face={true,true,false,true,L"Integrated Camera",L"Integrated Camera"};
 v.note=L"最近一次验证通过 · 蓝牙手机";
 CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
 for(int i=0;i<3;i++){
  if(i==1){v.phone={};v.face={false,false,false,true,L"",L"Integrated Camera"};v.note=L"尚未启用。请先完成手机绑定或人脸录入，再保存设置。";}
  if(i==2){v.face.enabled=v.face.pending=v.dirty=true;v.note=L"人脸录入与复验通过。请点“保存设置”完成配置。";}
  Bitmap b(W,H);Graphics g(&b);Draw d(g);d.body(v);
  for(auto& ctl:buttons){
   Bitmap child(ctl.w,ctl.h);Graphics sub(&child);Draw childDraw(sub);childDraw.button(ctl,v);g.DrawImage(&child,ctl.x,ctl.y,ctl.w,ctl.h);
  }
  b.Save((L"screen"+std::to_wstring(i)+L".png").c_str(),&png);
 }
 GdiplusShutdown(token);
}
