#pragma once
#include "core.h"
namespace island {
using RGB24=unsigned;
constexpr int vw=430, vh=336, barW=362, left=34, startY=15, maxRows=6;
constexpr unsigned mint=0x67f5b6, ice=0x74dfff, white=0xf7f8fc, dim=0xa6aab2, amber=0xffbd69;
struct Canvas {
    virtual ~Canvas()=default;
    virtual void box(double x,double y,double w,double h,double rad,RGB24 c,double alpha)=0;
    virtual void line(double x,double y,double u,double v,double width,RGB24 c,double alpha)=0;
    virtual void arc(double x,double y,double r,double start,double sweep,double width,RGB24 c,double alpha)=0;
    virtual void text(const wstring& s,double x,double mid,double width,double size,bool bold,bool right,RGB24 c,double alpha)=0;
    void circle(double x,double y,double r,RGB24 c,double a){box(x-r,y-r,2*r,2*r,r,c,a);}
};
inline RGB24 blend(RGB24 x,RGB24 y,double a){
    RGB24 result=0;
    for(int i=0;i<=16;i+=8)result|=RGB24(mix((x>>i)&255,(y>>i)&255,sat(a))+.5)<<i;
    return result;
}
inline void waveform(Canvas& p,double x,double y,double t,double opacity){
    for(int i=0;i<5;++i){
        double h=4+(i==2?16:(i%2?11:6))*(.63+.37*sin(t*6.3-i*1.28));
        p.box(x-11+4.7*i,y-h/2,3.3,h,1.65,blend(ice,mint,i/4.),opacity);
    }
}
inline void check(Canvas& p,double x,double y,double r,double anim,double a) {
    double z=sat(anim*1.7);
    double k=r*(.72+.28*smooth(z)+.11*sin(z*3.14159));
    p.circle(x,y,k,mint,a*z);
    double v=sat((anim-.19)/.27), w=sat((anim-.46)/.54);
    if(v>0)p.line(x-.44*k,y,x+(-.44+.32*v)*k,y+.31*k*v,k*.209,0x06251d,a);
    if(w>0)p.line(x-.12*k,y+.31*k,x+(-.12+.59*w)*k,y+(.31-.63*w)*k,k*.209,0x06251d,a);
}
inline void warn(Canvas& p,double x,double y,double r,double a){
    p.circle(x,y,r,amber,a);
    p.line(x,y-.49*r,x,y+.06*r,.21*r,0x311700,a);p.circle(x,y+.44*r,.13*r,0x311700,a);
}
inline void icon(Canvas& p,const Test& app,double x,double y,double a){
    unsigned c=0xbabfc9;
    auto l=[&](double i,double j,double u,double v){p.line(x+i,y+j,x+u,y+v,1.43,c,a);};
    auto b=[&](double i,double j,double w,double h,double r){p.box(x+i,y+j,w,h,r,c,a);};
    auto arc=[&](double i,double j,double r,double start=0.,double d=360.){p.arc(x+i,y+j,r,start,d,1.43,c,a);};
    switch(app.kind){
    case Desktop:
        for(int i:{-7,1})for(int j:{-7,1})b(i,j,6.3,6.3,.85);
        break;
    case Network:
        arc(0,0,7.2);l(-6.6,0,6.6,0);p.arc(x-5,y,8.1,-58,116,1.34,c,a);p.arc(x+5,y,8.1,122,116,1.34,c,a);
        break;
    case Load:
        l(-8,0,-5,0);l(-5,0,-2,-6);l(-2,-6,1.5,6);l(1.5,6,4.5,-1);l(4.5,-1,8,-1);
        break;
    case Port:arc(-4.7,3.8,2.55);arc(4.7,-3.8,2.55);l(-2.7,2.2,2.7,-2.2);
        l(-6,-2,-6,-5);l(-6,-5,-3,-5);l(6,2,6,5);l(6,5,3,5);break;
    case Service:arc(0,0,5.8);arc(0,0,2);
        for(int i=0;i<8;++i){double v=i*.785398;l(cos(v)*6,sin(v)*6,cos(v)*7.65,sin(v)*7.65);}break;
    default:{
        auto key=lower(app.key);
        if(key.find(L"fancontrol")!=wstring::npos){
            for(int i=0;i<4;++i){
                double v=i*1.570796;
                auto dx=[v](double u,double w){return u*cos(v)-w*sin(v);};
                auto dy=[v](double u,double w){return u*sin(v)+w*cos(v);};
                arc(dx(1.8,-4.5),dy(1.8,-4.5),2.5,-170+i*90,292);
                l(dx(-.7,-4.65),dy(-.7,-4.65),dx(0,-1),dy(0,-1));
            }p.circle(x,y,1.55,c,a);
        } else if(key.find(L"steam.exe")!=wstring::npos){
            arc(3,-3,3.6);arc(-3.5,3.7,2.6);l(-8,1.8,-3,4);l(-4,1,-.5,-4.2);l(-.8,4,4, .6);
            p.circle(x+3,y-3,1.5,c,a);
        } else {
            for(int i:{-6,1})for(int j:{-6,1})b(i,j,5,5,1.7);
        }break;}
    }
}
inline double bounce(double x){
    x=sat(x);return 1+(x-1)*(x-1)*(1.68*(x-1)+.68);
}
inline double exitTime(const State&s){return s.opt.reduced?.10:.265;}
inline void panel(Canvas& p,double x,double y,double w,double h,double r,double a,double opacity){
    for(int i=18;i>0;--i){
        double d=i*1.27;
        p.box(x-d,y-d*.6+7,w+2*d,h+1.45*d,r+d*.8,0x020712,a*.046*pow(1-i/19.,1.45));
    }
    p.box(x-.7,y-.7,w+1.4,h+1.4,r+.7,0x838893,a*.32);
    p.box(x,y,w,h,r,0x090a0d,a*opacity);
    p.box(x+14,y+.2,w-28,.7,.35,0xc6d6ea,a*.09);
}
inline void render(Canvas& p,const State& s,double t,double hideAt=-1, bool drawPanel=true) {
    bool en=s.opt.english, ready=s.stage==Stage::Ready, warning=s.stage==Stage::Warning, reduced=s.opt.reduced;
    const int n=int(s.rows.size()), nVis=std::min(maxRows,warning&&n>maxRows?n-s.count:n);
    const double age=ready?t-s.finished:-5;
    double appear=reduced?1:smooth(t/.21), out=hideAt<0?0:smooth((t-hideAt)/exitTime(s)),a=appear*(1-out);
    if(a<=0)return;
    double opening=reduced?1:bounce((t-.16)/.58);
    double closing=reduced?double(ready):bounce((age-.30)/.56);
    double expanded=opening*(1-closing);
    double w=mix(mix(114,barW,opening),177,closing);
    double h=mix(mix(42,82+31*nVis,opening),50,closing);
    double y=startY-(reduced?0:16*(1-appear)+14*out);
    double center=vw/2.;
    w*=1-(reduced?0:.23*out);h*=1-(reduced?0:.15*out);
    if(drawPanel)panel(p,center-w/2,y,w,h, std::min(h/2.,25+3*expanded),a,s.opt.opacity/100.);
    double dial=reduced?0:1-smooth((t-.18)/.17);
    if(dial>0)waveform(p,center,y+h/2,t,dial*a);
    double ink=reduced?double(!ready):smooth((t-.36)/.23)*(1-smooth((age-.2)/.22));
    ink*=a*(1-smooth(out/.48));
    if(ink>.0001) {
        const double x=left+22, right=vw/2.+barW/2.-22, span=right-x;
        double yy=y+2-5*(1-sat(opening))-(1-sat(ink))*2;
        if(warning)warn(p,x+10,yy+28,10,ink);
        else if(ready)check(p,x+10,yy+28,10,reduced?1:sat(age/.23),ink);
        else waveform(p,x+11,yy+28,reduced?0:t,ink);
        wstring title=warning?(en?L"Still waiting on "+to_wstring(n-s.count):L"还有 "+to_wstring(n-s.count)+L" 项未就绪")
                             :(en?L"Getting ready":L"正在准备桌面");
        p.text(title,x+36,yy+27,206,17,true,false,white,ink);
        double clock=s.stage==Stage::Working?t:s.finished;
        p.text(seconds(clock),right-68,yy+27,68,13,false,true,dim,ink);
        double ratio=reduced?double(s.count)/n:s.ratio(t);
        double gap=n>20?1.2:3, unit=(span-gap*(n-1))/n;
        for(int i=0;i<n;++i){
            double xx=x+i*(unit+gap);
            p.box(xx,yy+51,unit,3.6,1.8,0x303136,ink);
            double len=sat(ratio*n-i)*unit;
            if(len>.35)p.box(xx,yy+51,len,3.6,1.8,blend(ice,mint,i/double(std::max(1,n-1))),ink);
        }
        vector<int> ids;
        for(int k=0;k<n;++k)if(!s.rows[k].ok)ids.push_back(k);
        if(n<=maxRows || !warning){
            ids.clear();
            for(int i=0;i<n;++i)ids.push_back(i);
        }
        int pages=(int(ids.size())+maxRows-1)/maxRows;
        double phase=fmod(warning?t-s.finished:t,3.5);
        int page=int((warning?t-s.finished:t)/3.5)%std::max(1,pages);
        int from=page*maxRows, stop=std::min(from+maxRows,int(ids.size()));
        double pageAlpha=pages<=1||reduced?1:smooth(phase/.15)*smooth((3.5-phase)/.15);
        for(int j=from;j<stop;++j) {
            int index=ids[j];auto& r=s.rows[index];
            double enter=reduced?1:smooth((t-.38-.043*(j-from))/.24);
            double alpha=ink*pageAlpha*enter;
            double cy=yy+79+(j-from)*31+4*(1-enter);
            icon(p,r.test,x+8,cy,alpha);
            bool fail=warning&&!r.ok;
            RGB24 label=fail?amber:(r.ok?0xbac0c9:white);
            p.text(r.test.name,x+28,cy,r.test.kind==Load?110:185,13.5,false,false,label,alpha);
            wstring msg=r.detail;
            if(fail && r.test.kind!=Load)msg=en?L"Timed out":L"等待超时";
            if(msg.empty())msg=en?L"Checking":L"检测中";
            p.text(msg,right-169,cy,145,12.2,false,true,fail?amber:(r.ok?0x9399a3:0xc4cad4),alpha);
            if(fail)warn(p,right-7,cy,7.2,alpha);
            else if(r.ok)check(p,right-7,cy,7.2,reduced?1:sat((t-r.since)/.30),alpha);
            else {
                p.arc(right-7,cy,5.9,0,360,1.65,0x3a3e48,alpha);
                p.arc(right-7,cy,5.9,reduced?-120:std::fmod(t*298+index*49,360.),105,1.75,ice,alpha);
            }
        }
        if(pages>1){
            double dx=std::min(10.,180./pages);
            for(int i=0;i<pages;i++)p.circle(center+(i-(pages-1)*.5)*dx,y+h-11,1.8,i==page?white:0x505563,ink);
        }
    }
    if(ready){
        double enter=reduced?1:smooth((age-.54)/.24);
        if(enter>0) {
            double u=center-88.5,v=y+h*.5,alpha=a*enter;
            check(p,u+26,v,11.5,reduced?1:sat((age-.56)/.42),alpha);
            p.text(L"All set",u+48,v,62,17.5,true,false,white,alpha);
            p.box(u+108,v-7,1,14,.5,0x35363a,alpha);
            p.text(seconds(s.finished),u+110,v+.5,51,12.8,false,true,dim,alpha);
        }
    }
}
}
