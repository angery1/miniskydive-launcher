#pragma once
#include "version.h"
#include "cJSON.h"
#include <cwctype>

namespace updates {
enum class Task { Idle, Check, Version, Cli, Install, Preview, Pinned, Rollback };
static Task task=Task::Idle;
static bool daily=true,preview=false,committing=false,closeSoon=false,versionTried=false;
static bool needsRestart=false,reopen=false,interrupted=false,backup=false;
static wstring notice,checked,release,head,pin,active,desktopVer,pendingVer,codexVer,cliVer;
static bool warning=false;
static const wstring current=wide(MS_VERSION);
static constexpr UINT dailyTimer=89,jobTimer=90,commitMessage=WM_APP+61;
static wstring path(const wchar_t *name){return root+L"\\"+name;}
static wstring today(){
    SYSTEMTIME t;GetLocalTime(&t);
    wchar_t b[24];swprintf(b,24,L"%04u-%02u-%02u",t.wYear,t.wMonth,t.wDay);return b;
}
static bool isCommit(const wstring& s){
    return s.size()==40 && s.find_first_not_of(L"0123456789abcdef")==wstring::npos;
}
static unsigned long long number(const wstring &v){
    if(v.empty()||v.size()>19||v.find_first_not_of(L"0123456789.")!=wstring::npos)return 0;
    unsigned long long n=0,part=0;int dots=0,digits=0;
    for(wchar_t c:v+L"."){
        if(c==L'.'){
            if(!digits||++dots>4)return 0;
            n=n*10000+part;part=0;digits=0;
        }else{
            if(++digits>4)return 0;
            part=part*10+c-L'0';
        }
    }
    if(dots<3)return 0;
    return dots==3?n*10000:n;
}
static bool validRelease(const wstring &s){
    return number(s)>0 && std::count(s.begin(),s.end(),L'.')==2;
}
static bool newer(){return number(release)>number(current);}
static bool customCore(){return !pin.empty()&&!active.empty()&&active!=pin;}
static bool canTrial(){return preview&&!head.empty()&&!active.empty()&&active!=head;}
static bool important(){
    return interrupted||newer()||canTrial()||(!pendingVer.empty()&&!desktopVer.empty());
}
static wstring field(cJSON *json,const char *name){
    auto *v=cJSON_GetObjectItemCaseSensitive(json,name);
    return cJSON_IsString(v)&&v->valuestring?wide(v->valuestring):L"";
}
static cJSON* object(const wchar_t *name){
    string data;
    return readAll(path(name),data)?cJSON_Parse(data.c_str()):nullptr;
}
static wstring fileVersion(const wstring &exe){
    DWORD unused=0;
    if(exe.empty()||!exists(exe))return L"";
    DWORD n=GetFileVersionInfoSizeW(exe.c_str(),&unused);
    if(!n||n>2048*1024)return L"";
    vector<BYTE> buf(n);
    VS_FIXEDFILEINFO *info=nullptr;UINT len=0;
    if(!GetFileVersionInfoW(exe.c_str(),0,n,buf.data())||
       !VerQueryValueW(buf.data(),L"\\",reinterpret_cast<LPVOID*>(&info),&len)||
       !info||len<sizeof(*info))return L"";
    wstring result=std::to_wstring(HIWORD(info->dwFileVersionMS))+L"."+
        std::to_wstring(LOWORD(info->dwFileVersionMS))+L"."+std::to_wstring(HIWORD(info->dwFileVersionLS));
    return number(result)?result:L"";
}
static wstring packageVersion(){
    using Lookup=LONG(WINAPI*)(PCWSTR,UINT32*,PWSTR*,UINT32*,PWSTR);
    auto fn=reinterpret_cast<Lookup>((void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetPackagesByPackageFamily"));
    UINT32 count=0,length=0;
    if(!fn||fn(family,&count,nullptr,&length,nullptr)!=ERROR_INSUFFICIENT_BUFFER||
       !count||count>64||!length||length>32768)return L"";
    vector<wchar_t*> names(count);
    vector<wchar_t> buf(length);
    if(fn(family,&count,names.data(),&length,buf.data())!=ERROR_SUCCESS)return L"";
    wstring best;
    for(UINT32 i=0;i<count;i++){
        wstring id=names[i];size_t a=id.find(L'_');if(a==wstring::npos)continue;
        wstring v=id.substr(a+1,id.find(L'_',a+1)-a-1);
        if(v.size()<28 && v.find_first_not_of(L"0123456789.")==wstring::npos && !v.empty())best=v;
    }
    return best;
}
static void clients(){
    desktopVer=fileVersion(executable(1));
    pendingVer=fileVersion(envPath(L"LOCALAPPDATA")+L"\\antigravity-updater\\pending\\Antigravity-x64.exe");
    if(number(pendingVer)<=number(desktopVer)||desktopVer.empty())pendingVer.clear();
    codexVer=packageVersion();
    for(int j=0;j<4;j++)present[j]=available(j);
}
static void load(){
    auto *c=object(L"state\\update-check.json");
    checked=field(c,"date");release=field(c,"release");head=field(c,"main");
    cJSON_Delete(c);
    if(checked.size()!=10||checked.find_first_not_of(L"0123456789-")!=wstring::npos)checked.clear();
    if(!validRelease(release))release.clear();
    if(!isCommit(head))head.clear();
    c=object(L"upstream.lock.json");pin=field(c,"commit");cJSON_Delete(c);
    if(!isCommit(pin))pin.clear();
    string buf;
    active=readAll(path(L"core\\revision.txt"),buf)?wide(trim(buf)):pin;
    if(!isCommit(active))active.clear();
    if(readAll(path(L"state\\update-options.txt"),buf)){
        daily=buf.find("daily=0")==string::npos;
        preview=buf.find("preview=1")!=string::npos;
    }
    backup=exists(path(L"backups\\updates\\previous.zip"));
    interrupted=exists(path(L"backups\\updates\\interrupted.zip"));
}
static bool saveOptions(bool automatic,bool experimental){
    CreateDirectoryW(path(L"state").c_str(),nullptr);
    string txt=string("daily=")+(automatic?"1":"0")+"\npreview="+(experimental?"1":"0")+"\n";
    if(!putAtomic(path(L"state\\update-options.txt"),txt))return false;
    daily=automatic;preview=experimental;return true;
}
static bool busy(){return task!=Task::Idle;}
static bool updating(){return task==Task::Install||task==Task::Preview||task==Task::Pinned||task==Task::Rollback;}
static wstring shortId(const wstring& s){return s.empty()?L"未知":s.substr(0,7);}
static bool availableAction(int id){
    if(id==UP_BACK)return !committing;
    if(id==UP_DAILY||id==UP_CHANNEL)return !updating()&&!needsRestart;
    if(busy()||needsRestart)return false;
    switch(id){
        case UP_RELEASE:return newer()&&!interrupted;
        case UP_CORE:return (canTrial()||customCore())&&!interrupted;
        case UP_CLI:return present[2];
        case UP_UNDO:return backup||interrupted;
        case UP_ALL:return (newer()||present[2])&&!interrupted;
        default:return true;
    }
}
static wstring caption(int id){
    switch(id){
        case UP_BACK:return L"返回";
        case UP_DAILY:return daily?L"每天首次打开时检查":L"仅手动检查";
        case UP_CHANNEL:return preview?L"尝鲜模式":L"稳定模式";
        case UP_RELEASE:return newer()?L"安装新版":L"稳定版";
        case UP_CORE:return canTrial()?L"试用新核心":customCore()?L"恢复稳定版":preview?L"上游版本":L"随稳定版";
        case UP_CLI:return present[2]?L"官方更新":L"未安装";
        case UP_ANTI:return !present[1]?L"下载":pendingVer.empty()?L"打开应用":L"去安装";
        case UP_STORE:return L"打开商店";
        case UP_UNDO:return interrupted?L"中断恢复":L"回退版本";
        case UP_CHECK:return task==Task::Check?L"正在检查…":L"检查更新";
        case UP_ALL:return L"更新全部";
        default:return L"";
    }
}
} // namespace updates
