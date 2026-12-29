#pragma once
namespace updates {
static HANDLE job=nullptr,child=nullptr,pipeRead=nullptr;
static ULONGLONG started=0;
static Task queued=Task::Idle;
static bool cliFailed=false;
static void redraw(){
    if(center){
        for(int id=UP_BACK;id<=UP_ALL;id++)if(item(id)){
            const auto title=caption(id);
            SetWindowTextW(item(id),title.c_str());
            EnableWindow(item(id),availableAction(id));
            InvalidateRect(item(id),nullptr,FALSE);
        }
    }
    InvalidateRect(item(UPDATES),nullptr,FALSE);
    invalidate();
}
static void tell(const wstring& s,bool bad=false){
    warning=bad;notice=s;redraw();
}
static void stopWorker(){
    KillTimer(frame,jobTimer);
    if(job){CloseHandle(job);job=nullptr;} // Jobs are non-inheritable, including all nested helpers.
    if(child){CloseHandle(child);child=nullptr;}
    if(pipeRead){CloseHandle(pipeRead);pipeRead=nullptr;}
    task=Task::Idle;committing=false;
}
static bool spawn(Task action,const wstring &value=L""){
    if(busy())return false;
    bool cli=action==Task::Cli,query=action==Task::Version;
    wstring file=(cli||query)?executable(2):path(L"app\\.venv\\Scripts\\python.exe");
    if(file.empty()||!exists(file))return false;
    wstring args=L"\""+file+L"\" ";
    if(cli||query)args+=cli?L"update":L"--version";
    else{
        auto helper=path(L"bin\\update_center.py");
        if(!exists(helper))return false;
        args+=L"-I -B -S \""+helper+L"\" ";
        switch(action){
            case Task::Install:if(!validRelease(value))return false;args+=L"install --value "+value;break;
            case Task::Pinned:case Task::Preview:
                if(!isCommit(value))return false;
                args+=(action==Task::Pinned?L"pinned --value ":L"preview --value ")+value;break;
            case Task::Rollback:args+=L"rollback";break;
            case Task::Check:args+=L"check";break;
            default:return false;
        }
        args+=L" --window "+std::to_wstring((uintptr_t)frame);
    }
    job=CreateJobObjectW(nullptr,nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))){
        stopWorker();return false;
    }
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    HANDLE output=nullptr,input=nullptr;
    const auto disable=envPath(L"AGY_CLI_DISABLE_AUTO_UPDATE");
    if(query){
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        if(!CreatePipe(&pipeRead,&output,&sa,4096)||!SetHandleInformation(pipeRead,HANDLE_FLAG_INHERIT,0)){
            if(output)CloseHandle(output);
            stopWorker();return false;
        }
        input=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=input;si.hStdError=output;si.hStdOutput=output;
        SetEnvironmentVariableW(L"AGY_CLI_DISABLE_AUTO_UPDATE",L"true");
    }
    BOOL made=CreateProcessW(file.c_str(),&args[0],nullptr,nullptr,query,CREATE_NO_WINDOW|CREATE_SUSPENDED,
                            nullptr,root.c_str(),&si,&pi);
    if(query){
        SetEnvironmentVariableW(L"AGY_CLI_DISABLE_AUTO_UPDATE",disable.empty()?nullptr:disable.c_str());
        CloseHandle(output);
        if(input!=INVALID_HANDLE_VALUE)CloseHandle(input);
    }
    if(!made){stopWorker();return false;}
    child=pi.hProcess;
    if(!AssignProcessToJobObject(job,child)||ResumeThread(pi.hThread)==(DWORD)-1){
        TerminateProcess(child,1);CloseHandle(pi.hThread);stopWorker();return false;
    }
    CloseHandle(pi.hThread);
    task=action;started=GetTickCount64();
    if(!SetTimer(frame,jobTimer,120,nullptr)){stopWorker();return false;}
    redraw();return true;
}
static void probeVersion(){
    if(!center||busy()||versionTried||!present[2])return;
    versionTried=true;
    spawn(Task::Version);
}
static void readVersion(){
    char buf[768]{};DWORD n=0,avail=0;
    if(!pipeRead||!PeekNamedPipe(pipeRead,nullptr,0,nullptr,&avail,nullptr)||!avail||
       !ReadFile(pipeRead,buf,std::min<DWORD>(avail,sizeof(buf)-1),&n,nullptr))return;
    wstring s=wide(string(buf,n));
    for(size_t j=0;j<s.size();){
        if(s[j]<L'0'||s[j]>L'9'){++j;continue;}
        size_t end=s.find_first_not_of(L"0123456789.",j);
        auto v=s.substr(j,end-j);
        if(validRelease(v)){cliVer=v;break;}
        j=end;
    }
}
static void checkNow(){
    KillTimer(frame,dailyTimer);
    if(task==Task::Version)stopWorker();
    if(busy())return;
    notice.clear();warning=false;
    if(!spawn(Task::Check))tell(L"无法启动检查，请确认已完成本地安装。",true);
}
static void openCenter(){
    showPage(false,true);
    clients();load();redraw();
    if(!busy()&&daily&&checked!=today())checkNow();
    else probeVersion();
}
static const wchar_t *errorText(DWORD code){
    switch(code){
        case 1:return L"未能连接 GitHub。原版本可以继续使用，请稍后重试。";
        case 2:return L"文件、路径或校验不符合要求，已拒绝更新。";
        case 3:return L"桌面正在使用，请结束任务或退出悬浮窗后再试。";
        case 5:return L"更新未通过验证，已自动还原之前的程序文件。";
        case 6:return L"需要恢复上次更新。可从新解压的发行包运行 Restore.cmd。";
        case 7:return L"没有可应用的变化，或上游版本已变化。请重新检查。";
        case 8:return L"已取消。";
        case 9:return L"运行环境不兼容，请检查当前的 Python 依赖。";
        default:return L"没有完成更新，请检查安装目录、网络和写入权限。";
    }
}
static void runInstall(Task action){
    wstring value=action==Task::Install?release:action==Task::Pinned?pin:head;
    if(!unlocked()){tell(errorText(3),true);return;}
    notice=L"正在下载或验证文件，完成后将重启启动器。";warning=false;
    if(!spawn(action,value))tell(errorText(4),true);
}
static void tick(){
    if(!child)return;
    const auto what=task;
    DWORD result=0;
    bool done=WaitForSingleObject(child,0)==WAIT_OBJECT_0;
    auto limit=what==Task::Version?5500u:what==Task::Check?32000u:180000u;
    if(!done){
        if(committing||GetTickCount64()-started<limit)return;
        result=4;
    }else if(!GetExitCodeProcess(child,&result))result=4;
    if(what==Task::Version&&!result)readVersion();
    stopWorker();
    if(what==Task::Version){redraw();return;}
    load();
    if(what==Task::Check){
        if(result)tell(L"部分版本信息未获取。可继续离线使用，稍后再检查。",true);
        else if(newer())tell(L"发现稳定版 v"+release+L"。更新前会自动备份，安装后可回退。");
        else if(!head.empty()&&head!=active&&!preview)tell(L"上游有变化。稳定模式保留已验证的核心，可切换尝鲜模式。");
        else tell(L"检查完成。启动器和核心不会在后台自动安装。");
        if(center)clients();
        probeVersion();
    }else if(what==Task::Cli){
        const auto next=queued;queued=Task::Idle;
        cliFailed=result!=0;cliVer.clear();versionTried=false;clients();
        if(next==Task::Install){runInstall(next);return;}
        tell(cliFailed?L"CLI 更新未完成。请在终端运行 agy update 查看官方提示。":
             L"CLI 官方更新命令已完成。新开的终端会使用当前版本。",cliFailed);
        probeVersion();
    }else{
        if(!result){
            needsRestart=true;
            if(!closeSoon){
                if(cliFailed)MessageBoxW(frame,L"启动器已更新。CLI 更新未完成，请在终端使用 agy update。",
                                         L"更新中心",MB_OK|MB_ICONINFORMATION);
                reopen=true;
            }
        }else tell(errorText(result),true);
        if(closeSoon||reopen)DestroyWindow(frame);
    }
}
static void external(const wchar_t *url){
    if((INT_PTR)ShellExecuteW(frame,L"open",url,nullptr,nullptr,SW_SHOWNORMAL)<=32)
        tell(L"无法打开官方入口，请检查应用安装。",true);
}
static bool ask(const wstring& content){
    return MessageBoxW(frame,content.c_str(),L"更新中心",MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION)==IDYES;
}
static void commandCenter(int id){
    if(!availableAction(id))return;
    if(id==UP_BACK){
        if(updating()||task==Task::Cli){tell(L"正在更新，请等待操作完成。",true);return;}
        if(task==Task::Version)stopWorker();
        showPage(false);return;
    }
    if(id==UP_DAILY||id==UP_CHANNEL){
        if(id==UP_CHANNEL&&!preview&&!ask(
            L"尝鲜模式会显示上游 main 的候选提交，不会自动安装。\n\n"
            L"该代码尚未经本项目完整适配。安装前仍会再次确认。切换通道吗？"))return;
        if(!saveOptions(id==UP_DAILY?!daily:daily,id==UP_CHANNEL?!preview:preview)){
            tell(L"无法保存更新偏好，请检查 state 目录。",true);return;
        }
        tell(id==UP_DAILY?(daily?L"每天首次打开时检查一次，不创建后台任务。":L"已关闭自动检查。仍可随时手动检查。"):
             preview?L"请核对上游提交号，再单独选择「试用新核心」。":
             customCore()?L"已切换稳定通道。点击「恢复稳定版」即可替换尝鲜核心。":L"已切换到稳定通道。");
        if(daily&&checked!=today()&&!busy())checkNow();
        return;
    }
    if(id==UP_CHECK){checkNow();return;}
    if(id==UP_STORE){external(L"ms-windows-store://pdp/?PFN=OpenAI.Codex_2p2nqsd0c76g0");return;}
    if(id==UP_ANTI){
        if(!available(1)){external(L"https://antigravity.google/download/");return;}
        if(!launchTarget(1,provider))tell(L"未能打开 Antigravity，请检查安装位置。",true);
        else tell(L"请在 Antigravity 内选择更新并重启。现有任务不会被强制关闭。");
        return;
    }
    const bool cli=id==UP_CLI||(id==UP_ALL&&present[2]);
    const bool app=(id==UP_RELEASE||id==UP_ALL)&&newer();
    Task operation=app?Task::Install:id==UP_UNDO?Task::Rollback:
                   id==UP_CORE?(canTrial()?Task::Preview:Task::Pinned):Task::Idle;
    if(operation!=Task::Idle&&!unlocked()){tell(errorText(3),true);return;}
    wstring msg;
    if(app)msg=L"安装启动器 v"+release+L" 及随附的稳定核心。\n";
    if(operation==Task::Rollback)msg=interrupted?L"恢复中断前的程序文件。\n":L"回到上一次更新前的启动器或核心。\n";
    if(operation==Task::Preview)msg=L"试用 MiG-NJU/MiniSkydive 的上游代码：\n"+head+
        L"\n\n此代码会在本机执行，运行任务时可访问桌面和所选 API。未经完整适配，请仅在信任该提交时继续。\n";
    if(operation==Task::Pinned)msg=L"恢复已验证的 MiniSkydive 核心 "+shortId(pin)+L"。\n";
    if(cli)msg+=L"运行 Google 官方 agy update 更新 CLI。该客户端独立维护，不随启动器回退。\n";
    if(operation!=Task::Idle)msg+=L"\n程序会备份上一个版本并在验证后重新启动。保留密钥和 API 配置。\n";
    if(id==UP_ALL)msg+=L"\nCodex 和 Antigravity 桌面版由各自官方入口管理。尝鲜核心需单独安装。\n";
    if(msg.empty()||!ask(msg+L"\n继续吗？"))return;
    cliFailed=false;queued=Task::Idle;
    if(cli){
        queued=operation;notice=L"正在调用官方更新命令，完成后将重新检测 CLI。";warning=false;
        if(!spawn(Task::Cli)){queued=Task::Idle;tell(L"未找到可启动的 agy.exe。",true);}
    }else if(operation!=Task::Idle)runInstall(operation);
}
} // namespace updates
