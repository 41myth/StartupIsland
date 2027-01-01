#pragma once
#include "scene.h"
#include <gdiplus.h>
namespace island {
using F=Gdiplus::REAL;
struct Painter:Canvas{
    Gdiplus::Graphics g;
    Gdiplus::FontFamily ui{L"Segoe UI"}, cjk{L"Microsoft YaHei UI"};
    explicit Painter(Gdiplus::Bitmap *image,double scale,bool clear=true):g(image){
        if(clear)g.Clear(Gdiplus::Color(0,0,0,0));
        g.SetPageUnit(Gdiplus::UnitPixel);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g.ScaleTransform(F(scale),F(scale));
    }
    static Gdiplus::Color tint(RGB24 c,double a) {
        return Gdiplus::Color(Gdiplus::ARGB((unsigned(sat(a)*255+.5)<<24)|c));
    }
    void box(double x,double y,double w,double h,double rad,RGB24 c,double a)override{
        if(w<=0||h<=0||a<=0)return;
        Gdiplus::SolidBrush b(tint(c,a));
        F d=F(std::min({w,h,2*rad}));
        if(d<.9){g.FillRectangle(&b,F(x),F(y),F(w),F(h));return;}
        if(d==F(w)&&d==F(h)){g.FillEllipse(&b,F(x),F(y),d,d);return;}
        Gdiplus::GraphicsPath q;
        q.AddArc(F(x),F(y),d,d,180.f,90.f);
        q.AddArc(F(x+w)-d,F(y),d,d,270.f,90.f);
        q.AddArc(F(x+w)-d,F(y+h)-d,d,d,0.f,90.f);
        q.AddArc(F(x),F(y+h)-d,d,d,90.f,90.f);
        q.CloseFigure();g.FillPath(&b,&q);
    }
    void line(double x,double y,double u,double v,double width,RGB24 c,double a)override{
        Gdiplus::Pen pen(tint(c,a),F(width));
        pen.SetLineCap(Gdiplus::LineCapRound,Gdiplus::LineCapRound,Gdiplus::DashCapRound);
        g.DrawLine(&pen,F(x),F(y),F(u),F(v));
    }
    void arc(double x,double y,double r,double start,double sweep,double width,RGB24 c,double a)override{
        Gdiplus::Pen pen(tint(c,a),F(width));
        pen.SetLineCap(Gdiplus::LineCapRound,Gdiplus::LineCapRound,Gdiplus::DashCapRound);
        g.DrawArc(&pen,F(x-r),F(y-r),F(2*r),F(2*r),F(start),F(sweep));
    }
    void text(const wstring& s,double x,double mid,double width,double size,bool bold,bool right,RGB24 c,double a)override{
        if(a<=0 || s.empty())return;
        Gdiplus::SolidBrush b(tint(c,a));
        bool chinese=false;for(auto ch:s)chinese|=ch>=0x2e80;
        auto family=chinese&&cjk.IsAvailable()?&cjk:ui.IsAvailable()?&ui:Gdiplus::FontFamily::GenericSansSerif();
        Gdiplus::Font font(family,F(size),bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
        Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
        format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        format.SetAlignment(right?Gdiplus::StringAlignmentFar:Gdiplus::StringAlignmentNear);
        format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::RectF rect(F(x),F(mid-size),F(width),F(size*2));
        g.DrawString(s.c_str(),-1,&font,rect,&format,&b);
    }
};
// Reuse a top-down DIB. GDI+ writes premultiplied BGRA which UpdateLayeredWindow expects.
struct Buffer{
    HDC dc=nullptr;HBITMAP dib=nullptr;HGDIOBJ old=nullptr;void* pixels=nullptr;
    int w=0,h=0,cachedRows=-1;
    vector<BYTE> cached;
    void clear(){
        if(dc && old)SelectObject(dc,old);
        if(dib)DeleteObject(dib);
        if(dc)DeleteDC(dc);
        dc=nullptr;dib=nullptr;old=nullptr;pixels=nullptr;cachedRows=-1;cached.clear();
    }
    ~Buffer(){clear();}
    bool update(HWND hwnd,double scale,int cx,int top,const State&s,double t,double hideAt) {
        int width=int(ceil(scale*vw)),height=int(ceil(scale*vh));
        if(!dib || w!=width||h!=height){
            clear();w=width;h=height;
            BITMAPINFO bi{};auto& b=bi.bmiHeader;
            b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
            dc=CreateCompatibleDC(nullptr);
            if(!dc)return false;
            dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
            if(!dib||!pixels)return false;
            old=SelectObject(dc,dib);
        }
        {
            // Reuse the expensive shadow while only text, ticks and meters change.
            bool steady=s.stage==Stage::Working && t>=.82 && hideAt<0;
            int n=std::min(maxRows,int(s.rows.size()));
            if(steady && cachedRows!=n){
                cached.resize(size_t(w)*h*4);
                Gdiplus::Bitmap bg(w,h,w*4,PixelFormat32bppPARGB,cached.data());
                if(bg.GetLastStatus()!=Gdiplus::Ok)return false;
                Painter base(&bg,scale);
                panel(base,left,startY,barW,82+31*n,28,1,s.opt.opacity/100.);
                base.g.Flush(Gdiplus::FlushIntentionSync);
                cachedRows=n;
            }
            if(steady)memcpy(pixels,cached.data(),cached.size());
            Gdiplus::Bitmap image(w,h,w*4,PixelFormat32bppPARGB,(BYTE*)pixels);
            if(image.GetLastStatus()!=Gdiplus::Ok)return false;
            Painter painter(&image,scale,!steady);
            render(painter,s,t,hideAt,!steady);
            painter.g.Flush(Gdiplus::FlushIntentionSync);
        }
        POINT origin{},to{cx-w/2,top-int(lround(startY*scale))};
        SIZE sz{w,h};BLENDFUNCTION blendFunc{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        return UpdateLayeredWindow(hwnd,nullptr,&to,&sz,dc,&origin,0,&blendFunc,ULW_ALPHA)!=FALSE;
    }
};
}
