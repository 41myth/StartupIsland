#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0a00
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <objidl.h>
#include <oleauto.h>
#include <shlobj.h>
#include <shellapi.h>
#include <sddl.h>
#include <tlhelp32.h>
#include <commctrl.h>
#include <commdlg.h>
#include <uxtheme.h>
#include <shellscalingapi.h>
#include <taskschd.h>
#include <pdh.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <process.h>
#include <map>
#include <memory>
#include "core.h"
namespace island {
inline wstring module(){
    wchar_t p[32768]{};GetModuleFileNameW(nullptr,p,32768);return p;
}
inline wstring fileName(const wstring& path){
    return path.substr(path.find_last_of(L"\\/")+1);
}
inline wstring folder(int id){
    wchar_t p[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,id,nullptr,SHGFP_TYPE_CURRENT,p)))return L"";
    return p;
}
inline wstring home(){
    auto path=folder(CSIDL_LOCAL_APPDATA);
    if(path.empty())return L"";
    return path+L"\\StartupIsland";
}
inline bool ensureHome(){
    auto path=home();
    return !path.empty()&&(CreateDirectoryW(path.c_str(),nullptr)||GetLastError()==ERROR_ALREADY_EXISTS);
}
inline wstring appPath(){return home()+L"\\StartupIsland.exe";}
inline wstring configPath(){return home()+L"\\settings.ini";}
inline wstring logPath(bool manual){return home()+(manual?L"\\check.txt":L"\\last-login.txt");}
inline wstring readText(const wstring& path){
    HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return {};
    DWORD size=GetFileSize(f,nullptr),got=0;
    if(size>1024*1024){CloseHandle(f);return {};}
    std::string u(size,0);
    BOOL ok=ReadFile(f,u.data(),size,&got,nullptr);
    CloseHandle(f);
    if(!ok||!got)return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,u.data(),int(got),nullptr,0);
    if(n<1)return {};
    wstring s(n,0);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,u.data(),int(got),s.data(),n);
    if(s[0]==0xfeff)s.erase(0,1);
    return s;
}
inline bool saveText(const wstring& path,const wstring& value){
    if(!ensureHome())return false;
    int len=WideCharToMultiByte(CP_UTF8,0,value.c_str(),int(value.size()),nullptr,0,nullptr,nullptr);
    if(len<=0)return false;
    std::string u(len,0);
    WideCharToMultiByte(CP_UTF8,0,value.c_str(),int(value.size()),u.data(),len,nullptr,nullptr);
    u.insert(0,"\xef\xbb\xbf");
    auto tmp=path+L"."+to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;BOOL ok=WriteFile(f,u.data(),DWORD(u.size()),&n,nullptr); CloseHandle(f);
    if(ok && n==u.size() && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
    DeleteFileW(tmp.c_str());return false;
}
inline bool exists(const wstring& path){
    return GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
}
inline bool launch(const wstring& path,wstring args=L""){
    return INT_PTR(ShellExecuteW(nullptr,L"open",path.c_str(),args.empty()?nullptr:args.c_str(),nullptr,SW_SHOWNORMAL))>32;
}
inline wstring userSID(){
    HANDLE h=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&h))return L"";
    DWORD needed=0;GetTokenInformation(h,TokenUser,nullptr,0,&needed);
    vector<BYTE> v(needed); LPWSTR sid=nullptr;wstring out;
    if(needed&&GetTokenInformation(h,TokenUser,v.data(),needed,&needed) &&
       ConvertSidToStringSidW(((TOKEN_USER*)v.data())->User.Sid,&sid)){
        out=sid;LocalFree(sid);
    }
    CloseHandle(h);return out;
}
template<typename T>struct Com{
    T* ptr=nullptr;
    Com()=default;Com(const Com&)=delete;Com& operator=(const Com&)=delete;
    T* operator->() const{return ptr;}
    ~Com(){if(ptr)ptr->Release();}
};
struct Bstr{
    BSTR b;
    Bstr(const wstring&s):b(SysAllocString(s.c_str())){}
    operator BSTR()const{return b;}
    Bstr(const Bstr&)=delete;
    ~Bstr(){SysFreeString(b);}
};
}
