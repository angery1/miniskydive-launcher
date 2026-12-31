#pragma once
namespace models {
static constexpr UINT timer=91;
static HANDLE worker=nullptr,job=nullptr,output=nullptr;
static ULONGLONG started=0;
static string packet;
static int requested=-1;
static void closeHandle(HANDLE &h){
    if(h && h!=INVALID_HANDLE_VALUE)CloseHandle(h);
    h=nullptr;
}
static void stop(){
    KillTimer(frame,timer);
    closeHandle(job);closeHandle(worker);closeHandle(output);
    loading=false;requested=-1;packet.clear();
}
static void populate(){
    shown.clear();
    HWND list=item(MODEL_LIST);
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    SendMessageW(list,LB_RESETCONTENT,0,0);
    const auto lower=[](string s){for(auto &c:s)if(c>='A'&&c<='Z')c+=32;return s;};
    string term=lower(getText(MODEL_SEARCH));
    int pos=-1,first=-1;
    for(int i=0;i<(int)rows.size();i++){
        const auto &r=rows[i];
        if(!all&&!r.candidate())continue;
        if(!term.empty()&&lower(r.id).find(term)==string::npos)continue;
        int j=(int)shown.size();shown.push_back(i);
        SendMessageW(list,LB_ADDSTRING,0,(LPARAM)wide(r.id).c_str());
        if(!r.blocked()&&first<0)first=j;
        if(r.id==selectedID&&!r.blocked())pos=j;
    }
    SendMessageW(list,LB_SETCURSEL,pos>=0?pos:first,0);
    if(pos<=0)SendMessageW(list,LB_SETTOPINDEX,0,0);
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
    ShowWindow(list,expanded?SW_SHOWNA:SW_HIDE);
    InvalidateRect(list,nullptr,FALSE);invalidate();
}
static void redraw(){
    const bool pick=editing&&atOfficial;
    auto show=[](int id,bool v){ShowWindow(item(id),v?SW_SHOWNA:SW_HIDE);};
    show(PICK_MODEL,pick);show(MODEL_FILTER,pick&&!rows.empty()&&candidates()>0&&candidates()<(int)rows.size());
    show(MODEL_REFRESH,pick);show(MODEL,editing&&!pick);
    show(URL,editing&&!expanded);show(SECRET,editing&&!expanded);show(RESTORE,editing&&!expanded);
    show(MODEL_SEARCH,expanded);show(MODEL_LIST,expanded);
    putText(PICK_MODEL,wide(selectedID));
    putText(MODEL_REFRESH,loading?L"重试":L"刷新");
    putText(MODEL_FILTER,filterText());
    putText(SAVE,expanded?L"选用此模型":L"保存并返回");
    putText(CANCEL,expanded?L"收起列表":L"取消");
    for(int id:{PICK_MODEL,MODEL_REFRESH,MODEL_FILTER,SAVE,CANCEL})InvalidateRect(item(id),nullptr,FALSE);
    if(expanded)populate();
    invalidate();
}
static void clear(){
    stop();
    expanded=false;all=false;rejected=false;rows.clear();shown.clear();error.clear();feedback.clear();
    putText(MODEL_SEARCH,L"");
    SendMessageW(item(MODEL_LIST),LB_RESETCONTENT,0,0);
}
static void collapse(){
    expanded=false;feedback.clear();redraw();
    SetFocus(item(atOfficial?PICK_MODEL:MODEL));
}
static void fail(const wstring &msg){
    stop();error=msg;feedback.clear();redraw();
}
static wstring problem(const string& code){
    if(code=="auth")return L"密钥未通过验证，请检查所选服务并重新输入。";
    if(code=="permission")return L"密钥没有读取模型列表的权限，已保留当前选择。";
    if(code=="rate")return L"查询次数受限，请稍后刷新。当前选择未变。";
    if(code=="missing")return L"请先输入此服务的密钥，再点击「刷新」。";
    if(code=="empty")return L"官方未返回可用模型，已保留当前选择。";
    if(code=="invalid")return L"无法识别官方返回的列表。当前选择未变。";
    return L"暂时无法获取模型，请检查网络或点「刷新」重试。";
}
static void acceptPacket(){
    cJSON *data=cJSON_ParseWithLength(packet.data(),packet.size());
    if(!cJSON_IsArray(data)){
        const string code=cJSON_IsString(data)?data->valuestring:"network";
        if(code=="auth"&&GetWindowTextLengthW(item(SECRET)))rejected=true;
        wstring msg=problem(code);
        cJSON_Delete(data);fail(msg);return;
    }
    vector<Row> fresh;
    cJSON *entry=nullptr;
    cJSON_ArrayForEach(entry,data){
        auto *name=cJSON_GetArrayItem(entry,0),*kind=cJSON_GetArrayItem(entry,1);
        if(cJSON_IsString(name)&&cJSON_IsString(kind)&&validModel(name->valuestring)){
            fresh.push_back({name->valuestring,kind->valuestring});
            if(fresh.size()>2048){fresh.clear();break;}
        }
    }
    cJSON_Delete(data);
    if(fresh.empty()){fail(problem("empty"));return;}
    stop();
    bool initial=rows.empty();
    rejected=false;rows.swap(fresh);
    if(initial)all=rows.size()<=6||candidates()==0||(selectedRow()&&!selectedRow()->candidate());
    if(candidates()==0)all=true;
    error.clear();feedback.clear();redraw();
}
// A separate, short-lived worker keeps TLS off the UI thread. A new, unsaved
// credential crosses only an anonymous pipe as a provider-bound DPAPI blob.
// When the pipe is empty, the helper reads the saved official key itself.
static bool launch(int providerIndex,const string &encrypted){
    const auto py=root+L"\\app\\.venv\\Scripts\\python.exe",helper=root+L"\\bin\\mini_keys.py";
    if(!exists(py)||!exists(helper)||encrypted.size()>4096)return false;
    wstring cmd=L"\""+py+L"\" -I -B -S \""+helper+L"\" --models "+wide(profiles[providerIndex]);
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    HANDLE input=nullptr,send=nullptr,write=nullptr,quiet=nullptr;
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);
    SIZE_T bytes=0;
    InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
    vector<BYTE> attrs(bytes);
    si.lpAttributeList=(PPROC_THREAD_ATTRIBUTE_LIST)attrs.data();
    if(!bytes||!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes))return false;
    PROCESS_INFORMATION pi{};
    auto start=[&](){
        if(!CreatePipe(&input,&send,&sa,8192)||!CreatePipe(&output,&write,&sa,65536)||
           !SetHandleInformation(send,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(output,HANDLE_FLAG_INHERIT,0))return false;
        quiet=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_WRITE|FILE_SHARE_READ,&sa,OPEN_EXISTING,0,nullptr);
        if(quiet==INVALID_HANDLE_VALUE)return false;
        HANDLE inherited[]={input,write,quiet};
        if(!UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                      inherited,sizeof(inherited),nullptr,nullptr))return false;
        si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput=input;si.StartupInfo.hStdOutput=write;si.StartupInfo.hStdError=quiet;
        job=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&info,sizeof(info)))return false;
        if(!CreateProcessW(py.c_str(),&cmd[0],nullptr,nullptr,TRUE,
                           EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|CREATE_SUSPENDED,
                           nullptr,root.c_str(),&si.StartupInfo,&pi))return false;
        worker=pi.hProcess;
        if(!AssignProcessToJobObject(job,worker)){TerminateProcess(worker,1);return false;}
        if(!encrypted.empty()){
            DWORD n=0;
            if(!WriteFile(send,encrypted.data(),(DWORD)encrypted.size(),&n,nullptr)||n!=encrypted.size())return false;
        }
        closeHandle(send);
        return ResumeThread(pi.hThread)!=(DWORD)-1;
    };
    bool ok=start();
    DeleteProcThreadAttributeList(si.lpAttributeList);
    closeHandle(input);closeHandle(send);closeHandle(write);closeHandle(quiet);closeHandle(pi.hThread);
    if(!ok||!SetTimer(frame,timer,65,nullptr)){stop();return false;}
    loading=true;requested=providerIndex;started=GetTickCount64();
    return true;
}
static void fetch(){
    if(!editing||!atOfficial||!isOfficial(editProvider,getBase()))return;
    stop();error.clear();feedback.clear();status.clear();
    string entered=getText(SECRET),encrypted;
    if(!entered.empty()){
        if(!validKey(editProvider,false,entered)||reusedKey(editProvider,getBase(),entered)){
            eraseSecret(entered);fail(L"请检查密钥格式，使用当前服务专属的密钥。");return;
        }
        string bound=profiles[editProvider];bound+='\n';bound+=entered;eraseSecret(entered);
        bool ok=crypt(bound,encrypted,true);eraseSecret(bound);
        if(!ok){fail(L"无法安全传递密钥，请重试。");return;}
    }else if(!hasEditKey){
        fail(problem("missing"));return;
    }
    if(!launch(editProvider,encrypted)){fail(L"无法启动模型查询，请检查安装目录和 Python 环境。");return;}
    redraw();
}
static void tick(){
    if(!worker)return;
    if(!editing||!atOfficial||requested!=editProvider){stop();return;}
    const bool finished=WaitForSingleObject(worker,0)==WAIT_OBJECT_0;
    DWORD n=0,count=0;char buffer[8192];
    while(PeekNamedPipe(output,nullptr,0,nullptr,&count,nullptr)&&count){
        if(!ReadFile(output,buffer,std::min<DWORD>(count,sizeof(buffer)),&n,nullptr)||!n)break;
        if(packet.size()+n>512*1024){fail(problem("invalid"));return;}
        packet.append(buffer,n);
    }
    if(finished){
        DWORD exitCode=1;
        if(!GetExitCodeProcess(worker,&exitCode)||exitCode!=0){fail(problem("network"));return;}
        acceptPacket();
    }else if(GetTickCount64()-started>20000)fail(L"官方查询超时，当前选择未变。点击「刷新」重试。");
}
static void reset(){
    clear();selectedID=editing?getText(MODEL):"";
    redraw();
    if(editing&&atOfficial&&hasEditKey)fetch();
}
static void credentialChanged(){
    clear();
    if(GetWindowTextLengthW(item(SECRET))>0)feedback=L"点击「刷新」用新密钥获取模型。保存前不会替换原密钥。";
    else if(hasEditKey)fetch();
    redraw();
}
static void toggle(){
    if(!editing||!atOfficial)return;
    if(expanded){collapse();return;}
    if(rows.empty()&&!loading)fetch();
    if(rows.empty()&&!loading){SetFocus(item(SECRET));return;}
    putText(MODEL_SEARCH,L"");
    expanded=true;feedback.clear();redraw();
    SetFocus(item(MODEL_SEARCH));
}
static void select(){
    if(!expanded)return;
    int pos=(int)SendMessageW(item(MODEL_LIST),LB_GETCURSEL,0,0);
    if(pos<0||pos>=(int)shown.size())return;
    const auto &r=rows[shown[pos]];
    if(r.blocked()){
        feedback=L"该模型不适用于桌面看图，请选择其他模型。";invalidate();return;
    }
    if(selectedID!=r.id){
        selectedID=r.id;
        changing=true;putText(MODEL,wide(selectedID));changing=false;
        dirty=true;
    }
    status.clear();collapse();
}
static void filter(){
    if(!editing||!atOfficial||rows.empty())return;
    all=!all;feedback.clear();
    if(!expanded)toggle();else{redraw();SetFocus(item(MODEL_SEARCH));}
}
static bool keyDown(int id,WPARAM key){
    if(!editing||!atOfficial)return false;
    if(!expanded&&id==PICK_MODEL&&(key==VK_DOWN||key==VK_F4)){toggle();return true;}
    if(!expanded)return false;
    if(key==VK_ESCAPE||key==VK_F4){collapse();return true;}
    if((id==MODEL_LIST||id==MODEL_SEARCH)&&key==VK_RETURN){select();return true;}
    if(id==MODEL_SEARCH&&(key==VK_UP||key==VK_DOWN||key==VK_PRIOR||key==VK_NEXT)){
        SendMessageW(item(MODEL_LIST),WM_KEYDOWN,key,0);return true;
    }
    return false;
}
static LRESULT CALLBACK listProc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_LBUTTONUP&&expanded){
        LRESULT hit=SendMessageW(h,LB_ITEMFROMPOINT,0,lp);
        LRESULT result=DefSubclassProc(h,msg,wp,lp);
        if(!HIWORD(hit)&&LOWORD(hit)<shown.size()&&LOWORD(hit)==SendMessageW(h,LB_GETCURSEL,0,0))select();
        return result;
    }
    return DefSubclassProc(h,msg,wp,lp);
}
} // namespace models
