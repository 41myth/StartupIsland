#pragma once
#include "monitor.h"
#include "painter.h"
namespace island {
inline double now(){
    static const double freq=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return double(f.QuadPart);}();
    LARGE_INTEGER t;QueryPerformanceCounter(&t);return double(t.QuadPart)/freq;
}
struct Sampler {
    Options opt;
    vector<Test> automatic;
    CRITICAL_SECTION lock{};
    HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HANDLE worker=nullptr;
    Sample last;
    unsigned number=0;
    double measured=0;
    explicit Sampler(Options o):opt(std::move(o)){InitializeCriticalSection(&lock);}
    bool start(){
        if(!stop)return false;
        worker=(HANDLE)_beginthreadex(nullptr,0,entry,this,0,nullptr);
        return worker!=nullptr;
    }
    static unsigned __stdcall entry(void* arg){
        auto& self=*(Sampler*)arg;
        HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        self.loop();
        if(SUCCEEDED(hr))CoUninitialize();
        return 0;
    }
    void loop(){
        if(opt.detect)automatic=discover();
        State state(opt,automatic);
        LoadCounters counters;Services services;
        Names watch;bool ports=false;
        for(auto &r:state.rows){
            if(r.test.kind==Process)for(auto& exe:split(lower(r.test.key),L'|'))watch.insert(exe);
            if(r.test.kind==Port)ports=true;
        }
        while(WaitForSingleObject(stop,0)==WAIT_TIMEOUT){
            Sample s;
            s.desktop=GetShellWindow()!=nullptr && FindWindowW(L"Shell_TrayWnd",nullptr)!=nullptr;
            if(opt.net)s.net=networkReady();
            if(!watch.empty())s.processes=localProcesses(watch);
            if(ports)tcpListeners(s);
            for(auto &r:state.rows)if(r.test.kind==Service && services.status(r.test.key,false))
                s.services.insert(lower(r.test.key));
            if(opt.load)counters.read(s,opt.disk);
            EnterCriticalSection(&lock);
            last=std::move(s);measured=now();++number;
            LeaveCriticalSection(&lock);
            if(WaitForSingleObject(stop,475)!=WAIT_TIMEOUT)break;
        }
    }
    bool poll(State& state,unsigned& seen,double startTime){
        if(!TryEnterCriticalSection(&lock))return false;
        if(number==seen){LeaveCriticalSection(&lock);return false;}
        bool init=seen==0;
        seen=number;auto sample=last;auto t=measured-startTime;
        LeaveCriticalSection(&lock);
        if(init)state=State(opt,automatic);
        state.sample(sample,t);return true;
    }
    void finish(){if(stop)SetEvent(stop);}
    ~Sampler(){
        finish();
        if(worker){
            // A slow performance counter must not leave a background monitor running.
            if(WaitForSingleObject(worker,1200)!=WAIT_OBJECT_0)ExitProcess(0);
            CloseHandle(worker);
        }
        if(stop)CloseHandle(stop);
        DeleteCriticalSection(&lock);
    }
};
inline void writeResult(const State&s,bool manual){
    SYSTEMTIME d;GetLocalTime(&d);
    wchar_t date[80]{};
    swprintf(date,80,L"%04u-%02u-%02u  %02u:%02u:%02u",unsigned(d.wYear),unsigned(d.wMonth),unsigned(d.wDay),
             unsigned(d.wHour),unsigned(d.wMinute),unsigned(d.wSecond));
    wstring out=L"Startup Island    ";
    out+=date;
    out+=manual?L"    手动检测\r\n":L"    登录检测\r\n";
    out+=s.stage==Stage::Ready?L"All set":L"检测超时";
    out+=L"    "+seconds(s.finished)+L"    "+to_wstring(s.count)+L" / "+to_wstring(s.rows.size())+L"\r\n\r\n";
    for(auto&r:s.rows){
        out+=(r.ok?seconds(r.since):L"未就绪")+L"    "+r.test.name+L"    "+r.detail;
        if(!r.test.key.empty())out+=L"    ("+r.test.key+L")";
        out+=L"\r\n";
    }
    out+=L"\r\n时间从本次检测开始计算。每项记录最近一次连续满足条件的起点，非软件实际启动用时。\r\n";
    if(s.opt.load)out+=L"负载条件为 CPU ≤ "+to_wstring(s.opt.maxCPU)+L"%"+
        (s.opt.disk?L"，磁盘 ≤ "+to_wstring(s.opt.maxDisk)+L"%":L"")+L"，持续 "+to_wstring(s.opt.quiet)+L" 秒。破折号表示未取得数据。\r\n";
    saveText(logPath(manual),out);
}
struct Placement {
    int cx=0,top=0;double scale=1;
    void reset(const Options& o){
        HMONITOR mon=MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO m{};m.cbSize=sizeof(m);
        if(!GetMonitorInfoW(mon,&m))m.rcWork={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
        RECT r=m.rcWork;
        UINT dx=96,dy=96;
        if(FAILED(GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&dx,&dy)))dx=96;
        double factor=std::max(1.,dx/96.);
        cx=(r.left+r.right)/2;
        scale=std::max(.45,std::min({factor*o.scale/100.,(r.right-r.left-10.)/vw,(r.bottom-r.top-10.)/vh}));
        top=int(std::min<double>(r.bottom-(vh-startY)*scale,r.top+o.top*factor));
    }
};
constexpr wchar_t overlayClass[]=L"StartupIsland.Overlay.1";
inline LRESULT CALLBACK overlayProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_NCHITTEST)return HTTRANSPARENT;
    if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_CLOSE){DestroyWindow(h);return 0;}
    if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
    if(m==WM_DISPLAYCHANGE||m==WM_DPICHANGED||m==WM_SETTINGCHANGE){PostMessageW(h,WM_APP+32,0,0);return 0;}
    return DefWindowProcW(h,m,w,l);
}
inline int display(HINSTANCE inst,Options opt,bool demo,bool manual){
    HANDLE once=CreateMutexW(nullptr,FALSE,L"Local\\StartupIsland.Overlay.1");
    if(!once||GetLastError()==ERROR_ALREADY_EXISTS){
        if(once)CloseHandle(once);
        if(demo||manual)MessageBoxW(nullptr,L"灵动岛正在运行，请先移动鼠标或按 Esc 关闭它。",L"Startup Island",MB_OK);
        return 0;
    }
    if(demo)opt=demoOptions(opt);
    State s(opt,demo?examples():vector<Test>{});
    WNDCLASSW wc{};wc.lpfnWndProc=overlayProc;wc.hInstance=inst;wc.lpszClassName=overlayClass;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    RegisterClassW(&wc);
    HWND h=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,
                 overlayClass,L"Startup Island",WS_POPUP,0,0,1,1,nullptr,nullptr,inst,nullptr);
    if(!h){CloseHandle(once);return 1;}
    Placement pos;pos.reset(opt);Buffer buffer;Motion pointer;
    bool visible=false,dirty=true,quit=false,logged=false,firstDraw=true;
    bool wasEsc=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;
    double start=now(),hide=-1,nextDraw=0,nextDemo=0;
    unsigned seen=0;
    Sampler sampler(opt);
    if(!demo&&!sampler.start()){DestroyWindow(h);CloseHandle(once);return 1;}
    int result=0;
    bool timer=timeBeginPeriod(1)==TIMERR_NOERROR;
    while(!quit){
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){quit=true;break;}
            if(msg.message==WM_APP+32){pos.reset(opt);pointer.armed=false;dirty=true;continue;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(quit || !IsWindow(h))break;
        double t=now()-start;
        if(s.stage==Stage::Working && hide<0){
            if(demo){while(nextDemo<=t&&s.stage==Stage::Working){s.sample(demoSample(nextDemo),nextDemo);nextDemo=std::round((nextDemo+.2)*5)/5;}}
            else if(sampler.poll(s,seen,start))dirty=true;
            s.expire(t);
        }
        if(s.stage!=Stage::Working && !logged){
            logged=true;dirty=true;sampler.finish();
            if(!demo)writeResult(s,manual);
        }
        bool esc=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;
        bool armed=logged && t>=s.finished+armDelay(s);
        POINT pt{};
        bool moved=GetCursorPos(&pt)&&pointer.moved(armed,pt.x,pt.y,opt.move);
        if(hide<0&&((esc&&!wasEsc)||moved)){hide=t;dirty=true;}
        wasEsc=esc;
        if(hide>=0 && t-hide>=exitTime(s))break;
        bool frozen=armed && hide<0 && (s.stage==Stage::Ready||int(s.rows.size())-s.count<=maxRows);
        if(armed && timer && hide<0){timeEndPeriod(1);timer=false;}
        if(hide>=0 && !timer)timer=timeBeginPeriod(1)==TIMERR_NOERROR;
        if(dirty || (!frozen&&t>=nextDraw) || (frozen && firstDraw)){
            if(!buffer.update(h,pos.scale,pos.cx,pos.top,s,t,hide)){result=1;break;}
            if(!visible){
                SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
                visible=true;
            }
            dirty=false;firstDraw=!frozen;
            double interval=1./60;
            if(armed && hide<0)interval=.05;
            else if(opt.reduced && hide<0)interval=.1;
            else if(t>1 && !logged && hide<0 && t-s.progressAt>.5)interval=1./36;
            nextDraw=t+interval;
        }
        DWORD ms=frozen?24:DWORD(std::clamp(ceil((nextDraw-(now()-start))*1000),1.,22.));
        MsgWaitForMultipleObjectsEx(0,nullptr,ms,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
    if(timer)timeEndPeriod(1);
    if(IsWindow(h))DestroyWindow(h);
    CloseHandle(once);
    return result;
}
}
