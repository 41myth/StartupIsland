#include "config.h"
#include "scene.h"
#include <cassert>
#include <iostream>
using namespace island;
struct Inspect:Canvas{
    int calls=0,labels=0,checks=0;bool complete=false,timedout=false;
    void visible(double x,double y,double a){
        assert(std::isfinite(x)&&std::isfinite(y)&&x>=-2&&x<=vw+2&&y>=-35&&y<=vh+3);
        assert(a>=0&&a<=1.00001);++calls;
    }
    void box(double x,double y,double w,double h,double r,RGB24,double a)override{
        assert(w>=0&&h>=0&&r>=0);visible(x,y,a);visible(x+w,y+h,a);
    }
    void line(double x,double y,double u,double v,double w,RGB24,double a)override{
        visible(x,y,a);visible(u,v,a);assert(w>=0);
    }
    void arc(double x,double y,double r,double start,double sweep,double w,RGB24,double a)override{
        visible(x,y,a);assert(r>0&&std::isfinite(start)&&sweep>=0&&w>0);
    }
    void text(const wstring& s,double x,double y,double w,double,bool,bool,RGB24,double a)override{
        assert(!s.empty());visible(x,y,a);visible(x+w,y,a);++labels;
        complete|=s==L"All set";timedout|=s.find(L"未就绪")!=wstring::npos||s.find(L"Still waiting")!=wstring::npos;
    }
};
int main(){
    Options opt;
    Sample good;good.desktop=good.net=true;good.cpu=26;good.disk=28;
    State normal(opt);
    for(int i=0;i<=5;++i)normal.sample(good,i*.5);
    assert(normal.stage==Stage::Working&&normal.count==2);
    normal.sample(good,3);assert(normal.stage==Stage::Ready&&normal.finished==3);
    Sample busy=good;busy.cpu=90;
    State reset(opt);
    for(int i=0;i<=6;i++)reset.sample(i==5?busy:good,i*.5);
    assert(reset.stage==Stage::Working&&reset.stable==3);
    for(int i=7;i<=12;i++)reset.sample(good,i*.5);
    assert(reset.stage==Stage::Ready);
    auto unknown=good;unknown.disk=-1; State nodisk(opt);
    for(int i=0;i<=60;++i)nodisk.sample(unknown,i);
    assert(nodisk.stage==Stage::Warning&&nodisk.count==2);
    State late(opt);late.sample(good,0.1);late.sample(good,5.1);assert(late.stage==Stage::Working);
    State stopped(opt,examples());stopped.sample(demoSample(5),1);assert(stopped.count==5);
    auto gone=demoSample(6);gone.processes.erase(L"steam.exe");
    for(int i=2;i<=6;i++)stopped.sample(gone,i);
    assert(stopped.stage==Stage::Working&&!stopped.rows[4].ok);
    stopped.expire(60);assert(stopped.stage==Stage::Warning);
    stopped.sample(demoSample(10),61);assert(stopped.stage==Stage::Warning);
    State noSamples(opt);noSamples.expire(60);assert(noSamples.stage==Stage::Warning);
    Options basic;basic.load=false;basic.net=false;
    State fast(basic);fast.sample(good,0);assert(fast.stage==Stage::Working);
    fast.sample(good,1.5);assert(fast.stage==Stage::Ready);
    State missing(basic,{{Service,L"Driver",L"DRIVER"},{Process,L"app",L"app.exe|APP2.EXE"},{Port,L"local",L"7890"}});
    missing.sample(good,1);assert(missing.count==1);
    auto apps=good;apps.services.insert(L"driver");apps.processes.insert(L"app2.exe");apps.ports.insert(7890);
    missing.sample(apps,1.5);assert(missing.stage==Stage::Ready);
    auto cfg=parseOptions(L"\ufeff; comment\r\nTimeout=5\r\nMovePixels=4\r\nProcess=风扇;fancontrol.exe\r\nPort=bad;66666\r\nPort=代理;7890\r\nSkip=STEAM.exe\r\n");
    assert(cfg.extra.size()==2&&cfg.move==4&&cfg.timeout==60&&cfg.skipped.count(L"steam.exe"));
    assert(serialize(cfg)==serialize(parseOptions(serialize(cfg))));
    State ignored(cfg,examples());assert(ignored.rows.size()==5);
    auto name=targetExe(L"\"C:\\Program Files (x86)\\Steam\\STEAM.EXE\" -silent");
    assert(name==L"steam.exe");assert(!autoMatch(examples()[2],{L"indie-steam.exe"},{}));
    assert(autoMatch(examples()[2],{name},{}));
    Motion p;assert(!p.moved(false,-310,0,1));assert(!p.moved(true,90,10,1));
    assert(!p.moved(true,90,10,1));assert(p.moved(true,90,11,1));assert(!p.moved(false,1,1,1));
    assert(!p.moved(true,400,500,4));assert(!p.moved(true,401,501,4));assert(p.moved(true,404,500,4));
    int frames=0;
    for(bool en:{false,true})for(bool reduced:{false,true})for(int n:{0,3,4,15,48}){
        Options o;o.english=en;o.reduced=reduced;o.timeout=n>3?4:60;
        auto examplesList=n>0?examples():vector<Test>{};
        while(int(examplesList.size())<n)examplesList.push_back({Process,L"Missing",to_wstring(examplesList.size())+L".exe"});
        State demo(o,examplesList);
        for(int f=0;f<540;f++){
            double t=f/60.;if(f%12==0)demo.sample(demoSample(t),t);
            Inspect painter;render(painter,demo,t,t>=8?8:-1);
            if(t>7.4&&t<8){if(n<=3)assert(painter.complete&&!painter.timedout);else assert(!painter.complete&&painter.timedout);}
            if(t>=8.3)assert(painter.calls==0);
            ++frames;
        }
    }
    std::cout<<"All readiness, options, motion and rendering checks passed. "<<frames<<" frames.\n";
}
