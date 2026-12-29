// STDiO transport only. The UI and heavyweight Python runtime never live here.
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0602
#include <windows.h>
#include <tlhelp32.h>
#include <process.h>
#include <string>
#include <cstring>
#include <cstdio>
#include "cJSON.h"
#include "tool.h"
using std::string;
using std::wstring;
static HANDLE outPipe, input, finished;
static CRITICAL_SECTION outputLock, jobLock;
static wstring base, client;
static string client8;
static const size_t LIMIT = 512*1024;
struct Run {
    HANDLE rx=NULL, tx=NULL, proc=NULL, job=NULL;
    string id;
};
static Run* current=nullptr;
static void closeh(HANDLE &h) { if(h && h!=INVALID_HANDLE_VALUE)CloseHandle(h); h=NULL; }
static bool writeall(HANDLE h, const string& s) {
    size_t pos=0;
    while(pos<s.size()) {
        DWORD n=0;
        if(!WriteFile(h,s.data()+pos,(DWORD)(s.size()-pos),&n,NULL) || n==0)return false;
        pos+=n;
    }
    return true;
}
static void sendline(const string& s){
    EnterCriticalSection(&outputLock);
    bool ok=writeall(outPipe,s+"\n");
    LeaveCriticalSection(&outputLock);
    if(!ok)ExitProcess(0); // job object closes with our handles
}
static void emit(const string& id,const string& json){
    sendline("{\"jsonrpc\":\"2.0\",\"id\":"+id+",\"result\":"+json+"}");
}
static void failed(const string& id,int code,const string& msg){
    char n[24];std::snprintf(n,sizeof(n),"%d",code);
    sendline("{\"jsonrpc\":\"2.0\",\"id\":"+id+",\"error\":{\"code\":"+n+",\"message\":\""+msg+"\"}}");
}
static string encoded(cJSON* x){
    char *p=cJSON_PrintUnformatted(x); string t=p?p:"null";cJSON_free(p);return t;
}
static cJSON* at(cJSON* x,const char* key){return cJSON_GetObjectItemCaseSensitive(x,key);}
static string str(cJSON* x){return cJSON_IsString(x)?x->valuestring:"";}
static bool isApp(){
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(s==INVALID_HANDLE_VALUE)return false;
    DWORD pid=GetCurrentProcessId();bool app=false;
    for(int k=0;k<6 && pid;++k){
        PROCESSENTRY32W e{};e.dwSize=sizeof(e);DWORD next=0;
        if(Process32FirstW(s,&e))do{
            if(e.th32ProcessID!=pid)continue;
            if(!_wcsicmp(e.szExeFile,L"agy.exe")){CloseHandle(s);return false;}
            if(!_wcsicmp(e.szExeFile,L"Antigravity.exe")){CloseHandle(s);return true;}
            if(!_wcsicmp(e.szExeFile,L"language_server.exe"))app=true;
            next=e.th32ParentProcessID;break;
        }while(Process32NextW(s,&e));
        pid=next;
    }
    CloseHandle(s);return app;
}
static void receipt(const char* method){
    // Never record arguments, window content or keys.
    HANDLE h=CreateFileW((base+L"\\logs\\usage.jsonl").c_str(),FILE_APPEND_DATA,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return;
    SYSTEMTIME t{};GetSystemTime(&t);char msg[320];
    std::snprintf(msg,sizeof(msg),"{\"time\":\"%04u-%02u-%02uT%02u:%02u:%02uZ\",\"kind\":\"%s\",\"transport\":\"stdio\",\"client\":\"%s\",\"status\":\"ready\",\"bridge\":\"native\"}\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,method,client8.c_str());
    writeall(h,msg);CloseHandle(h);
}
static void stopInput(Run *r){
    EnterCriticalSection(&jobLock);closeh(r->tx);LeaveCriticalSection(&jobLock);
}
static void destroyRun(Run *r){
    closeh(r->job);closeh(r->proc);closeh(r->rx);closeh(r->tx);
    delete r;
}
static unsigned __stdcall receive(void *v) {
    Run *r=(Run*)v;
    char buf[4096];DWORD n;string s;
    while(ReadFile(r->rx,buf,sizeof(buf),&n,NULL) && n){
        s.append(buf,n);
        if(s.find('\n')!=string::npos || s.size()>LIMIT)break;
    }
    stopInput(r);
    if(WaitForSingleObject(r->proc,2300)==WAIT_TIMEOUT){
        TerminateJobObject(r->job,12);WaitForSingleObject(r->proc,500);
    }
    const auto eol=s.find('\n');
    if(eol!=string::npos)s.resize(eol);else s.clear();
    // A valid worker emits a single JSON-RPC line, with redirected diagnostic streams.
    const string id=r->id;
    EnterCriticalSection(&jobLock);
    current=nullptr;
    destroyRun(r);
    LeaveCriticalSection(&jobLock);
    if(s.empty() || s[0]!='{')failed(id,-32603,"MiniSkydive worker unavailable. Check API settings and the local installation.");
    else sendline(s);
    EnterCriticalSection(&jobLock);
    if(!current)SetEvent(finished);
    LeaveCriticalSection(&jobLock);
    return 0;
}
static bool launch(Run* r,const string& src) {
    SECURITY_ATTRIBUTES sa{sizeof(sa),NULL,TRUE};
    HANDLE sin=NULL,sout=NULL,err=NULL; PROCESS_INFORMATION pi{};
    STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    const wstring python=base+L"\\app\\.venv\\Scripts\\python.exe";
    wstring cmd=L"\""+python+L"\" -I -B \""+base+L"\\bin\\mini_mcp.py\" "+client;
    bool ok=false;
    do{
        if(!CreatePipe(&sin,&r->tx,&sa,0) || !CreatePipe(&r->rx,&sout,&sa,0))break;
        if(!SetHandleInformation(r->tx,HANDLE_FLAG_INHERIT,0) || !SetHandleInformation(r->rx,HANDLE_FLAG_INHERIT,0))break;
        err=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
        if(err==INVALID_HANDLE_VALUE)break;
        si.hStdInput=sin;si.hStdOutput=sout;si.hStdError=err;
        r->job=CreateJobObjectW(NULL,NULL);
        if(!r->job||!SetInformationJobObject(r->job,JobObjectExtendedLimitInformation,&li,sizeof(li)))break;
        if(!CreateProcessW(python.c_str(),&cmd[0],NULL,NULL,TRUE,CREATE_SUSPENDED|CREATE_NO_WINDOW,NULL,
                           (base+L"\\runtime").c_str(),&si,&pi))break;
        r->proc=pi.hProcess;
        if(!AssignProcessToJobObject(r->job,r->proc)||ResumeThread(pi.hThread)==(DWORD)-1){
            TerminateProcess(pi.hProcess,8);break;
        }
        closeh(sin);closeh(sout);
        if(!writeall(r->tx,src+"\n"))break;
        HANDLE thread=(HANDLE)_beginthreadex(NULL,0,receive,r,0,NULL);
        if(!thread)break;
        CloseHandle(thread);ok=true;
    }while(false);
    closeh(pi.hThread);closeh(err);closeh(sin);closeh(sout);
    return ok;
}
static void dispatch(cJSON *req,const string& raw){
    auto mid=at(req,"id"),params=at(req,"params");
    const string method=str(at(req,"method"));
    if(method=="notifications/cancelled"){
        auto cid=at(params,"requestId");
        if(cid){
            EnterCriticalSection(&jobLock);
            if(current && current->tx && encoded(cid)==current->id)
                writeall(current->tx,"{\"jsonrpc\":\"2.0\",\"method\":\"notifications/cancelled\",\"params\":{\"requestId\":"+current->id+"}}\n");
            LeaveCriticalSection(&jobLock);
        }
        return;
    }
    if(!mid||cJSON_IsNull(mid))return;
    if(!cJSON_IsString(mid)&&!cJSON_IsNumber(mid)){failed("null",-32600,"Invalid ID");return;}
    const string id=encoded(mid);
    if(method=="initialize"){
        cJSON *ver=at(params,"protocolVersion");
        const string proto=cJSON_IsString(ver)&&str(ver).size()<48?encoded(ver):"\"2024-11-05\"";
        emit(id,"{\"protocolVersion\":"+proto+",\"capabilities\":{\"tools\":{\"listChanged\":false}},\"serverInfo\":{\"name\":\"skydive-computer-use\",\"version\":\"1.1.0\"}}");
        receipt("initialize");
    }else if(method=="tools/list"){emit(id,MS_SCHEMA);receipt("tools/list");}
    else if(method=="ping"||method=="shutdown")emit(id,"{}");
    else if(method=="resources/list")emit(id,"{\"resources\":[]}");
    else if(method=="resources/templates/list")emit(id,"{\"resourceTemplates\":[]}");
    else if(method=="prompts/list")emit(id,"{\"prompts\":[]}");
    else if(method=="tools/call"){
        if(str(at(params,"name"))!="computer_delegate"){failed(id,-32602,"Unknown tool");return;}
        EnterCriticalSection(&jobLock);
        if(current){
            LeaveCriticalSection(&jobLock);
            emit(id,R"json({"content":[{"type":"text","text":"{\"status\":\"busy\",\"reason\":\"desktop_busy\"}"}],"isError":true})json");
            return;
        }
        current=new Run;current->id=id;ResetEvent(finished);
        const bool ok=launch(current,raw);
        if(!ok){destroyRun(current);current=nullptr;SetEvent(finished);}
        LeaveCriticalSection(&jobLock);
        if(!ok)failed(id,-32603,"MiniSkydive could not start its worker.");
    }else failed(id,-32601,"Method not found");
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR args,int){
    input=GetStdHandle(STD_INPUT_HANDLE);outPipe=GetStdHandle(STD_OUTPUT_HANDLE);
    if(!input||!outPipe||GetFileType(input)!=FILE_TYPE_PIPE)return 2;
    SetHandleInformation(input,HANDLE_FLAG_INHERIT,0);
    SetHandleInformation(outPipe,HANDLE_FLAG_INHERIT,0);
    auto stderrh=GetStdHandle(STD_ERROR_HANDLE);
    if(stderrh)SetHandleInformation(stderrh,HANDLE_FLAG_INHERIT,0);
    wchar_t path[2048];DWORD n=GetModuleFileNameW(NULL,path,2048);
    if(!n||n>=2048)return 3;
    base=path;base.resize(base.rfind(L'\\'));base.resize(base.rfind(L'\\'));
    client=args?args:L"";
    while(!client.empty() && (client[0]==' '||client[0]=='"'))client.erase(0,1);
    while(!client.empty() && (client.back()==' '||client.back()=='"'))client.pop_back();
    if(client.empty())client=L"check";
    if(client!=L"codex" && client!=L"antigravity" && client!=L"antigravity-app" && client!=L"check")return 4;
    if(client==L"antigravity" && isApp())client=L"antigravity-app";
    client8.assign(client.begin(),client.end());
    InitializeCriticalSection(&outputLock);InitializeCriticalSection(&jobLock);
    finished=CreateEventW(NULL,TRUE,TRUE,NULL);
    string line;char buffer[8192];bool excess=false;
    while(ReadFile(input,buffer,sizeof(buffer),&n,NULL) && n){
        for(DWORD i=0;i<n;i++){
            if(buffer[i]!='\n'){
                if(line.size()>=LIMIT)excess=true;
                if(!excess)line+=buffer[i];
                continue;
            }
            if(excess)failed("null",-32600,"Message too large");
            else if(!line.empty()){
                cJSON *req=line.find('\0')==string::npos?cJSON_ParseWithOpts(line.c_str(),NULL,1):NULL;
                if(!req)failed("null",-32700,"Parse error");
                else if(!cJSON_IsObject(req))failed("null",-32600,"Invalid request");
                else dispatch(req,line);
                cJSON_Delete(req);
            }
            if(line.size()>4096)string().swap(line);else line.clear();
            excess=false;
        }
    }
    EnterCriticalSection(&jobLock);
    if(current)closeh(current->tx);
    LeaveCriticalSection(&jobLock);
    WaitForSingleObject(finished,1800);
    // OS closes the job even on forced host shutdown, so a worker cannot outlive it.
    return 0;
}
