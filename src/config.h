#pragma once
#include "core.h"
namespace island {
inline Options parseOptions(const wstring& raw){
    Options o;
    for(auto l:split(raw,L'\n')){
        if(l[0]==L';'||l[0]==L'#')continue;
        auto pos=l.find(L'=');
        if(pos==wstring::npos)continue;
        auto k=lower(trim(l.substr(0,pos))),v=trim(l.substr(pos+1));
        if(k==L"timeout")o.timeout=integer(v,60,8,300);
        else if(k==L"quietseconds")o.quiet=integer(v,3,1,20);
        else if(k==L"maxcpu")o.maxCPU=integer(v,35,1,100);
        else if(k==L"maxdisk")o.maxDisk=integer(v,40,1,100);
        else if(k==L"movepixels")o.move=integer(v,1,1,200);
        else if(k==L"scale")o.scale=integer(v,100,70,180);
        else if(k==L"top")o.top=integer(v,14,0,300);
        else if(k==L"opacity")o.opacity=integer(v,100,70,100);
        else if(k==L"english")o.english=v==L"1";
        else if(k==L"network")o.net=v!=L"0";
        else if(k==L"load")o.load=v!=L"0";
        else if(k==L"disk")o.disk=v!=L"0";
        else if(k==L"auto")o.detect=v!=L"0";
        else if(k==L"reducedmotion")o.reduced=v==L"1";
        else if(k==L"skip"&&!v.empty())o.skipped.insert(lower(v));
        else if((k==L"process"||k==L"service"||k==L"port")&&o.extra.size()<48){
            size_t sem=v.find(L';');if(sem==wstring::npos)continue;
            auto name=trim(v.substr(0,sem)),id=trim(v.substr(sem+1));
            if(name.empty()||id.empty()||name.size()>128||id.size()>512)continue;
            if(k==L"port"&&integer(id,-1,1,65535)<0)continue;
            o.extra.emplace_back(k==L"process"?Process:k==L"service"?Service:Port,name,id);
        }
    }
    o.quiet=std::min(o.quiet,o.timeout-2);
    return o;
}
inline wstring serialize(const Options&o){
    wstring s=L"; Startup Island  |  UTF-8\r\n; 先关闭设置窗口再编辑。下次运行时生效。1 开启，0 关闭。\r\n[Island]\r\n";
    auto put=[&](const wstring&key, int val){s+=key+L"="+to_wstring(val)+L"\r\n";};
    put(L"Auto",o.detect);put(L"Network",o.net);put(L"Load",o.load);put(L"Disk",o.disk);
    put(L"Timeout",o.timeout);put(L"QuietSeconds",o.quiet);
    put(L"MaxCPU",o.maxCPU);put(L"MaxDisk",o.maxDisk);
    put(L"MovePixels",o.move);put(L"Scale",o.scale);put(L"Top",o.top);
    put(L"Opacity",o.opacity);put(L"English",o.english);put(L"ReducedMotion",o.reduced);
    s+=L"\r\n[Watch]\r\n; 下列三行是示例。去掉最前面的分号即可启用。只检查，不启动软件。\r\n"
    L"; Process=Fan Control;FanControl.exe\r\n; Service=NVIDIA Display;NVDisplay.ContainerLocalSystem\r\n"
    L"; Port=Clash · 7890;7890\r\n";
    for(auto& i:o.extra)s+=(i.kind==Process?L"Process=":i.kind==Service?L"Service=":L"Port=")+i.name+L";"+i.key+L"\r\n";
    for(const auto& name:o.skipped)s+=L"Skip="+name+L"\r\n";
    return s;
}
inline vector<Test> catalog(){
    return {{Process,L"Fan Control",L"FanControl.exe"},
            {Port,L"Clash · 7890",L"7890"},
            {Service,L"NVIDIA Display",L"NVDisplay.ContainerLocalSystem"},
            {Service,L"Armoury Crate",L"ArmouryCrateService"},
            {Process,L"Steam",L"steam.exe"},
            {Process,L"Clash Verge",L"clash-verge.exe"},
            {Process,L"Clash for Windows",L"Clash for Windows.exe"},
            {Process,L"Clash Party",L"clash-party.exe|mihomo-party.exe"},
            {Process,L"RTSS",L"RTSS.exe"},
            {Process,L"MSI Afterburner",L"MSIAfterburner.exe"},
            {Process,L"HWiNFO",L"HWiNFO64.exe"},
            {Process,L"Wallpaper Engine",L"wallpaper32.exe|wallpaper64.exe"},
            {Process,L"Logitech G HUB",L"lghub.exe|lghub_agent.exe"},
            {Process,L"PowerToys",L"PowerToys.exe"},
            {Process,L"OneDrive",L"OneDrive.exe"},
            {Process,L"Discord",L"Discord.exe"},
            {Process,L"Spotify",L"Spotify.exe"},
            {Process,L"WeChat",L"Weixin.exe|WeChat.exe"},
            {Process,L"QQ",L"QQ.exe"},
            {Process,L"NetEase Cloud Music",L"cloudmusic.exe"},
            {Process,L"ShareX",L"ShareX.exe"}};
}
inline wstring targetExe(wstring command){
    command=lower(trim(command));
    size_t end=command.find(L".exe");
    if(end==wstring::npos)return {};
    auto name=command.substr(0,end+4);
    auto slash=name.find_last_of(L"\\/\"");
    if(slash!=wstring::npos)name=name.substr(slash+1);
    return trim(name);
}
inline bool autoMatch(const Test& test, const Names& startup, const Names& services){
    if(test.kind==Service)return services.count(lower(test.key))>0;
    if(test.kind!=Process)return false;
    for(auto& exe:split(lower(test.key),L'|'))if(startup.count(exe))return true;
    return false;
}
}
