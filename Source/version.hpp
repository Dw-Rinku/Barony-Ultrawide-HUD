#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstdint>
#include <cstring>

// Immutable build identification. No Steam or game rules are consulted.
inline constexpr char gameSha[]="8566DA37BC39EA5A1ED08A8AD57608AF4F019FB415869258FB3C1D310B4419E4";
inline constexpr char sdlSha[] ="2BF218B8C9337238E81EA3D37CC0D7487FBED3DC3827C51C21BAD2E096F694D0";
inline constexpr char glewSha[]="EABB3DFEC3A95F0282F10F5BA4B633E681AA5AFF19995CAD069E6E954A9CEA12";
inline bool checked(const wchar_t* path,const char* expected) {
  HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
  if(f==INVALID_HANDLE_VALUE) return false;
  BCRYPT_ALG_HANDLE alg=nullptr;
  BCRYPT_HASH_HANDLE h=nullptr;
  bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0 &&
          BCryptCreateHash(alg,&h,nullptr,0,nullptr,0,0)==0;
  unsigned char block[16384],hash[32];
  while(ok){
    DWORD n=0;
    ok=ReadFile(f,block,sizeof(block),&n,nullptr);
    if(!ok || !n) break;
    ok=BCryptHashData(h,block,n,0)==0;
  }
  if(ok) ok=BCryptFinishHash(h,hash,sizeof(hash),0)==0;
  if(h) BCryptDestroyHash(h);
  if(alg) BCryptCloseAlgorithmProvider(alg,0);
  CloseHandle(f);
  if(!ok) return false;
  const char digits[]="0123456789ABCDEF";
  for(int i=0;i<32;i++) if(digits[hash[i]>>4]!=expected[2*i] || digits[hash[i]&15]!=expected[2*i+1]) return false;
  return true;
}
inline bool checkedModule(HMODULE mod,const char* digest){
  if(!mod) return false;
  wchar_t filename[MAX_PATH]={};
  DWORD n=GetModuleFileNameW(mod,filename,MAX_PATH);
  return n>0 && n<MAX_PATH && checked(filename,digest);
}
