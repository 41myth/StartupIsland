#pragma once
#include "ids.h"
#include "login.h"
#include "monitor.h"
namespace island {
struct Settings {
    HWND h=nullptr,list=nullptr;
    HFONT logo=nullptr;
    Options o;
    vector<Test> autoItems,all;
    LaunchMode boot=Off;
    int alert(const wstring& s,UINT flags=MB_OK|MB_ICONINFORMATION){return MessageBoxW(h,s.c_str(),L"Startup Island",flags);}
    bool checked(int id)const{return IsDlgButtonChecked(h,id)==BST_CHECKED;}
    void set(int id,bool on){CheckDlgButton(h,id,on?BST_CHECKED:BST_UNCHECKED);}
    void status(){
        SetDlgItemTextW(h,C_STATUS,boot==Off?L"登录自启已关闭":boot==Scheduled?L"已开启  ·  登录计划任务":L"已开启  ·  启动文件夹");
        SetDlgItemTextW(h,C_BOOT,boot==Off?L"开启登录自启":L"关闭登录自启");
    }
    static bool has(const vector<Test>& v,const Test& i){
        return std::find(v.begin(),v.end(),i)!=v.end();
    }
    void combo(int id,vector<int> values,int current,const wchar_t* unit){
        auto box=GetDlgItem(h,id);
        if(std::find(values.begin(),values.end(),current)==values.end())values.push_back(current);
        std::sort(values.begin(),values.end());
        for(int v:values){
            auto text=to_wstring(v)+unit;
            int i=ComboBox_AddString(box,text.c_str());
            ComboBox_SetItemData(box,i,v);if(current==v)ComboBox_SetCurSel(box,i);
        }
    }
    int chosen(int id)const{
        auto box=GetDlgItem(h,id);return int(ComboBox_GetItemData(box,ComboBox_GetCurSel(box)));
    }
    void widths(){
        RECT r{}; GetClientRect(list,&r);
        int width=int(r.right)-4;
        ListView_SetColumnWidth(list,0,width*46/100);
        ListView_SetColumnWidth(list,1,width*54/100);
    }
    void add(const Test& a,bool selected){
        if(has(all,a))return;
        int i=int(all.size());
        LVITEMW item{};item.mask=LVIF_TEXT;
        item.iItem=i;item.pszText=const_cast<LPWSTR>(a.name.c_str());
        if(ListView_InsertItem(list,&item)<0)return;
        all.push_back(a);
        wstring info=(a.kind==Service?L"服务    ":a.kind==Port?L"TCP    ":L"进程    ")+a.key;
        ListView_SetItemText(list,i,1,info.data());
        ListView_SetCheckState(list,i,selected);
    }
    void init(HWND parent,Options opt){
        h=parent;o=std::move(opt);list=GetDlgItem(h,C_APPS);
        HINSTANCE inst=GetModuleHandleW(nullptr);
        HICON icon=LoadIconW(inst,MAKEINTRESOURCEW(I_LOGO));
        SendMessageW(h,WM_SETICON,ICON_BIG,(LPARAM)icon);
        SendMessageW(h,WM_SETICON,ICON_SMALL,(LPARAM)icon);
        LOGFONTW f{};GetObjectW((HFONT)SendMessageW(h,WM_GETFONT,0,0),sizeof f,&f);
        f.lfHeight=MulDiv(f.lfHeight,15,10);f.lfWeight=FW_SEMIBOLD;
        wcscpy(f.lfFaceName,L"Segoe UI");
        logo=CreateFontIndirectW(&f);
        if(logo)SendDlgItemMessageW(h,C_LABEL,WM_SETFONT,(WPARAM)logo,TRUE);
        set(C_NETWORK,o.net);set(C_LOAD,o.load);set(C_DISK,o.disk);set(C_AUTO,o.detect);set(C_EN,o.english);
        EnableWindow(GetDlgItem(h,C_DISK),o.load);
        combo(C_SIZE,{75,90,100,110,125,150},o.scale,L"%");
        combo(C_TIMEOUT,{15,30,45,60,90,120},o.timeout,L" 秒");
        SetWindowTheme(list,L"Explorer",nullptr);
        ListView_SetExtendedListViewStyle(list,LVS_EX_DOUBLEBUFFER|LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_LABELTIP);
        LVCOLUMNW column{};column.mask=LVCF_WIDTH;column.cx=180;
        ListView_InsertColumn(list,0,&column);ListView_InsertColumn(list,1,&column);
        autoItems=discover();
        for(auto& a:o.extra)add(a,true);
        if(o.detect)for(auto&a:autoItems)add(a,!o.skipped.count(lower(a.key)));
        for(auto&a:catalog())add(a,false);
        widths();boot=mode();status();
    }
    void custom(){
        wchar_t path[32768]{};OPENFILENAMEW box{};box.lStructSize=sizeof(box);
        box.hwndOwner=h;box.lpstrFile=path;box.nMaxFile=32768;box.lpstrTitle=L"选择要等待的程序（只读取文件名）";
        box.lpstrFilter=L"应用程序 (*.exe)\0*.exe\0\0";
        box.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
        if(!GetOpenFileNameW(&box))return;
        auto exe=fileName(path);
        if(exe.size()<=4||exe.size()>128||lower(exe.substr(exe.size()-4))!=L".exe"||
            exe.find(L';')!=wstring::npos||lower(exe)==lower(fileName(module()))){
            alert(L"请选择其他应用的 .exe 文件。文件名不能包含分号，长度不能超过 128 个字符。");return;
        }
        int i=0;
        for(auto&a:all){
            if(a.kind==Process){
                auto names=split(lower(a.key),L'|');
                if(std::find(names.begin(),names.end(),lower(exe))!=names.end())break;
            }
            ++i;
        }
        if(i==int(all.size()))add(Test{Process,exe.substr(0,exe.size()-4),exe},true);
        else {ListView_SetCheckState(list,i,TRUE);}
        widths();ListView_EnsureVisible(list,i,FALSE);
    }
    Options current()const{
        Options next=o;next.extra.clear();
        next.net=checked(C_NETWORK);next.load=checked(C_LOAD);next.disk=checked(C_DISK);
        next.english=checked(C_EN);next.detect=checked(C_AUTO);next.scale=chosen(C_SIZE);next.timeout=chosen(C_TIMEOUT);
        for(int i=0;i<int(all.size());++i){
            auto &a=all[i];
            bool selected=ListView_GetCheckState(list,i)==1;
            if(next.detect && has(autoItems,a)&&(!selected||!has(o.extra,a))){
                if(selected)next.skipped.erase(lower(a.key));
                else next.skipped.insert(lower(a.key));
            }else if(selected)next.extra.push_back(a);
            if(selected)next.skipped.erase(lower(a.key));
        }
        if(!next.detect)next.skipped.clear();
        return next;
    }
    bool save(){
        auto next=current();
        if(next.extra.size()>48){alert(L"最多可手动选中 48 个项目。");return false;}
        if(!saveText(configPath(),serialize(next))){alert(L"写入配置失败，请检查当前用户的 LocalAppData 目录。",MB_OK|MB_ICONERROR);return false;}
        o=next;return true;
    }
    void toggle(){
        if(boot!=Off){
            if(!disable()){alert(L"无法确认自启已关闭，请检查任务计划程序和启动文件夹。",MB_OK|MB_ICONWARNING);return;}
            boot=Off;status();return;
        }
        if(!save())return;
        bool menu=false;
        boot=enable(menu);status();
        if(boot==Off){
            alert(L"开启失败。请先关闭正在显示的灵动岛，检查本地目录的写入权限，再重试。\r\n"+home(),MB_OK|MB_ICONERROR);return;
        }
        wstring info=boot==Scheduled?L"已创建当前用户的登录计划任务。":L"已改用启动文件夹快捷方式，登录后可能稍晚出现。";
        info+=L"\r\n下次登录时，灵动岛会自动显示。";
        info+=menu?L"\r\n在开始菜单搜索 Startup Island 可修改设置或关闭自启。":L"\r\n请从这里打开设置：\r\n"+appPath();
        alert(info);
    }
    void command(int id) {
        switch(id){
            case C_BOOT:toggle();break;
            case C_LOAD:EnableWindow(GetDlgItem(h,C_DISK),checked(C_LOAD));break;
            case C_AUTO:
                for(int i=0;i<int(all.size());i++)if(has(autoItems,all[i])&&!has(o.extra,all[i])){
                    ListView_SetCheckState(list,i,checked(C_AUTO));
                }
                break;
            case C_ADD:custom();break;
            case C_FOLDER:
                if(!exists(configPath())&&!save())break;
                if(!launch(home()))alert(home());
                break;
            case C_PREVIEW:{
                wstring args=L"--demo "+to_wstring(chosen(C_SIZE))+(checked(C_EN)?L" en":L" zh");
                if(!launch(module(),args))alert(L"预览启动失败。");break;}
            case C_LIVE:if(save()&&!launch(module(),L"--check"))alert(L"检测启动失败。");break;
            case IDOK:if(save())EndDialog(h,IDOK);break;
            case IDCANCEL:EndDialog(h,IDCANCEL);break;
        }
    }
    ~Settings(){if(logo)DeleteObject(logo);}
};
inline INT_PTR CALLBACK optionsDialog(HWND h,UINT m,WPARAM w,LPARAM l) {
    auto self=reinterpret_cast<Settings*>(GetWindowLongPtrW(h,DWLP_USER));
    if(m==WM_INITDIALOG){
        self=reinterpret_cast<Settings*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        self->init(h,parseOptions(readText(configPath())));return TRUE;
    }
    if(!self)return FALSE;
    if(m==WM_COMMAND&&HIWORD(w)==BN_CLICKED){self->command(LOWORD(w));return TRUE;}
    if(m==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(m==WM_DPICHANGED)PostMessageW(h,WM_APP+35,0,0);
    if(m==WM_APP+35){self->widths();return TRUE;}
    return FALSE;
}
}
