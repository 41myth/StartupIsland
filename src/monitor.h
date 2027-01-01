#pragma once
#include "platform.h"
#include "config.h"
namespace island {
struct Services{
    SC_HANDLE manager=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT);
    ~Services(){if(manager)CloseServiceHandle(manager);}
    bool status(const wstring& key,bool automatic) {
        if(!manager)return false;
        SC_HANDLE s=OpenServiceW(manager,key.c_str(),automatic?SERVICE_QUERY_CONFIG:SERVICE_QUERY_STATUS);
        if(!s)return false;
        bool ok=false;DWORD size=0;
        if(automatic){
            vector<BYTE> v(8192);
            auto conf=reinterpret_cast<QUERY_SERVICE_CONFIGW*>(v.data());
            ok=QueryServiceConfigW(s,conf,DWORD(v.size()),&size)&&conf->dwStartType==SERVICE_AUTO_START;
        }else{
            SERVICE_STATUS_PROCESS info{};
            ok=QueryServiceStatusEx(s,SC_STATUS_PROCESS_INFO,(BYTE*)&info,sizeof info,&size)&&info.dwCurrentState==SERVICE_RUNNING;
        }
        CloseServiceHandle(s);return ok;
    }
};
inline bool approved(HKEY root,const wstring& group,const wstring& name){
    auto key=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\"+group;
    DWORD len=0;
    if(RegGetValueW(root,key.c_str(),name.c_str(),RRF_RT_REG_BINARY,nullptr,nullptr,&len)!=ERROR_SUCCESS||len<1||len>512)return true;
    vector<BYTE> v(len);
    if(RegGetValueW(root,key.c_str(),name.c_str(),RRF_RT_REG_BINARY,nullptr,v.data(),&len)!=ERROR_SUCCESS)return true;
    return (v[0]&1)==0;
}
inline Names startupNames(){
    Names names;
    for(HKEY root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
        for(int bit:{KEY_WOW64_64KEY,KEY_WOW64_32KEY}){
            HKEY k=nullptr;
            if(RegOpenKeyExW(root,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,KEY_QUERY_VALUE|bit,&k)!=ERROR_SUCCESS)continue;
            for(DWORD i=0;i<1024;++i){
                wchar_t name[1024]{},cmd[8192]{};DWORD kind,n=1023,m=sizeof(cmd)-sizeof(wchar_t);
                auto err=RegEnumValueW(k,i,name,&n,nullptr,&kind,(BYTE*)cmd,&m);
                if(err==ERROR_NO_MORE_ITEMS)break;
                if(err!=ERROR_SUCCESS||(kind!=REG_SZ&&kind!=REG_EXPAND_SZ))continue;
                wstring group=root==HKEY_LOCAL_MACHINE && bit==KEY_WOW64_32KEY?L"Run32":L"Run";
                if(!approved(root,group,name) || !approved(HKEY_CURRENT_USER,group,name))continue;
                auto file=targetExe(cmd);
                if(!file.empty())names.insert(file);
            }
            RegCloseKey(k);
        }
        auto dir=folder(root==HKEY_CURRENT_USER?CSIDL_STARTUP:CSIDL_COMMON_STARTUP);
        if(dir.empty()||dir.substr(0,2)==L"\\\\")continue;
        WIN32_FIND_DATAW info{};HANDLE it=FindFirstFileW((dir+L"\\*").c_str(),&info);
        if(it==INVALID_HANDLE_VALUE)continue;
        do{
            if(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
            auto name=lower(info.cFileName);
            if(!approved(root,L"StartupFolder",name)||!approved(HKEY_CURRENT_USER,L"StartupFolder",name)||name.size()<5)continue;
            auto ext=name.substr(name.size()-4);
            if(ext==L".exe")names.insert(name);
            else if(ext==L".lnk"){
                // Only read a shortcut's stored path. Never resolve or run it.
                Com<IShellLinkW> link;Com<IPersistFile> file;
                if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link.ptr))))continue;
                if(FAILED(link->QueryInterface(IID_PPV_ARGS(&file.ptr))))continue;
                if(FAILED(file->Load((dir+L"\\"+info.cFileName).c_str(),STGM_READ)))continue;
                wchar_t path[MAX_PATH]{};
                if(SUCCEEDED(link->GetPath(path,MAX_PATH,nullptr,SLGP_RAWPATH)))names.insert(lower(fileName(path)));
            }
        }while(FindNextFileW(it,&info));
        FindClose(it);
    }
    return names;
}
inline vector<Test> discover(){
    vector<Test> found;
    auto start=startupNames();Names serviceKeys;Services services;
    for(auto &item:catalog()){
        if(item.kind==Service&&services.status(item.key,true))serviceKeys.insert(lower(item.key));
        if(autoMatch(item,start,serviceKeys))found.push_back(item);
    }
    return found;
}
inline bool networkReady(){
    PMIB_IPFORWARD_TABLE2 routes=nullptr;
    if(GetIpForwardTable2(AF_UNSPEC,&routes)!=NO_ERROR||!routes)return false;
    bool ready=false;
    for(ULONG i=0;i<routes->NumEntries&&!ready;i++){
        const auto& r=routes->Table[i];
        if(r.DestinationPrefix.PrefixLength!=0||r.Loopback)continue;
        MIB_IF_ROW2 net{};net.InterfaceLuid=r.InterfaceLuid;
        ready=GetIfEntry2(&net)==NO_ERROR && net.OperStatus==IfOperStatusUp && net.Type!=IF_TYPE_SOFTWARE_LOOPBACK;
    }
    FreeMibTable(routes);return ready;
}
inline Names localProcesses(const Names& watch){
    Names names;
    HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(h==INVALID_HANDLE_VALUE)return names;
    DWORD own=0,sess=0;ProcessIdToSessionId(GetCurrentProcessId(),&own);
    PROCESSENTRY32W proc{};proc.dwSize=sizeof proc;
    if(Process32FirstW(h,&proc)){
        do{
            if(watch.count(lower(proc.szExeFile))&&ProcessIdToSessionId(proc.th32ProcessID,&sess)&&sess==own)
                names.insert(lower(proc.szExeFile));
        }while(Process32NextW(h,&proc));
    }
    CloseHandle(h);return names;
}
inline void tcpListeners(Sample& s){
    for(ULONG family:{AF_INET,AF_INET6}){
        DWORD n=0;
        if(GetExtendedTcpTable(nullptr,&n,FALSE,family,TCP_TABLE_OWNER_PID_LISTENER,0)!=ERROR_INSUFFICIENT_BUFFER)continue;
        vector<BYTE> buf(n+8192);n=DWORD(buf.size());
        if(GetExtendedTcpTable(buf.data(),&n,FALSE,family,TCP_TABLE_OWNER_PID_LISTENER,0)!=NO_ERROR)continue;
        if(family==AF_INET){
            auto table=reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buf.data());
            for(DWORD i=0;i<table->dwNumEntries;i++){
                auto &r=table->table[i];auto a=ntohl(r.dwLocalAddr);
                if(a==0||a==0x7f000001)s.ports.insert(ntohs(u_short(r.dwLocalPort)));
            }
        }else{
            auto table=reinterpret_cast<MIB_TCP6TABLE_OWNER_PID*>(buf.data());
            for(DWORD i=0;i<table->dwNumEntries;i++){
                auto &r=table->table[i];
                const BYTE zero[15]{};
                if(!memcmp(r.ucLocalAddr,zero,15)&&r.ucLocalAddr[15]<=1)s.ports.insert(ntohs(u_short(r.dwLocalPort)));
            }
        }
    }
}
struct LoadCounters{
    PDH_HQUERY query=nullptr;PDH_HCOUNTER counter=nullptr;
    uint64_t ticks=0,idle=0;
    ~LoadCounters(){if(query)PdhCloseQuery(query);}
    static uint64_t value(FILETIME f){return (uint64_t(f.dwHighDateTime)<<32)|f.dwLowDateTime;}
    void read(Sample& s,bool disk){
        FILETIME i{},u{},k{};
        if(GetSystemTimes(&i,&k,&u)){
            uint64_t t=value(u)+value(k),z=value(i);
            if(ticks && t>ticks&&z>=idle)
                s.cpu=int(std::lround(100*sat(1.-double(z-idle)/(t-ticks))));
            ticks=t;idle=z;
        }
        if(!disk)return;
        if(!query&&PdhOpenQueryW(nullptr,0,&query)!=0)return;
        if(!counter&&PdhAddEnglishCounterW(query,L"\\PhysicalDisk(_Total)\\% Idle Time",0,&counter)!=0)return;
        PDH_FMT_COUNTERVALUE v{};
        if(PdhCollectQueryData(query)==0 && PdhGetFormattedCounterValue(counter,PDH_FMT_DOUBLE,nullptr,&v)==0 &&
           (v.CStatus==0||v.CStatus==1)&&std::isfinite(v.doubleValue))
            s.disk=int(std::lround(100*sat(1-v.doubleValue/100.)));
    }
};
}
