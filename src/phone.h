#pragma once
#include <winsock2.h>
#include <ws2bth.h>
#include <bluetoothapis.h>
#include "common.h"
constexpr GUID uuid={0xe49eb832,0x570a,0x4399,{0x8e,0x27,0xd1,0x73,0x37,0x01,0xb7,0x42}};
inline bool verify(const BYTE* pub,BYTE* challenge,BYTE* sig){
 BCRYPT_ALG_HANDLE a=nullptr,h=nullptr;BCRYPT_KEY_HANDLE key=nullptr;
 struct Point{BCRYPT_ECCKEY_BLOB header;BYTE xy[64];} point{{BCRYPT_ECDSA_PUBLIC_P256_MAGIC,32},{}};
 memcpy(point.xy,pub,64);
 BYTE digest[32];
 bool ok=!BCryptOpenAlgorithmProvider(&a,BCRYPT_ECDSA_P256_ALGORITHM,nullptr,0)
 &&!BCryptOpenAlgorithmProvider(&h,BCRYPT_SHA256_ALGORITHM,nullptr,0)
 &&!BCryptHash(h,nullptr,0,challenge,36,digest,32)
 &&!BCryptImportKeyPair(a,nullptr,BCRYPT_ECCPUBLIC_BLOB,&key,(PUCHAR)&point,sizeof point,0)
 &&!BCryptVerifySignature(key,nullptr,digest,32,sig,64,0);
 if(key)BCryptDestroyKey(key);if(h)BCryptCloseAlgorithmProvider(h,0);if(a)BCryptCloseAlgorithmProvider(a,0);return ok;
}
inline wstring fingerprint(const BYTE* pub){
 BYTE digest[32]; BCRYPT_ALG_HANDLE h=nullptr;
 if(BCryptOpenAlgorithmProvider(&h,BCRYPT_SHA256_ALGORITHM,nullptr,0))return {};
 auto result=BCryptHash(h,nullptr,0,(PUCHAR)pub,64,digest,32);BCryptCloseAlgorithmProvider(h,0);
 if(result)return {};
 wchar_t b[32];swprintf_s(b,L"%02X%02X  %02X%02X  %02X%02X",digest[0],digest[1],digest[2],digest[3],digest[4],digest[5]);return b;
}
inline bool exchange(SOCKET s,BYTE* p,int n,bool sending){
 while(n>0){int k=sending?send(s,(char*)p,n,0):recv(s,(char*)p,n,0);if(k<=0)return false;n-=k;p+=k;}return true;
}

// Own the socket on one thread. No cached signature or grant lives on the link.
struct RadioLink {
 SOCKET sock=INVALID_SOCKET;
 bool fast=false,duplex=false;
 bool started=false;
 RadioLink(){WSADATA data{};started=!WSAStartup(MAKEWORD(2,2),&data);}
 RadioLink(const RadioLink&)=delete;
 RadioLink& operator=(const RadioLink&)=delete;
 ~RadioLink(){close();if(started)WSACleanup();}
 void close(){
  fast=duplex=false;
  if(sock!=INVALID_SOCKET){closesocket(sock);sock=INVALID_SOCKET;}
 }
 bool alive()const{
  if(sock==INVALID_SOCKET)return false;
  fd_set rd,err;FD_ZERO(&rd);FD_ZERO(&err);FD_SET(sock,&rd);FD_SET(sock,&err);
  timeval zero{};
  // At idle, even a readable byte is unexpected and requires resynchronization.
  return select(0,&rd,nullptr,&err,&zero)==0;
 }
 int open(U64 address,bool keep){
  close();if(!started)return 11;
  BLUETOOTH_DEVICE_INFO info{sizeof info};info.Address.ullLong=address;
  if(!address||BluetoothGetDeviceInfo(nullptr,&info)!=ERROR_SUCCESS||!info.fAuthenticated)return 10;
  sock=socket(AF_BTH,SOCK_STREAM,BTHPROTO_RFCOMM);DWORD yes=1,timeout=5000;
  SOCKADDR_BTH addr{};addr.addressFamily=AF_BTH;addr.btAddr=address;addr.serviceClassId=uuid;
  if(sock==INVALID_SOCKET||setsockopt(sock,SOL_RFCOMM,SO_BTH_AUTHENTICATE,(char*)&yes,sizeof yes)||
    setsockopt(sock,SOL_RFCOMM,SO_BTH_ENCRYPT,(char*)&yes,sizeof yes)||
    connect(sock,(sockaddr*)&addr,sizeof addr)){
   close();return 12;
  }
  if(setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,(char*)&timeout,sizeof timeout)||
    setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,(char*)&timeout,sizeof timeout)){close();return 12;}
  if(keep){
   BYTE hello[36]={'N','K','0','5'},ack=0;
   if(!exchange(sock,hello,36,true)||!exchange(sock,&ack,1,false)||(ack!=5&&ack!=6&&ack!=7)){close();return 15;}
   fast=ack==6||ack==7;duplex=ack==7;
  }
  return 0;
 }
 int sign(Config& c,bool enroll=false){
  BYTE ask[36]={'N','K','0','1'},reply[129]{};
  if(!randomData(ask+4,32))return 11;
  if(!exchange(sock,ask,36,true)||!exchange(sock,reply,1,false)){close();return 12;}
  if(!reply[0])return 13;
  if(reply[0]!=1){close();return 13;}
  if(!exchange(sock,reply+1,128,false)){close();return 12;}
  if(!verify(reply+1,ask,reply+65)){close();return 13;}
  if(enroll)memcpy(c.pub,reply+1,64);
  return memcmp(c.pub,reply+1,64)==0?0:14;
 }
};
inline int phone(Config& c,bool enroll){
 RadioLink link;
 int rc=link.open(c.address,false);return rc?rc:link.sign(c,enroll);
}
