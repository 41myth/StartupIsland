#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <set>
#include <vector>
#include <string>
#include <utility>

namespace island {
using std::wstring;
using std::vector;
using std::to_wstring;
using Names=std::set<wstring>;
inline wstring trim(const wstring& s) {
    auto a=s.find_first_not_of(L" \t\n\r\ufeff");
    return a==wstring::npos?L"":s.substr(a,s.find_last_not_of(L" \t\n\r")-a+1);
}
inline wstring lower(wstring s) {
    for(auto &c:s)c=std::towlower(c);
    return s;
}
inline vector<wstring> split(const wstring&s,wchar_t ch) {
    vector<wstring> v;
    for(size_t i=0;i<s.size();) {
        auto b=s.find(ch,i); auto item=trim(s.substr(i,b-i));
        if(!item.empty())v.push_back(item);
        if(b==wstring::npos)break;
        i=b+1;
    }
    return v;
}
inline int integer(const wstring& s, int def, int lo, int hi) {
    wchar_t* end=nullptr;
    long n=wcstol(s.c_str(),&end,10);
    return end && end!=s.c_str() && !*end && n>=lo && n<=hi ? int(n) : def;
}
inline double sat(double x){return std::clamp(x,0.,1.);}
inline double smooth(double x){x=sat(x);return x*x*(3-2*x);}
inline double mix(double x,double y,double a){return x+(y-x)*a;}
inline wstring seconds(double t) {
    auto n=int(std::max(0.,t)*10+.00001);
    return to_wstring(n/10)+L"."+to_wstring(n%10)+L" s";
}

enum Kind{Desktop,Network,Process,Service,Port,Load};
struct Test {
    Kind kind=Process;
    wstring name, key;
    bool operator==(const Test& b)const{return kind==b.kind && lower(key)==lower(b.key);}
    Test(Kind k, wstring label, wstring id=L""):kind(k),name(std::move(label)),key(std::move(id)){}
};
struct Options {
    int timeout=60, quiet=3, maxCPU=35, maxDisk=40, move=1, scale=100, top=14, opacity=100;
    bool english=false, net=true, load=true, disk=true, detect=true, reduced=false;
    vector<Test> extra;
    Names skipped;
};
struct Sample {
    bool desktop=false, net=false;
    int cpu=-1, disk=-1;
    Names processes,services;
    std::set<int> ports;
};
enum class Stage{Working,Ready,Warning};
struct Row {
    Test test;
    bool ok=false;
    double since=-1;
    wstring detail;
    explicit Row(const Test& t):test(t){}
};
struct State {
    Options opt;
    vector<Row> rows;
    Stage stage=Stage::Working;
    double finished=-1, stable=-1,prev=-1, progressAt=-10, oldRatio=0;
    int count=0;
    State(Options o, vector<Test> automatic={}):opt(std::move(o)) {
        bool en=opt.english;
        rows.emplace_back(Test{Desktop,en?L"Windows desktop":L"Windows 桌面"});
        if(opt.net)rows.emplace_back(Test{Network,en?L"Network":L"网络连接"});
        auto add=[&](const Test& item){
            for(const auto&r:rows) if(r.test==item)return;
            rows.emplace_back(item);
        };
        for(const auto& i:opt.extra)add(i);
        if(opt.detect)for(const auto& i:automatic)
            if(!opt.skipped.count(lower(i.key)))add(i);
        if(opt.load)rows.emplace_back(Test{Load,en?L"System load":L"系统负载"});
    }
    double ratio(double t)const {
        return mix(oldRatio,double(count)/rows.size(),smooth((t-progressAt)/.38));
    }
    void expire(double t) {
        if(stage==Stage::Working && t>=opt.timeout) {
            stage=Stage::Warning;finished=t;
        }
    }
    void sample(const Sample& s,double t) {
        if(stage!=Stage::Working || t<prev)return;
        bool en=opt.english; int total=0;
        for(Row& r:rows){
            bool yes=false;auto& a=r.test;
            r.detail=en?L"Waiting":L"等待启动";
            switch(a.kind){
            case Desktop:
                yes=s.desktop;r.detail=en?L"Preparing":L"正在准备";break;
            case Network:
                yes=s.net;r.detail=en?L"Connecting":L"正在连接";break;
            case Process:
                for(auto &name:split(lower(a.key),L'|'))
                    if(s.processes.count(name)){yes=true;break;}
                break;
            case Service:yes=s.services.count(lower(a.key))!=0;break;
            case Port:yes=s.ports.count(integer(a.key,-1,1,65535))!=0;
                r.detail=en?L"Waiting for port":L"等待监听";break;
            case Load:{
                bool valid=s.cpu>=0 && (!opt.disk || s.disk>=0);
                if(valid && s.cpu<=opt.maxCPU && (!opt.disk || s.disk<=opt.maxDisk)){
                    if(stable<0 || t-prev>1.6)stable=t;
                    yes=t-stable>=opt.quiet;
                } else stable=-1;
                auto pct=[](int n){return n<0?wstring(L"—"):to_wstring(n)+L"%";};
                r.detail=L"CPU "+pct(s.cpu);
                if(opt.disk)r.detail+=(en?L"   Disk ":L"   磁盘 ")+pct(s.disk);
                break;}
            }
            if(yes && a.kind!=Load) {
                if(a.kind==Process || a.kind==Service)r.detail=en?L"Running":L"已运行";
                else if(a.kind==Network)r.detail=en?L"Connected":L"已连接";
                else if(a.kind==Port)r.detail=en?L"Listening":L"已监听";
                else r.detail=en?L"Ready":L"已就绪";
            }
            if(yes!=r.ok){r.ok=yes;r.since=yes?t:-1;}
            total+=yes?1:0;
        }
        prev=t;
        if(total!=count){oldRatio=ratio(t);progressAt=t;count=total;}
        if(total==int(rows.size()) && t>=1.0 && t<=opt.timeout) {
            stage=Stage::Ready;finished=t;
        }
        expire(t);
    }
};
struct Motion {
    bool armed=false;
    int x=0,y=0;
    bool moved(bool enabled,int px,int py,int threshold) {
        if(!enabled){armed=false;return false;}
        if(!armed){x=px;y=py;armed=true;return false;}
        double dx=double(px)-x,dy=double(py)-y;
        return dx*dx+dy*dy>=double(threshold)*threshold;
    }
};
inline double armDelay(const State& s) {
    return s.opt.reduced?.25:(s.stage==Stage::Warning?.48:1.15);
}
inline vector<Test> examples(){
    return {{Process,L"Fan Control",L"fancontrol.exe"},{Port,L"Clash · 7890",L"7890"},{Process,L"Steam",L"steam.exe"}};
}
inline Sample demoSample(double t){
    Sample s;s.desktop=t>=.72;s.net=t>=1.55;
    if(t>=2.6)s.processes.insert(L"fancontrol.exe");
    if(t>=3.4)s.ports.insert(7890);
    if(t>=4.55)s.processes.insert(L"steam.exe");
    s.cpu=int(67*exp(-.46*t)+4+4*sin(3*t));
    s.disk=t<2.9?int(67+16*cos(3*t)):int(14+7*sin(2*t));
    return s;
}
inline Options demoOptions(const Options& o) {
    Options d; d.english=o.english;d.scale=o.scale;d.top=o.top;d.move=o.move;
    d.opacity=o.opacity;d.reduced=o.reduced;
    return d;
}
}
