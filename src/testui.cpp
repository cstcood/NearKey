#define wWinMain unusedWinMain
#include "main.cpp"
#undef wWinMain
int wmain(){
 Gdiplus::GdiplusStartupInput gs;ULONG_PTR token=0;
 if(Gdiplus::GdiplusStartup(&token,&gs,nullptr)!=Gdiplus::Ok)return 91;
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 auto mod=GetModuleHandleW(nullptr);
 auto w=CreateDialogParamW(mod,MAKEINTRESOURCEW(100),nullptr,dialog,0);
 if(!w||IsWindowVisible(w))return 1;
 RECT client{};GetClientRect(w,&client);
 for(auto& item:home::buttons){
  auto c=GetDlgItem(w,item.id);
  if(!c||(GetWindowLongW(c,GWL_STYLE)&BS_TYPEMASK)!=BS_OWNERDRAW)return 2;
  RECT r;GetWindowRect(c,&r);MapWindowPoints(nullptr,w,(POINT*)&r,2);
  if(r.left<0||r.right>client.right||r.top<0||r.bottom>client.bottom)return 3;
 }
 bool before=checked(101);SendDlgItemMessageW(w,101,BM_CLICK,0,0);
 if(before==checked(101))return 4;
 SendDlgItemMessageW(w,101,BM_CLICK,0,0);if(before!=checked(101))return 5;
 Confirm test;test.account=L"Test";test.change=L"Test";
 HWND sub=CreateDialogParamW(mod,MAKEINTRESOURCEW(200),w,confirm,(LPARAM)&test);
 if(!sub||IsWindowVisible(sub)||!GetDlgItem(sub,109)||!(GetWindowLongW(GetDlgItem(sub,109),GWL_STYLE)&ES_PASSWORD))return 6;
 DestroyWindow(sub);DestroyWindow(w);CoUninitialize();Gdiplus::GdiplusShutdown(token);
 puts("Hidden Win32 dialog: 11 controls inside bounds, switches and separate password dialog PASS");
}
