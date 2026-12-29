#pragma once
#include <shobjidl.h>
static wstring envPath(const wchar_t *name){
    wchar_t value[2048];DWORD n=GetEnvironmentVariableW(name,value,2048);
    return n && n<2048?value:L"";
}
static const wchar_t* family=L"OpenAI.Codex_2p2nqsd0c76g0";
static const wchar_t* appID=L"OpenAI.Codex_2p2nqsd0c76g0!App";
// Search only absolute installation paths. Avoid working-directory DLL/EXE lookups
// and the similarly named legacy IDE, which does not share the Desktop MCP entry.
static wstring findClientExe(int m){
    const auto local=envPath(L"LOCALAPPDATA"),home=envPath(L"USERPROFILE");
    vector<wstring> paths;
    auto add=[&](const wstring& base,const wchar_t *suffix){
        if(base.size()>2 && base[1]==L':' && base[2]==L'\\')paths.push_back(base+suffix);
    };
    if(m==2){
        add(local,L"\\agy\\bin\\agy.exe");
        add(home,L"\\.gemini\\bin\\agy.exe");
        add(home,L"\\.local\\bin\\agy.exe");
        add(envPath(L"ProgramFiles"),L"\\agy\\bin\\agy.exe");
    }else{
        add(local,L"\\Programs\\antigravity\\Antigravity.exe");
        add(envPath(L"ProgramFiles"),L"\\Antigravity\\Antigravity.exe");
        for(HKEY base:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
            wchar_t path[2048]{};DWORD sz=sizeof(path);
            if(RegGetValueW(base,L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\Antigravity.exe",
                nullptr,RRF_RT_REG_SZ,nullptr,path,&sz)==ERROR_SUCCESS){
                wstring s(path);
                if(s.size()>2 && s.front()==L'"' && s.back()==L'"')s=s.substr(1,s.size()-2);
                size_t cut=s.rfind(L'\\');
                if(cut!=wstring::npos && !_wcsicmp(s.substr(cut+1).c_str(),L"Antigravity.exe") &&
                   exists(s.substr(0,cut)+L"\\resources\\app-update.yml"))add(s.substr(0,cut),L"\\Antigravity.exe");
            }
        }
    }
    for(auto &path:paths)if(exists(path))return path;
    return L"";
}
static wstring executable(int m){
    switch(m){
        case 0:return envPath(L"LOCALAPPDATA")+L"\\Microsoft\\WindowsApps\\chatgpt-desktop.exe";
        case 1:case 2:return findClientExe(m);
        default:return root+L"\\app\\.venv\\Scripts\\pythonw.exe";
    }
}
static bool available(int m){
    if(m==0){
        UINT32 len=0,count=0;
        using Lookup=LONG(WINAPI*)(PCWSTR,UINT32*,PWSTR*,UINT32*,PWSTR);
        auto get=reinterpret_cast<Lookup>((void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetPackagesByPackageFamily"));
        if(get && get(family,&count,nullptr,&len,nullptr)==ERROR_INSUFFICIENT_BUFFER && count)return true;
    }
    return exists(executable(m));
}
static bool unlocked(){
    const wstring p=root+L"\\runtime\\desktop.lock";
    HANDLE h=CreateFileW(p.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                      nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    OVERLAPPED op{};
    bool ok=LockFileEx(h,LOCKFILE_FAIL_IMMEDIATELY|LOCKFILE_EXCLUSIVE_LOCK,0,1,0,&op);
    if(ok)UnlockFileEx(h,0,1,0,&op);
    CloseHandle(h);return ok;
}
struct Search {int mode; wstring wanted; HWND result;};
static BOOL CALLBACK findClient(HWND h,LPARAM value){
    auto &s=*(Search*)value;
    if(!IsWindowVisible(h)||GetWindow(h,GW_OWNER)||!GetWindowTextLengthW(h))return TRUE;
    wchar_t cls[96]{};
    if(!GetClassNameW(h,cls,96)||wcsncmp(cls,L"Chrome_WidgetWin_",17)!=0)return TRUE;
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!p)return TRUE;
    bool match=false;
    if(s.mode==0){
        using Lookup=LONG(WINAPI*)(HANDLE,UINT32*,PWSTR);
        auto get=reinterpret_cast<Lookup>((void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetPackageFamilyName"));
        wchar_t buf[256]; UINT32 size=256;
        match=get && get(p,&size,buf)==ERROR_SUCCESS && !wcscmp(buf,family);
    }else{
        wchar_t buf[2048]; DWORD size=2048;
        match=QueryFullProcessImageNameW(p,0,buf,&size)&&!_wcsicmp(buf,s.wanted.c_str());
    }
    CloseHandle(p);
    if(match){s.result=h;return FALSE;}
    return TRUE;
}
static bool activateCodex(){
    const CLSID cls={0x45ba127d,0x10a8,0x46ea,{0x8a,0xb7,0x56,0xea,0x90,0x78,0x94,0x3c}};
    const IID iid={0x2e941141,0x7f97,0x4756,{0xba,0x1d,0x9d,0xec,0xde,0x89,0x4a,0x3d}};
    auto init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    IApplicationActivationManager *mgr=nullptr;
    HRESULT hr=CoCreateInstance(cls,nullptr,CLSCTX_LOCAL_SERVER,iid,(void**)&mgr);
    if(SUCCEEDED(hr)){
        CoAllowSetForegroundWindow(mgr,nullptr);
        DWORD pid=0;hr=mgr->ActivateApplication(appID,nullptr,AO_NONE,&pid);mgr->Release();
    }
    if(SUCCEEDED(init))CoUninitialize();
    if(SUCCEEDED(hr))return true;
    wstring app=wstring(L"shell:AppsFolder\\")+appID;
    return (INT_PTR)ShellExecuteW(nullptr,L"open",app.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32;
}
static bool launchTarget(int m,int provider){
    const wstring file=executable(m);
    if(m<2){
        Search s{m,file,nullptr};EnumWindows(findClient,(LPARAM)&s);
        if(s.result){
            if(IsIconic(s.result))ShowWindowAsync(s.result,SW_RESTORE);
            if(SetForegroundWindow(s.result)||GetForegroundWindow()==s.result)return true;
        }
        if(m==0&&activateCodex())return true;
    }
    if(file.empty() || !exists(file))return false;
    wstring cwd=root+L"\\workspace",cmd=L"\""+file+L"\"";
    DWORD flags=0;
    if(m==2)flags=CREATE_NEW_CONSOLE;
    if(m==3){
        cwd=root+L"\\runtime";
        flags=CREATE_NO_WINDOW;
        cmd+=L" -I -B \""+root+L"\\bin\\mini_desktop.py\" "+wide(profiles[provider]);
    }
    STARTUPINFOW si{};si.cb=sizeof(si);
    PROCESS_INFORMATION pi{};
    if(!CreateProcessW(file.c_str(),&cmd[0],nullptr,nullptr,FALSE,flags,nullptr,cwd.c_str(),&si,&pi))return false;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    return true;
}
