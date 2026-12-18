#include "provider.cpp"
#include <cstdio>
int wmain(){
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 auto lib=LoadLibraryW(L"bin\\NearKeyProvider.dll");if(!lib)return 1;
 auto factory=(decltype(&DllGetClassObject))GetProcAddress(lib,"DllGetClassObject");
 if(!factory)return 2;
 ComPtr<IClassFactory> f;ComPtr<ICredentialProvider> p;
 if(FAILED(factory(cls,IID_PPV_ARGS(&f)))||FAILED(f->CreateInstance(nullptr,IID_PPV_ARGS(&p))))return 3;
 DWORD n=0,def;BOOL aut;
 if(p->SetUsageScenario(CPUS_CREDUI,0)!=E_NOTIMPL||p->GetFieldDescriptorCount(&n)!=S_OK||n!=6)return 4;
 for(DWORD i=0;i<n;i++){
 CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* d=nullptr;
 if(p->GetFieldDescriptorAt(i,&d)!=S_OK||!d||d->dwFieldID!=i)return 5;
 if((i==2&&d->cpft!=CPFT_PASSWORD_TEXT)||(i==3&&d->cpft!=CPFT_SUBMIT_BUTTON))return 15;
 CoTaskMemFree(d->pszLabel);CoTaskMemFree(d);
 }
 if(FAILED(p->GetCredentialCount(&n,&def,&aut))||n||aut)return 6;
 Config dummy{};Tile tile(dummy,L"test",true);HBITMAP bitmap;
 if(FAILED(tile.GetBitmapValue(4,&bitmap)))return 7;DeleteObject(bitmap);
 CREDENTIAL_PROVIDER_FIELD_STATE fs;CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE fi;
 DWORD adjacent=0;
 for(DWORD k=0;k<6;k++){
  if(FAILED(tile.GetFieldState(k,&fs,&fi))||((fi==CPFIS_FOCUSED)!=(k==2)))return 16;
 }
 if(FAILED(tile.GetSubmitButtonValue(3,&adjacent))||adjacent!=2)return 17;
 Config both{};both.address=5;both.camera=0;both.id=42;Tile key(both,L"example",true);
 for(auto entry:{std::pair<LPCWSTR,DWORD>{L"",3},{L"B",1},{L"f",2},{L"invalid",0}}){
  if(FAILED(key.SetStringValue(2,entry.first))||key.method!=entry.second)return 18;
  LPWSTR shown=nullptr;if(FAILED(key.GetStringValue(2,&shown))||*shown)return 19;CoTaskMemFree(shown);
 }
 key.SetDeselected();if(key.method!=3)return 20;
 Ticket req{5000,42,1,3};
 if(requestedMethods(req,both,1,6000)!=3||fresh(req,both,1,6000)||requestedMethods(req,both,2,6000)||requestedMethods(req,both,1,21000))return 21;
 both.camera=-1;if(requestedMethods(req,both,1,6000)!=1)return 22;
 both.camera=0;both.address=0;if(requestedMethods(req,both,1,6000)!=2)return 23;
 req.method=1;if(requestedMethods(req,both,1,6000))return 24;
 puts("Native Enter focus, submit adjacency, selector, disabled methods, session/expiry, request is not a grant: PASS");
 CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE r;CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION out{};LPWSTR msg;CREDENTIAL_PROVIDER_STATUS_ICON icon;
 if(FAILED(tile.GetSerialization(&r,&out,&msg,&icon))||r!=CPGSR_NO_CREDENTIAL_NOT_FINISHED||out.rgbSerialization)return 8;
 puts("COM class, 6 fields, logo, empty grant, unsupported context: PASS");
 for(int i=0;i<2;i++){
 wchar_t local[]=L"testpc\\example",msa[]=L"MicrosoftAccount\\example@example.invalid",demo[]=L"Unit-test-only!";
 HRESULT hr=serialize(i?msa:local,demo,!i,&out);
 if(FAILED(hr)){printf("Packing failed: %lx, %lu\n",hr,GetLastError());return 10+i;}
 if(!out.cbSerialization||!out.rgbSerialization)return 12;
 SecureZeroMemory(out.rgbSerialization,out.cbSerialization);CoTaskMemFree(out.rgbSerialization);
 }
 puts("Synthetic local and MSA credential packing (no sign-in): PASS");
 return 0;
}
