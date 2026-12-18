#pragma once
#include "common.h"
#include <opencv2/opencv.hpp>
#include <dshow.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
struct Camera{int index;wstring label,path;};
inline std::vector<Camera> cameras(){
 std::vector<Camera> out;ComPtr<ICreateDevEnum> sys;ComPtr<IEnumMoniker> en;
 if(FAILED(CoCreateInstance(CLSID_SystemDeviceEnum,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&sys)))||
 sys->CreateClassEnumerator(CLSID_VideoInputDeviceCategory,&en,0)!=S_OK)return out;
 ComPtr<IMoniker> mon;
 for(int i=0;en->Next(1,mon.ReleaseAndGetAddressOf(),nullptr)==S_OK;i++){
  ComPtr<IPropertyBag> bag;
  if(FAILED(mon->BindToStorage(nullptr,nullptr,IID_PPV_ARGS(&bag))))continue;
  VARIANT name{},path{};
  if(SUCCEEDED(bag->Read(L"FriendlyName",&name,nullptr))&&SUCCEEDED(bag->Read(L"DevicePath",&path,nullptr))
   &&name.vt==VT_BSTR&&path.vt==VT_BSTR&&StrStrIW(path.bstrVal,L"usb#vid_"))
    out.push_back({i,name.bstrVal,path.bstrVal});
  VariantClear(&path);VariantClear(&name);
 }return out;
}
inline bool matchFace(const float (&refs)[3][128],const float* data){
 int ok=0;
 for(auto& ref:refs){double sim=0;for(int i=0;i<128;i++)sim+=ref[i]*data[i];if(sim>=0.56&&sim<=1.001)ok++;}
 return ok>=2;
}
inline cv::Mat model(const wchar_t* file){
 HANDLE f=CreateFileW((dir()+file).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
 if(f==INVALID_HANDLE_VALUE)throw 1;
 DWORD size=GetFileSize(f,nullptr),read=0;
 if(size>50000000){CloseHandle(f);throw 1;}
 cv::Mat data(1,(int)size,CV_8U);BOOL ok=ReadFile(f,data.data,size,&read,nullptr);CloseHandle(f);
 if(!ok||read!=size)throw 1;return data;
}
struct Engine{
 cv::Ptr<cv::FaceDetectorYN> det;
 cv::Ptr<cv::FaceRecognizerSF> rec;
 Engine(){
  cv::setNumThreads(2);auto a=model(L"yunet.onnx"),b=model(L"sface.onnx");
  det=cv::FaceDetectorYN::create("onnx",std::vector<uchar>(a.datastart,a.dataend),{},cv::Size(320,240),.88f);
  rec=cv::FaceRecognizerSF::create("onnx",std::vector<uchar>(b.datastart,b.dataend),{});
 }
 bool feature(cv::Mat im,float* dest,float& pose){
  cv::Mat faces,crop,feat;
  det->setInputSize(im.size());det->detect(im,faces);
  if(faces.rows!=1)return false;
  auto p=faces.ptr<float>();if(p[2]<im.cols*.18||p[3]<im.rows*.26||p[0]<0||p[1]<0||p[0]+p[2]>=im.cols||p[1]+p[3]>=im.rows)return false;
  pose=(p[8]-(p[4]+p[6])*.5f)/p[2];
  if(std::abs(pose)>.19)return false;
  rec->alignCrop(im,faces.row(0),crop);rec->feature(crop,feat);
  if(feat.total()!=128||feat.type()!=CV_32F||!cv::checkRange(feat)||cv::norm(feat)<.001)return false;
  cv::normalize(feat,feat);memcpy(dest,feat.ptr<float>(),128*sizeof(float));return true;
 }
};
inline int vision(Config& c,bool enroll){
 try{
  int idx=-1;for(auto& cam:cameras())if(cam.path==c.device)idx=cam.index;
  if(idx<0)return 20;
  cv::VideoCapture cap(idx,cv::CAP_DSHOW);if(!cap.isOpened())return 21;
  Engine engine;int count=0;float first=0;U64 start=GetTickCount64(),last=0;
  while(GetTickCount64()-start<(enroll?15500:9500)){
   cv::Mat im;if(!cap.read(im)||im.empty())return 22;
   if(GetTickCount64()-last<(enroll?570:200))continue;
   if(im.cols>640)cv::resize(im,im,cv::Size(640,(im.rows*640/im.cols)&~1));
   float f[128]{},pose=0;
   if(!engine.feature(im,f,pose)){count=0;continue;}
   if(enroll&&count>0){
    double sim=0;for(int j=0;j<128;j++)sim+=c.face[0][j]*f[j];if(sim<.58){count=0;continue;}
   }
   if(!enroll&&!matchFace(c.face,f)){count=0;continue;}
   if(!count)first=pose;last=GetTickCount64();
   if(enroll)memcpy(c.face[count],f,sizeof f);
   count++;
   if(enroll&&count==3)return 0;
   if(!enroll&&count>=3&&std::abs(first-pose)>.012f)return 0;
  }return 23;
 }catch(...){return 24;}
}
