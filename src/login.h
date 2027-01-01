#pragma once
#include "platform.h"
namespace island {
inline wstring escapeXML(const wstring& v){
    wstring s;
    for(auto c:v)switch(c){
        case L'&':s+=L"&amp;";break;
        case L'<':s+=L"&lt;";break;
        case L'>':s+=L"&gt;";break;
        default:s+=c;
    }
    return s;
}
inline wstring loginXml(const wstring& sid,const wstring& path){
    return L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
        L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
        L"<RegistrationInfo><Description>Startup Island · 登录后显示准备状态</Description></RegistrationInfo>"
        L"<Triggers><LogonTrigger><Enabled>true</Enabled><UserId>"+sid+L"</UserId></LogonTrigger></Triggers>"
        L"<Principals><Principal id=\"IslandUser\"><UserId>"+sid+L"</UserId>"
        L"<LogonType>InteractiveToken</LogonType><RunLevel>LeastPrivilege</RunLevel></Principal></Principals>"
        L"<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
        L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
        L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
        L"<Enabled>true</Enabled><ExecutionTimeLimit>PT0S</ExecutionTimeLimit></Settings>"
        L"<Actions Context=\"IslandUser\"><Exec><Command>"+escapeXML(path)+L"</Command>"
        L"<Arguments>--login</Arguments></Exec></Actions></Task>";
}
struct Tasks {
    Com<ITaskService> service;
    Com<ITaskFolder> root;
    wstring sid=userSID();
    wstring name=L"StartupIsland-"+sid;
    bool connected=false;
    Tasks(){
        static const GUID cls={0x0f87369f,0xa4e5,0x4cfc,{0xbd,0x3e,0x73,0xe6,0x15,0x45,0x72,0xdd}};
        static const GUID iid={0x2faba4c7,0x4da9,0x4013,{0x96,0x97,0x20,0xcc,0x3f,0xd4,0x0f,0x85}};
        VARIANT no{};
        if(sid.empty()||FAILED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,iid,(void**)&service.ptr)))return;
        if(FAILED(service->Connect(no,no,no,no)))return;
        connected=SUCCEEDED(service->GetFolder(Bstr(L"\\"),&root.ptr));
    }
    HRESULT query(Com<IRegisteredTask>& task){
        if(!connected)return E_FAIL;
        return root->GetTask(Bstr(name),&task.ptr);
    }
    bool ours(IRegisteredTask* task){
        BSTR xml=nullptr;
        if(FAILED(task->get_Xml(&xml))||!xml)return false;
        wstring text=lower(xml);SysFreeString(xml);
        return text.find(L"<arguments>--login</arguments>")!=wstring::npos&&
            text.find(lower(escapeXML(appPath())))!=wstring::npos;
    }
    bool enabled(){
        Com<IRegisteredTask> t;VARIANT_BOOL flag=VARIANT_FALSE;
        return SUCCEEDED(query(t))&&ours(t.ptr)&&SUCCEEDED(t->get_Enabled(&flag))&&flag==VARIANT_TRUE;
    }
    bool create(){
        if(!connected)return false;
        Com<IRegisteredTask> old;
        bool exists=SUCCEEDED(query(old));
        if(exists&&!ours(old.ptr))return false;
        VARIANT user{},no{};
        Bstr principal(sid);
        user.vt=VT_BSTR;user.bstrVal=principal.b;
        Com<IRegisteredTask> task;
        HRESULT status=root->RegisterTask(Bstr(name),Bstr(loginXml(sid,appPath())),exists?TASK_UPDATE:TASK_CREATE,
                                         user,no,TASK_LOGON_INTERACTIVE_TOKEN,no,&task.ptr);
        return SUCCEEDED(status);
    }
    bool remove(){
        Com<IRegisteredTask> task;
        auto hr=query(task);
        if(hr==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)||hr==HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND))return true;
        if(FAILED(hr)||!ours(task.ptr))return false;
        return SUCCEEDED(root->DeleteTask(Bstr(name),0));
    }
};
inline wstring linkPath(bool login){
    wstring path=folder((login?CSIDL_STARTUP:CSIDL_PROGRAMS)|CSIDL_FLAG_CREATE);
    if(path.empty())return {};
    return path+(login?L"\\Startup Island (Login).lnk":L"\\Startup Island.lnk");
}
inline bool isOurs(const wstring& path){
    Com<IShellLinkW> link;Com<IPersistFile> file;
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link.ptr))))return false;
    if(FAILED(link->QueryInterface(IID_PPV_ARGS(&file.ptr)))||FAILED(file->Load(path.c_str(),STGM_READ)))return false;
    wchar_t dest[MAX_PATH]{};
    return SUCCEEDED(link->GetPath(dest,MAX_PATH,nullptr,SLGP_RAWPATH))&&lower(dest)==lower(appPath());
}
inline bool removeLink(bool login){
    auto path=linkPath(login);
    return !path.empty()&&(!exists(path)||(isOurs(path)&&DeleteFileW(path.c_str())));
}
inline bool createLink(bool login){
    auto path=linkPath(login);
    if(path.empty()||(exists(path)&&!isOurs(path)))return false;
    Com<IShellLinkW> link;Com<IPersistFile> file;
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link.ptr))))return false;
    if(FAILED(link->SetPath(appPath().c_str())))return false;
    if(login&&FAILED(link->SetArguments(L"--login")))return false;
    link->SetDescription(login?L"Startup Island 登录检测":L"Startup Island 开机灵动岛设置");
    link->SetWorkingDirectory(home().c_str());
    return SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file.ptr)))&&SUCCEEDED(file->Save(path.c_str(),TRUE));
}
enum LaunchMode{Off,Scheduled,Shortcut};
inline LaunchMode mode(){
    if(Tasks().enabled())return Scheduled;
    auto path=linkPath(true);
    if(exists(path)&&isOurs(path))return Shortcut;
    return Off;
}
inline bool deploy(){
    if(!ensureHome())return false;
    auto from=module(),to=appPath();
    if(lower(from)==lower(to))return true;
    if(exists(to)){
        // Only replace an earlier copy installed by this app.
        if(trim(readText(home()+L"\\installed.txt"))!=L"StartupIsland.v1")return false;
    }
    auto tmp=home()+L"\\Setup-"+to_wstring(GetCurrentProcessId())+L".tmp";
    if(!CopyFileW(from.c_str(),tmp.c_str(),TRUE))return false;
    if(!MoveFileExW(tmp.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING)){
        DeleteFileW(tmp.c_str());return false;
    }
    return saveText(home()+L"\\installed.txt",L"StartupIsland.v1");
}
inline LaunchMode enable(bool& menu){
    if(!deploy())return Off;
    menu=createLink(false);
    Tasks tasks;
    if(tasks.create()){
        removeLink(true);saveText(home()+L"\\login.txt",L"task");return Scheduled;
    }
    if(createLink(true)){
        saveText(home()+L"\\login.txt",L"shortcut");return Shortcut;
    }
    return Off;
}
inline bool disable(){
    auto previous=trim(readText(home()+L"\\login.txt"));
    Tasks tasks;
    bool task=tasks.remove();
    if(previous==L"shortcut"&&!tasks.connected)task=true;
    bool link=removeLink(true);
    if(task&&link)DeleteFileW((home()+L"\\login.txt").c_str());
    return task && link;
}
}
