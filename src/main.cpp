#include "runtime.h"
#include "settings.h"
using namespace island;
static int run(HINSTANCE inst) {
    int argc=0;
    LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    wstring arg=argc>1?argv[1]:L"";
    auto opt=parseOptions(readText(configPath()));
    if(arg==L"--demo"&&argc==4){
        opt.scale=integer(argv[2],100,70,180);
        opt.english=wstring(argv[3])==L"en";
    }
    if(argv)LocalFree(argv);
    if(arg==L"--login"||arg==L"--check"||arg==L"--demo"){
        Gdiplus::GdiplusStartupInput gps;
        ULONG_PTR token=0;
        if(Gdiplus::GdiplusStartup(&token,&gps,nullptr)!=Gdiplus::Ok)return 2;
        int rc=display(inst,opt,arg==L"--demo",arg==L"--check");
        Gdiplus::GdiplusShutdown(token);
        if(rc&&arg!=L"--login")MessageBoxW(nullptr,L"窗口启动失败，请检查 Windows 图形组件。",L"Startup Island",MB_ICONERROR);
        return rc;
    }
    INITCOMMONCONTROLSEX cc{sizeof(cc), ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&cc);
    Settings ui;
    if(DialogBoxParamW(inst,MAKEINTRESOURCEW(D_SETTINGS),nullptr,optionsDialog,(LPARAM)&ui)==-1){
        MessageBoxW(nullptr,(L"设置界面打开失败。系统错误码 "+to_wstring(GetLastError())).c_str(),L"Startup Island",MB_ICONERROR);
        return 1;
    }
    return 0;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int){
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int result=run(inst);
    if(SUCCEEDED(hr))CoUninitialize();
    return result;
}
