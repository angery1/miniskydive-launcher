#pragma once
#include <gdiplus.h>
#include <cmath>
using Gdiplus::Graphics;
using Gdiplus::GraphicsPath;
using Gdiplus::SolidBrush;
using Gdiplus::Color;
using Gdiplus::Pen;
using Gdiplus::REAL;
// Window client units are logical pixels at 96 dpi.
constexpr int WIDTH=548, HEIGHT=522;
enum Command {
    API=100, DS=101,GPT,UPDATES, CODEX=110,ANTIGRAVITY,AGY,DESKTOP,
    APPLY=120, START, APIDS=130,APIGPT, MODEL=140,URL,SECRET,
    RESTORE=150,CANCEL,SAVE,UP_BACK=160,UP_DAILY,UP_CHANNEL,UP_RELEASE,
    UP_CORE,UP_CLI,UP_ANTI,UP_STORE,UP_UNDO,UP_CHECK,UP_ALL,
    PICK_MODEL=180,MODEL_FILTER,MODEL_REFRESH,MODEL_SEARCH,MODEL_LIST
};
struct Palette {
    COLORREF bg,card,ink,muted,line,blue,tint,good,goodbg,warning,hot,primary,down;
};
static Palette colors;
static HWND frame;
static HINSTANCE appInstance;
static Profile prefs;
static int provider=0,way=0,editProvider=0,hovered=0;
static bool editing=false,dark=false,hasKey[2]={},present[4]={};
static bool center=false;
#include "update_state.hpp"
static bool atOfficial=true,hasEditKey=false;
static bool warn=false;
static wstring status;
static HICON mark;
static HBRUSH cardBrush;
static float factor=1;
static int px(float x){return (int)std::lround(factor*x);}
static HFONT fonts[9]{};
enum Face {CAPTION,NOTE,REGULAR,BOLD,LABEL,HERO,CODETEXT,SMALLBOLD,TITLE};
static HWND item(int id){return GetDlgItem(frame,id);}
static void theme(){
    DWORD light=1,size=4;
    RegGetValueW(HKEY_CURRENT_USER,L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    dark=!light;
    colors=dark?Palette{
        RGB(21,25,32),RGB(33,39,49),RGB(238,243,252),RGB(177,189,206),RGB(65,76,94),
        RGB(133,184,255),RGB(28,53,87),RGB(98,214,174),RGB(24,61,53),RGB(255,176,119),
        RGB(45,54,69),RGB(35,102,224),RGB(24,84,200)
    }:Palette{
        RGB(246,248,252),RGB(255,255,255),RGB(22,38,62),RGB(80,98,121),RGB(211,220,232),
        RGB(26,91,199),RGB(234,243,255),RGB(12,117,88),RGB(225,246,237),RGB(177,73,24),
        RGB(238,243,251),RGB(28,95,213),RGB(20,74,179)
    };
    if(cardBrush)DeleteObject(cardBrush);
    cardBrush=CreateSolidBrush(colors.card);
    BOOL on=dark;
    DwmSetWindowAttribute(frame,20,&on,sizeof(on));
}
static void createFonts(){
    int sz[]={12,13,14,14,15,22,14,12,16};
    int weight[]={400,400,400,600,600,700,400,600,600};
    for(int j=0;j<9;j++){
        if(fonts[j])DeleteObject(fonts[j]);
        fonts[j]=CreateFontW(-px(sz[j]),0,0,0,weight[j],FALSE,FALSE,FALSE,DEFAULT_CHARSET,
           OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,
           j==HERO?L"Segoe UI":(j==CODETEXT?L"Consolas":L"Microsoft YaHei UI"));
    }
}
static void solid(HDC dc,int x,int y,int w,int h,COLORREF c){
    RECT r{px(x),px(y),px(x+w),px(y+h)};
    SetDCBrushColor(dc,c);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
static void text(HDC dc,int x,int y,int w,int h,const wstring& s,int face,COLORREF c,UINT align=DT_LEFT){
    RECT r{px(x),px(y),px(x+w),px(y+h)};
    auto old=SelectObject(dc,fonts[face]);SetTextColor(dc,c);SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,s.c_str(),(int)s.size(),&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);
    SelectObject(dc,old);
}
static Color color(COLORREF c){return Color(255,GetRValue(c),GetGValue(c),GetBValue(c));}
static void rounded(HDC dc,float x,float y,float w,float h,float r,COLORREF fill,COLORREF edge,float stroke=1.f){
    Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.ScaleTransform(factor,factor);
    GraphicsPath path;
    const float d=2*r;
    path.AddArc(x,y,d,d,180.f,90.f);path.AddArc(x+w-d,y,d,d,270.f,90.f);
    path.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);path.AddArc(x,y+h-d,d,d,90.f,90.f);
    path.CloseFigure();
    SolidBrush b(color(fill));g.FillPath(&b,&path);
    if(stroke){Pen p(color(edge),stroke);g.DrawPath(&p,&path);}
}
// Lightweight line icons, drawn without a font or image library at runtime.
static void pict(HDC dc,int id,float x,float y,COLORREF c,float scale=1.f){
    Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.TranslateTransform(x*factor,y*factor);
    g.ScaleTransform(factor*scale,factor*scale);
    Pen p(color(c),1.85f);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);p.SetLineJoin(Gdiplus::LineJoinRound);
    SolidBrush b(color(c));
    auto line=[&](float x1,float y1,float x2,float y2){g.DrawLine(&p,x1,y1,x2,y2);};
    if(id==API){
        g.DrawEllipse(&p,9,9,6,6);g.DrawEllipse(&p,4,4,16,16);
        for(int j=0;j<8;j++){double a=3.14159265*j/4;line(12+8*cos(a),12+8*sin(a),12+10*cos(a),12+10*sin(a));}
    }else if(id==CODEX){
        g.DrawArc(&p,2,2,20,20,48,265);line(8,9,11,12);line(11,12,8,15);line(14,15,17,15);
        line(18,5,20,5);line(19,4,19,6);line(19,15,22,15);line(20.5f,13.5f,20.5f,16.5f);
    }else if(id==ANTIGRAVITY){
        g.DrawBezier(&p,2,19,7,19,7,5,12,5);g.DrawBezier(&p,12,5,17,5,17,19,22,19);
        g.DrawBezier(&p,8,17,9,16,11,12,14,14);
    }else if(id==AGY){
        g.DrawRectangle(&p,2,4,20,16);line(6,9,9,12);line(9,12,6,15);line(12,15,17,15);
    }else if(id==DESKTOP){
        line(3,11,3,13);line(7.5f,7,7.5f,17);line(12,3,12,21);line(16.5f,8,16.5f,16);line(21,10,21,14);
    }else if(id==START){
        line(5,12,19,12);line(13,6,19,12);line(13,18,19,12);
    }else if(id==SAVE){
        line(5,12,10,17);line(10,17,19,7);
    }else if(id==RESTORE){
        g.DrawArc(&p,4,4,16,16,-145,292);line(4,3,4,9);line(4,9,10,9);
    }else if(id==1){
        g.FillEllipse(&b,2,2,20,20);
        Pen check(color(dark?colors.bg:RGB(255,255,255)),2.1f);
        check.SetStartCap(Gdiplus::LineCapRound);check.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLine(&check,7,12,10,15);g.DrawLine(&check,10,15,17,8);
    }else if(id==2){
        g.DrawEllipse(&p,3,3,18,18);
    }else if(id==3){
        g.FillEllipse(&b,7,7,10,10);
    }
}
#include "model_view.hpp"
static bool selected(int id){
    if(id==DS||id==GPT)return id==DS+provider;
    if(id==APIDS||id==APIGPT)return id==APIDS+editProvider;
    return id>=CODEX&&id<=DESKTOP&&id==CODEX+way;
}
static wstring primaryLabel(){
    if(editing&&models::expanded)return L"选用此模型";
    if(editing)return L"保存并返回";
    return wstring(L"打开 ")+modeNames[way];
}
static void drawChoice(HDC dc,int id,int w,int h,bool hot,bool pressed){
    bool active=selected(id);
    const auto& c=colors;
    COLORREF base=active?c.tint:hot||pressed?c.hot:c.card;
    COLORREF accent=active||hot?c.blue:c.line;
    rounded(dc,1,1,w-2,h-2,12,base,accent,active?1.7f:1.f);
    pict(dc,active?1:2,w-32,(h-19)*.5f,active?c.blue:c.line,.82f);
    if(id==DS||id==GPT){
        int j=id-DS;
        text(dc,16,11,w-55,22,j?L"GPT  ·  OpenAI":L"DeepSeek",TITLE,active?c.blue:c.ink);
        text(dc,16,37,w-54,21,wide(prefs.model[j]),NOTE,c.muted);
    }else if(id>=CODEX&&id<=DESKTOP){
        int m=id-CODEX;
        const wchar_t* captions[]={L"Codex 桌面应用",L"图形桌面应用",L"Antigravity CLI  ·  agy",L"直接打字或说话"};
        pict(dc,id,16,(h-24)*.5f,active?c.blue:c.muted);
        text(dc,52,9,w-88,22,modeNames[m],LABEL,active?c.blue:c.ink);
        text(dc,52,31,w-88,23,present[m]?captions[m]:L"未检测到客户端",CAPTION,present[m]?c.muted:c.warning);
    }else{
        text(dc,14,0,w-52,h,id==APIDS?L"DeepSeek":L"GPT  ·  OpenAI",BOLD,active?c.blue:c.ink);
    }
}
#include "update_view.hpp"
static void button(DRAWITEMSTRUCT* d){
    const int id=d->CtlID;
    RECT r=d->rcItem;int width=r.right-r.left,height=r.bottom-r.top;
    int w=(int)std::lround(width/factor),h=(int)std::lround(height/factor);
    const auto& c=colors;
    bool hot=id==hovered,down=(d->itemState&ODS_SELECTED)!=0;
    HDC dc=CreateCompatibleDC(d->hDC);
    HBITMAP bmp=CreateCompatibleBitmap(d->hDC,width,height);
    auto old=SelectObject(dc,bmp);
    bool footer=id==APPLY||id==START||id==CANCEL||id==SAVE||(id>=UP_UNDO&&id<=UP_ALL);
    solid(dc,0,0,w+2,h+2,footer?c.card:c.bg);
    if(id>=PICK_MODEL){
        models::paintButton(dc,id,w,h,hot||down);
    }else if(id>=UP_BACK || id==UPDATES){
        updates::paintButton(dc,id,w,h,hot||down);
    }else if((id>=DS&&id<=GPT)||(id>=CODEX&&id<=DESKTOP)||(id>=APIDS&&id<=APIGPT)){
        drawChoice(dc,id,w,h,hot,down);
    }else if(id==START||id==SAVE){
        const auto fill=down||hot?c.down:c.primary;
        rounded(dc,1,1,w-2,h-2,10,fill,fill,0);
        text(dc,5,0,w-29,h,primaryLabel(),LABEL,RGB(255,255,255),DT_CENTER);
        pict(dc,id,w-39,(h-19)*.5f,RGB(255,255,255),.83f);
    }else if(id==RESTORE){
        if(hot)rounded(dc,1,1,w-2,h-2,8,c.tint,c.tint,0);
        pict(dc,id,5,(h-17)*.5f,c.blue,.7f);
        text(dc,26,0,w-27,h,L"恢复官方配置",NOTE,c.blue);
    }else{
        rounded(dc,1,1,w-2,h-2,9,hot||down?c.hot:c.card,c.line);
        if(id==API){
            pict(dc,API,13,(h-18)*.5f,c.ink,.75f);
            text(dc,38,0,w-41,h,L"API 设置",NOTE,c.ink);
        }else text(dc,0,0,w,h,id==CANCEL?(models::expanded?L"收起列表":L"取消"):L"仅应用选择",BOLD,c.ink,DT_CENTER);
    }
    if((d->itemState&ODS_FOCUS)&&!(d->itemState&ODS_NOFOCUSRECT)){
        RECT focus{px(5),px(5),width-px(5),height-px(5)};DrawFocusRect(dc,&focus);
    }
    BitBlt(d->hDC,0,0,width,height,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
static void render(HDC dc){
    const auto &c=colors;
    solid(dc,0,0,WIDTH,HEIGHT,c.bg);
    solid(dc,0,444,WIDTH,78,c.card);solid(dc,0,444,WIDTH,1,c.line);
    DrawIconEx(dc,px(25),px(20),mark,px(40),px(40),0,nullptr,DI_NORMAL);
    if(center){
        updates::renderCenter(dc);
    }else if(!editing){
        text(dc,77,13,290,31,L"MiniSkydive",HERO,c.ink);
        wstring subtitle=L"v"+updates::current+L"  ·  打开目标后自动退出";
        if(updates::newer())subtitle=L"可更新至 v"+updates::release+L"  ·  点击更新中心";
        if(updates::interrupted)subtitle=L"上次更新中断，请打开更新中心";
        text(dc,78,42,218,22,subtitle,CAPTION,updates::interrupted?c.warning:updates::newer()?c.blue:c.muted);
        text(dc,25,82,200,22,L"执行模型",LABEL,c.ink);
        const bool ok=hasKey[provider];
        wstring badge=ok?(isOfficial(provider,prefs.url[provider])?L"官方 API  ·  密钥已保存":L"自定义接口  ·  密钥已保存"):L"请先设置 API 密钥";
        text(dc,240,82,282,22,badge,NOTE,ok?c.good:c.warning,DT_RIGHT);
        text(dc,25,200,210,23,L"操控方式",LABEL,c.ink);
        text(dc,250,200,272,23,way==3?L"直接操控":L"通过 MCP 调用",NOTE,c.muted,DT_RIGHT);
        if(!status.empty()){
            text(dc,25,388,499,42,status,NOTE,warn?c.warning:c.good);
        }else{
            wstring hint=way==3?L"在悬浮窗中输入指令，按 Enter 发送，按 Esc 停止。":
                wstring(L"在 ")+modeNames[way]+L" 中输入「用 MiniSkydive …」，默认由 "+names[provider]+L" 执行。";
            text(dc,25,383,501,25,hint,NOTE,c.ink);
            text(dc,25,407,501,22,way==3?L"切回 MCP 前，请从悬浮窗的「最近任务」退出程序。":
                L"三个客户端共用此选择。客户端已打开时，点「仅应用选择」。",CAPTION,c.muted);
        }
    }else{
        text(dc,77,15,310,29,L"API 设置",TITLE,c.ink);
        text(dc,77,41,425,22,L"密钥通过 Windows 当前账户加密保存在本机",CAPTION,c.muted);
        models::header(dc);
        if(models::expanded){models::panel(dc);return;}
        text(dc,25,216,246,23,L"接口地址  /  Base URL",BOLD,c.ink);
        text(dc,264,217,257,22,atOfficial?L"官方接口":L"自定义地址需单独设置密钥",CAPTION,atOfficial?c.good:c.warning,DT_RIGHT);
        text(dc,25,293,190,23,L"API 密钥",BOLD,c.ink);
        text(dc,200,293,321,23,hasEditKey?L"已加密保存，留空保留原密钥":L"当前地址还没有密钥",NOTE,hasEditKey?c.good:c.warning,DT_RIGHT);
        for(int j=atOfficial?1:0;j<3;j++){
            bool focus=GetFocus()==item(MODEL+j);
            rounded(dc,26.f,167.f+77*j,496.f,39.f,8,c.card,focus?c.blue:c.line,focus?1.5f:1.0f);
        }
        text(dc,26,369,497,23,status.empty()?(atOfficial?models::hint():L"密钥仅用于此自定义接口，模型列表不会自动查询。"):status,NOTE,
             status.empty()?(atOfficial&&!models::error.empty()?c.warning:c.muted):(warn?c.warning:c.good));
        text(dc,156,397,364,30,L"恢复官方地址和推荐模型，保留已存的官方密钥",CAPTION,c.muted,DT_RIGHT);
    }
}
static void repaint(HDC target){
    RECT r{};GetClientRect(frame,&r);
    const int w=r.right,h=r.bottom;if(w<=0||h<=0)return;
    HDC dc=CreateCompatibleDC(target);HBITMAP bmp=CreateCompatibleBitmap(target,w,h);auto old=SelectObject(dc,bmp);
    render(dc);BitBlt(target,0,0,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
