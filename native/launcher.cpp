#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define NOMINMAX
#define _WIN32_WINNT 0x0a00
#define WINVER 0x0a00
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <dwmapi.h>
#include "config.hpp"
#include "clients.hpp"
#include "view.hpp"

static const wchar_t* className=L"MiniSkydive.Native.Launcher";
static bool changing=false,dirty=false;
static constexpr DWORD flags=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
static void invalidate(){InvalidateRect(frame,nullptr,FALSE);}
static void message(const wstring& s,bool error=false){warn=error;status=s;invalidate();}
static void updateMain(){
    for(int j=0;j<2;j++)hasKey[j]=saved(j,prefs.url[j]);
    for(int j=0;j<4;j++)present[j]=available(j);
    SetWindowTextW(item(START),primaryLabel().c_str());
    invalidate();
}
static void putText(int id,const wstring &s){SetWindowTextW(item(id),s.c_str());}
static string getText(int id){
    wchar_t buf[1024]{};
    int n=GetWindowTextW(item(id),buf,1024);
    if(n<1)return "";
    int a=0;while(a<n && iswspace(buf[a]))++a;
    while(n>a && iswspace(buf[n-1]))--n;
    int length=WideCharToMultiByte(CP_UTF8,0,buf+a,n-a,nullptr,0,nullptr,nullptr);
    string result(length,0);
    if(length)WideCharToMultiByte(CP_UTF8,0,buf+a,n-a,&result[0],length,nullptr,nullptr);
    SecureZeroMemory(buf,sizeof(buf));return result;
}
static string getBase(){
    string u=getText(URL);
    while(!u.empty()&&u.back()=='/')u.pop_back();
    return u;
}
static void editState(){
    auto u=getBase();
    atOfficial=isOfficial(editProvider,u);
    hasEditKey=validURL(editProvider,u)&&saved(editProvider,u);
    invalidate();
}
static void wipe(){
    putText(SECRET,L"");SendMessageW(item(SECRET),EM_EMPTYUNDOBUFFER,0,0);
}
#include "models.hpp"
static void resetFields(bool factory){
    changing=true;
    putText(MODEL,wide(factory?factoryModel[editProvider]:prefs.model[editProvider]));
    putText(URL,wide(factory?factoryURL[editProvider]:prefs.url[editProvider]));
    wipe();
    changing=false;dirty=factory;editState();models::reset();
    message(factory?L"已填入官方配置，点击「保存并返回」生效。":L"");
    for(int j=APIDS;j<=APIGPT;j++)InvalidateRect(item(j),NULL,FALSE);
}
static void showPage(bool settings,bool updatesPage=false){
    changing=true;editing=settings;center=updatesPage;status.clear();warn=false;hovered=0;
    if(settings){
        editProvider=provider;resetFields(false);
    }else{
        wipe();dirty=false;updateMain();
    }
    for(int j=API;j<=UP_ALL;j++){
        HWND child=item(j);
        bool visible=center?j>=UP_BACK:editing?(j>=APIDS&&j<=SAVE):j<APIDS;
        if(j==MODEL&&atOfficial)visible=false;
        if(child)ShowWindow(child,visible?SW_SHOWNA:SW_HIDE);
    }
    if(!settings)models::reset();
    changing=false;
    InvalidateRect(frame,nullptr,FALSE);
    if(IsWindowVisible(frame))SetFocus(item(center?UP_BACK:settings?(atOfficial?PICK_MODEL:MODEL):START));
}
#include "updates.hpp"
static void applyAPI(){
    const int i=editProvider;auto model=getText(MODEL);auto url=getBase();
    if(atOfficial&&models::rejected){
        message(L"官方接口拒绝了新密钥，请更正后刷新。原密钥未变。",true);SetFocus(item(SECRET));return;
    }
    if(atOfficial&&models::loading&&GetWindowTextLengthW(item(SECRET))){
        status.clear();invalidate();return;
    }
    if(!validModel(model)){message(L"请选择有效的模型，或恢复官方配置。",true);SetFocus(item(atOfficial?PICK_MODEL:MODEL));return;}
    if(atOfficial&&models::selectedRow()&&models::selectedRow()->blocked()){
        message(L"此模型不支持桌面看图，请选择其他模型。",true);return;
    }
    if(!validURL(i,url)){message(L"请填写 HTTPS 基础地址，不含密钥、参数或 /chat/completions。",true);SetFocus(item(URL));return;}
    if(!unlocked()){message(L"请先结束进行中的任务或退出独立悬浮窗，再保存 API 设置。",true);return;}
    bool custom=!isOfficial(i,url);string key=getText(SECRET),enc;
    if(!key.empty()){
        if(!validKey(i,custom,key)){
            eraseSecret(key);message(L"密钥格式和所选接口不匹配，请核对服务和密钥。",true);SetFocus(item(SECRET));return;
        }
        if(reusedKey(i,url,key)){
            eraseSecret(key);message(L"请使用此接口专属的密钥，不能跨服务使用同一把密钥。",true);return;
        }
        bool made=makeEncrypted(i,url,key,enc);eraseSecret(key);
        if(!made){message(L"Windows 加密失败，未更改设置。",true);return;}
    }else if(!saved(i,url)){
        message(L"该接口尚未配置密钥，请在密钥框中填写。",true);SetFocus(item(SECRET));return;
    }
    if(custom && (url!=prefs.url[i]||!enc.empty())){
        auto notice=wstring(L"后续任务会将桌面截图和指令发送至以下自定义接口。\n\n")+wide(url)+
            L"\n\n请确认你信任此地址，并使用专用的密钥。保存后会更新此服务的自定义配置，官方密钥仍单独保留。\n\n确定保存吗？";
        if(MessageBoxW(frame,notice.c_str(),L"确认自定义接口",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
    }
    Profile next=prefs;next.model[i]=model;next.url[i]=url;
    if(!next.commit(i,enc)){message(L"保存失败，文件可能已被修改。请重新打开启动器后再试。",true);return;}
    prefs=next;provider=i;showPage(false);
    message(wstring(names[i])+L" 的 API 配置已保存。点击「仅应用选择」或打开客户端即可切换。");
}
static void applySelection(bool start){
    if(updates::interrupted){updates::openCenter();return;}
    if(!hasKey[provider]){showPage(true);message(L"先填入该接口的 API 密钥并保存。",true);SetFocus(item(SECRET));return;}
    if(!unlocked()){message(L"桌面正在使用中。请先结束任务，或从悬浮窗的「最近任务」退出程序。",true);return;}
    if(start&&!available(way)){message(L"没有找到所选客户端，请检查安装路径。",true);return;}
    if(way<3&&!exists(root+L"\\bin\\MiniBridge.exe")){message(L"缺少 MiniBridge.exe，请检查安装目录。",true);return;}
    if(!exists(root+L"\\app\\.venv\\Scripts\\python.exe") || !exists(root+(way==3?L"\\bin\\mini_desktop.py":L"\\bin\\mini_mcp.py"))){
        message(L"未找到 MiniSkydive 运行环境，请检查安装目录。",true);return;
    }
    Profile next=prefs;next.provider=provider;next.mode=way;
    if(!next.commit()){message(L"设置文件已变更或无法写入，请重新打开启动器。",true);return;}
    prefs=next;
    if(start&&!launchTarget(way,provider)){message(L"选择已应用，但客户端未能打开，请检查应用安装。",true);return;}
    DestroyWindow(frame);
}
static void command(int id){
    if(center){updates::commandCenter(id);return;}
    if(!editing){
        if(id==UPDATES){updates::openCenter();return;}
        if(id==API){showPage(true);return;}
        if(id==APPLY||id==START){applySelection(id==START);return;}
        if(id==DS||id==GPT)provider=id-DS;
        else if(id>=CODEX&&id<=DESKTOP)way=id-CODEX;
        else return;
        for(int j=DS;j<=DESKTOP;j++)if(item(j))InvalidateRect(item(j),NULL,FALSE);
        SetWindowTextW(item(START),primaryLabel().c_str());InvalidateRect(item(START),NULL,FALSE);message(L"");
    }else{
        if(id==APIDS||id==APIGPT){
            if(editProvider==id-APIDS)return;
            if(dirty&&MessageBoxW(frame,L"切换会放弃此页尚未保存的修改。继续吗？",L"切换服务",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
            editProvider=id-APIDS;resetFields(false);
        }else if(id==PICK_MODEL)models::toggle();
        else if(id==MODEL_REFRESH)models::fetch();
        else if(id==MODEL_FILTER)models::filter();
        else if(id==CANCEL){if(models::expanded)models::collapse();else showPage(false);}
        else if(id==RESTORE)resetFields(true);
        else if(id==SAVE){if(models::expanded)models::select();else applyAPI();}
    }
}
struct Part{int id,x,y,w,h;const wchar_t* title;};
static Part parts[]={
    {UPDATES,297,21,108,38,L"更新中心"},
    {API,414,21,109,38,L"API 设置"},
    {DS,24,112,245,72,L"DeepSeek"},{GPT,279,112,245,72,L"GPT · OpenAI"},
    {CODEX,24,232,245,66,L"Codex"},{ANTIGRAVITY,279,232,245,66,L"Antigravity"},
    {AGY,24,307,245,66,L"Anti CLI · agy"},{DESKTOP,279,307,245,66,L"独立悬浮窗"},
    {APPLY,24,461,179,44,L"仅应用选择"},{START,215,461,309,44,L"打开"},
    {APIDS,24,79,245,45,L"DeepSeek API"},{APIGPT,279,79,245,45,L"OpenAI API"},
    {MODEL_FILTER,304,134,137,29,L"全部模型"},{MODEL_REFRESH,447,134,76,29,L"刷新"},
    {PICK_MODEL,25,166,498,41,L"选择模型"},
    {MODEL_SEARCH,40,217,466,22,L""},{MODEL_LIST,33,248,482,155,L""},
    {MODEL,38,176,471,23,L""},{URL,38,253,471,23,L""},{SECRET,38,330,471,23,L""},
    {RESTORE,23,395,129,32,L"恢复官方配置"},
    {CANCEL,24,461,179,44,L"取消"},{SAVE,215,461,309,44,L"保存并返回"},
    {UP_BACK,426,21,97,38,L"返回"},
    {UP_RELEASE,405,83,104,33,L"稳定版"},{UP_CORE,405,133,104,33,L"随稳定版"},
    {UP_CLI,405,183,104,33,L"官方更新"},{UP_ANTI,405,233,104,33,L"打开应用"},
    {UP_STORE,405,283,104,33,L"打开商店"},
    {UP_DAILY,24,337,245,38,L"每天首次打开时检查"},{UP_CHANNEL,279,337,245,38,L"稳定模式"},
    {UP_UNDO,24,461,136,44,L"回退版本"},{UP_CHECK,170,461,145,44,L"检查更新"},
    {UP_ALL,325,461,199,44,L"更新全部"}
};
static LRESULT CALLBACK childProc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    int id=GetDlgCtrlID(h);
    if(msg==WM_MOUSEMOVE&&hovered!=id){
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);hovered=id;InvalidateRect(h,NULL,FALSE);
    }
    if(msg==WM_MOUSELEAVE){
        if(hovered==id)hovered=0;
        InvalidateRect(h,NULL,FALSE);
    }
    if(msg==WM_SETCURSOR&&LOWORD(lp)==HTCLIENT){SetCursor(LoadCursor(nullptr,IDC_HAND));return TRUE;}
    return DefSubclassProc(h,msg,wp,lp);
}
static void layout(bool create){
    for(auto &p:parts){
        bool edit=(p.id>=MODEL&&p.id<=SECRET)||p.id==MODEL_SEARCH;
        bool list=p.id==MODEL_LIST;
        HWND child=item(p.id);
        if(create){
            DWORD style=WS_CHILD|WS_TABSTOP|(edit?ES_AUTOHSCROLL|ES_LEFT|(p.id==SECRET?ES_PASSWORD:0):BS_OWNERDRAW);
            if(list)style=WS_CHILD|WS_TABSTOP|WS_VSCROLL|LBS_NOTIFY|LBS_HASSTRINGS|LBS_OWNERDRAWFIXED|LBS_NOINTEGRALHEIGHT;
            child=CreateWindowExW(0,edit?L"EDIT":list?L"LISTBOX":L"BUTTON",p.title,style,0,0,0,0,frame,(HMENU)(INT_PTR)p.id,appInstance,nullptr);
            if(list)SetWindowSubclass(child,models::listProc,2,0);
            else if(p.id==MODEL_SEARCH){
                SendMessageW(child,EM_SETLIMITTEXT,120,0);
                SendMessageW(child,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索模型名称…");
            }else if(edit){
                SendMessageW(child,EM_SETLIMITTEXT,p.id==MODEL?120:p.id==URL?231:515,0);
                if(p.id==SECRET)SendMessageW(child,EM_SETPASSWORDCHAR,(WPARAM)0x25cf,0);
                const wchar_t *hints[]={L"模型 ID",L"https://…",L"只在新增或更换时输入密钥"};
                SendMessageW(child,EM_SETCUEBANNER,TRUE,(LPARAM)hints[p.id-MODEL]);
            }else SetWindowSubclass(child,childProc,1,0);
        }
        SendMessageW(child,WM_SETFONT,(WPARAM)fonts[edit&&p.id!=SECRET&&p.id!=MODEL_SEARCH?CODETEXT:REGULAR],FALSE);
        if(list)SendMessageW(child,LB_SETITEMHEIGHT,0,px(31));
        SetWindowPos(child,nullptr,px(p.x),px(p.y),px(p.w),px(p.h),SWP_NOZORDER|SWP_NOACTIVATE);
    }
}
static RECT geometry(UINT dpi,RECT work){
    RECT border{0,0,0,0};
    using Fn=BOOL(WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT);
    auto adjust=reinterpret_cast<Fn>((void*)GetProcAddress(GetModuleHandleW(L"user32.dll"),"AdjustWindowRectExForDpi"));
    if(adjust)adjust(&border,flags,FALSE,0,dpi);
    else AdjustWindowRectEx(&border,flags,FALSE,0);
    int bw=border.right-border.left,bh=border.bottom-border.top;
    int aw=work.right-work.left,ah=work.bottom-work.top;
    factor=std::min(dpi/96.f,std::min((aw-bw-12.f)/WIDTH,(ah-bh-12.f)/HEIGHT));
    int w=px(WIDTH)+bw,h=px(HEIGHT)+bh;
    int x=work.left+(aw-w)/2,y=work.top+(ah-h)/2;
    return RECT{x,y,x+w,y+h};
}
static LRESULT CALLBACK windowProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:
        frame=hwnd;theme();createFonts();layout(true);showPage(editing);
        updates::load();
        if(updates::daily&&updates::checked!=updates::today())SetTimer(hwnd,updates::dailyTimer,850,nullptr);
        return 0;
    case WM_TIMER:
        if(wp==models::timer){models::tick();return 0;}
        if(wp==updates::dailyTimer){
            KillTimer(hwnd,wp);
            if(updates::daily&&!updates::busy())updates::checkNow();
        }else if(wp==updates::jobTimer)updates::tick();
        return 0;
    case updates::commitMessage:
        if(!center||!updates::updating()||updates::committing)return 0;
        updates::committing=true;updates::started=GetTickCount64();
        updates::tell(L"正在验证新版本。如验证失败，将自动还原程序文件。");
        return 1;
    case WM_DPICHANGED:{
        RECT wanted=*(RECT*)lp;MONITORINFO mi{};mi.cbSize=sizeof(mi);
        GetMonitorInfoW(MonitorFromRect(&wanted,MONITOR_DEFAULTTONEAREST),&mi);
        auto r=geometry(LOWORD(wp),mi.rcWork);
        int w=r.right-r.left,h=r.bottom-r.top;
        auto x=std::max(mi.rcWork.left,std::min(wanted.left,mi.rcWork.right-w));
        auto y=std::max(mi.rcWork.top,std::min(wanted.top,mi.rcWork.bottom-h));
        SetWindowPos(hwnd,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
        createFonts();layout(false);RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);return 0;}
    case WM_SETTINGCHANGE:
        theme();RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);repaint(dc);EndPaint(hwnd,&ps);return 0;}
    case WM_PRINTCLIENT:repaint((HDC)wp);return 0;
    case WM_MEASUREITEM:
        if(lp&&wp==MODEL_LIST){((MEASUREITEMSTRUCT*)lp)->itemHeight=px(31);return TRUE;}
        break;
    case WM_DRAWITEM:
        if(lp&&wp==MODEL_LIST){models::row((DRAWITEMSTRUCT*)lp);return TRUE;}
        if(lp&&((DRAWITEMSTRUCT*)lp)->CtlType==ODT_BUTTON){button((DRAWITEMSTRUCT*)lp);return TRUE;}
        break;
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLOREDIT:
        SetBkColor((HDC)wp,colors.card);SetTextColor((HDC)wp,colors.ink);return (LRESULT)cardBrush;
    case WM_COMMAND:{
        int id=LOWORD(wp),code=HIWORD(wp);
        if(changing)return 0;
        if(id==MODEL_SEARCH){
            if(code==EN_CHANGE&&models::expanded){models::feedback.clear();models::populate();}
            return 0;
        }
        if(id==MODEL_LIST){
            if(code==LBN_SELCHANGE){models::feedback.clear();invalidate();}
            return 0;
        }
        if(id==MODEL||id==URL||id==SECRET){
            if(code==EN_CHANGE){
                dirty=true;status.clear();
                if(id==URL){
                    changing=true;wipe();changing=false;
                    editState();models::reset();
                }else if(id==SECRET&&atOfficial)models::credentialChanged();
                else invalidate();
            }
            if(code==EN_SETFOCUS||code==EN_KILLFOCUS)invalidate();
            return 0;
        }
        if(code==BN_CLICKED)command(id);
        return 0;}
    case WM_CLOSE:
        if(updates::committing){
            updates::closeSoon=true;
            updates::tell(L"正在完成文件写入和验证，结束后自动关闭。");
            return 0;
        }
        DestroyWindow(hwnd);return 0;
    case WM_DESTROY:changing=true;models::stop();updates::stopWorker();wipe();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR args,int show){
    appInstance=inst;
    wchar_t buf[2048];DWORD n=GetModuleFileNameW(nullptr,buf,2048);
    if(!n||n>=2048)return 2;
    root=buf;root.resize(root.rfind(L'\\'));
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\MiniSkydive.Launcher.v1");
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        HWND old=FindWindowW(className,nullptr);if(old){if(IsIconic(old))ShowWindowAsync(old,SW_RESTORE);SetForegroundWindow(old);}
        if(mutex)CloseHandle(mutex);
        return 0;
    }
    if(!prefs.load()){
        MessageBoxW(nullptr,L"无法读取安装目录中的 config\\profiles.toml，请检查模型名称和 API 地址。",L"MiniSkydive",MB_OK|MB_ICONERROR);
        return 2;
    }
    provider=prefs.provider;way=prefs.mode;
    editing=(args&&wcsstr(args,L"--settings"));
    INITCOMMONCONTROLSEX ctls{sizeof(ctls),ICC_STANDARD_CLASSES};InitCommonControlsEx(&ctls);
    Gdiplus::GdiplusStartupInput gi;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&gi,nullptr)!=Gdiplus::Ok)return 3;
    mark=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,128,128,0);
    WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.hInstance=inst;wc.lpfnWndProc=windowProc;wc.lpszClassName=className;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=mark;
    wc.hIconSm=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,20,20,0);
    if(!RegisterClassExW(&wc))return 3;
    RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    HDC screen=GetDC(nullptr);UINT dpi=GetDeviceCaps(screen,LOGPIXELSX);ReleaseDC(nullptr,screen);
    RECT r=geometry(dpi,area);
    HWND h=CreateWindowExW(0,className,L"MiniSkydive 启动器",flags,r.left,r.top,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);
    if(!h)return 4;
    if(args&&wcsstr(args,L"--updates"))updates::openCenter();
    ShowWindow(h,show);UpdateWindow(h);
    if(IsWindowVisible(h))SetFocus(item(center?UP_BACK:editing?(atOfficial?PICK_MODEL:MODEL):START));
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if(msg.message==WM_KEYDOWN){
            if(models::keyDown(GetDlgCtrlID(msg.hwnd),msg.wParam))continue;
            if(msg.wParam==VK_ESCAPE){
                if(editing)showPage(false);
                else if(center&&!updates::updating()&&updates::task!=updates::Task::Cli)command(UP_BACK);
                else SendMessageW(h,WM_CLOSE,0,0);
                continue;
            }
            if(msg.wParam==VK_RETURN){
                int id=GetDlgCtrlID(msg.hwnd);
                if(id<API||id>MODEL_REFRESH||(id>=MODEL&&id<=SECRET))id=center?UP_BACK:editing?SAVE:START;
                command(id);continue;
            }
            if(msg.wParam==VK_OEM_COMMA&&(GetKeyState(VK_CONTROL)&0x8000)&&!editing&&!center){showPage(true);continue;}
            if(msg.wParam==VK_TAB){
                HWND next=GetNextDlgTabItem(h,GetFocus(),(GetKeyState(VK_SHIFT)&0x8000)!=0);
                if(next)SetFocus(next);
                SendMessageW(h,WM_CHANGEUISTATE,MAKEWPARAM(UIS_CLEAR,UISF_HIDEFOCUS),0);continue;
            }
            if(msg.wParam=='A'&&(GetKeyState(VK_CONTROL)&0x8000)&&editing){SendMessageW(msg.hwnd,EM_SETSEL,0,-1);continue;}
        }
        if(models::expanded&&msg.message==WM_MOUSEWHEEL&&msg.hwnd!=item(MODEL_LIST)){
            SendMessageW(item(MODEL_LIST),msg.message,msg.wParam,msg.lParam);continue;
        }
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    for(HFONT f:fonts)if(f)DeleteObject(f);
    if(cardBrush)DeleteObject(cardBrush);
    if(mark)DestroyIcon(mark);
    if(wc.hIconSm)DestroyIcon(wc.hIconSm);
    Gdiplus::GdiplusShutdown(token);
    if(mutex)CloseHandle(mutex);
    if(updates::reopen){
        const auto app=root+L"\\MiniSkydive.exe";
        if((INT_PTR)ShellExecuteW(nullptr,L"open",app.c_str(),L"--updates",root.c_str(),SW_SHOWNORMAL)<=32)
            MessageBoxW(nullptr,L"更新已完成。请重新打开 MiniSkydive.exe。",L"MiniSkydive",MB_OK);
    }
    return 0;
}
