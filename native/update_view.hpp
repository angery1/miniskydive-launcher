#pragma once
namespace updates {
static void paintButton(HDC dc,int id,int w,int h,bool hot){
    const auto &c=colors;
    if(id==UPDATES){
        bool signal=important();
        rounded(dc,1,1,w-2,h-2,9,hot||signal?c.tint:c.card,signal?c.blue:c.line);
        pict(dc,RESTORE,10,(h-18)*.5f,c.blue,.75f);
        text(dc,33,0,w-33,h,L"更新中心",NOTE,c.blue);
        if(signal)pict(dc,3,w-16,(h-12)*.5f,c.primary,.5f);
        return;
    }
    const auto title=caption(id);
    bool enabled=availableAction(id);
    hot=hot&&enabled;
    if(id==UP_DAILY||id==UP_CHANNEL){
        bool enabledMode=id==UP_DAILY?daily:preview;
        COLORREF ink=enabledMode?c.blue:c.muted;
        rounded(dc,1,1,w-2,h-2,9,hot?c.hot:c.card,c.line);
        if(id==UP_DAILY){
            rounded(dc,14,10,32,17,8.5f,enabledMode?c.primary:c.muted,c.line,0);
            rounded(dc,enabledMode?31:16,12,13,13,6.5f,RGB(255,255,255),c.line,0);
            text(dc,57,0,w-59,h,title,NOTE,c.ink);
        }else{
            text(dc,14,0,75,h,L"核心通道",NOTE,c.muted);
            text(dc,86,0,w-119,h,title,BOLD,ink,DT_RIGHT);
            text(dc,w-27,0,20,h,L"›",TITLE,ink,DT_CENTER);
        }
    }else if(id>=UP_RELEASE&&id<=UP_STORE){
        solid(dc,0,0,w+1,h+1,c.card);
        if(enabled)rounded(dc,1,1,w-2,h-2,7,hot?c.hot:c.tint,c.line,0);
        text(dc,0,0,w,h,title,NOTE,enabled?c.blue:c.muted,DT_CENTER);
    }else{
        bool primary=id==UP_ALL&&enabled;
        auto fill=primary?(hot?c.down:c.primary):!enabled?c.bg:hot?c.hot:c.card;
        rounded(dc,1,1,w-2,h-2,9,fill,primary?fill:c.line);
        text(dc,0,0,w,h,title,BOLD,primary?RGB(255,255,255):enabled?c.ink:c.muted,DT_CENTER);
    }
}
static void renderCenter(HDC dc){
    const auto &c=colors;
    text(dc,77,13,308,28,L"更新中心",TITLE,c.ink);
    wstring when=checked.empty()?L"尚未检查":L"上次检查  "+checked;
    if(task==Task::Check)when=L"正在连接 GitHub…";
    else if(task==Task::Cli)when=L"正在运行 agy update…";
    else if(updating())when=committing?L"正在备份、写入并验证…":L"正在准备并校验更新…";
    text(dc,77,41,339,21,when,CAPTION,c.muted);
    rounded(dc,25,74,498,251,12,c.card,c.line);
    const wchar_t* labels[]={L"启动器",L"MiniSkydive",L"Anti CLI",L"Antigravity",L"Codex"};
    wstring rows[5];COLORREF ink[5]={c.ink,c.ink,c.ink,c.ink,c.ink};
    rows[0]=L"v"+current;
    if(newer()){rows[0]+=L"   →   v"+release;ink[0]=c.blue;}
    else if(release.empty())rows[0]+=checked.empty()?L"  ·  本地版本":L"  ·  未获取远端版本";
    else if(release==current){rows[0]+=L"  ·  已是最新";ink[0]=c.good;}
    else rows[0]+=L"  ·  本地版本较新";
    rows[1]=shortId(active);
    if(canTrial()){rows[1]+=L"   →   "+shortId(head);ink[1]=c.blue;}
    else if(customCore()){rows[1]+=L"  ·  尝鲜版";ink[1]=c.warning;}
    else if(head.empty())rows[1]+=L"  ·  已锁定";
    else if(head==active){rows[1]+=L"  ·  与上游一致";ink[1]=c.good;}
    else rows[1]+=L"  ·  上游有新提交";
    rows[2]=!present[2]?L"未检测到":(cliVer.empty()?L"已安装":L"v"+cliVer)+wstring(L"  ·  agy update");
    rows[3]=!present[1]?L"未检测到":desktopVer.empty()?L"由应用管理":L"v"+desktopVer;
    if(!pendingVer.empty()){rows[3]+=L"   →   "+pendingVer+L" 已下载";ink[3]=c.blue;}
    rows[4]=!present[0]?L"未检测到":codexVer.empty()?L"由 Microsoft Store 管理":codexVer+L"  ·  商店";
    for(int i=0;i<5;i++){
        int y=75+i*50;
        if(i)solid(dc,40,y,468,1,c.line);
        text(dc,41,y,116,49,labels[i],BOLD,c.ink);
        text(dc,161,y,238,49,rows[i],NOTE,ink[i]);
    }
    wstring line1=notice;
    if(interrupted&&!updating())line1=L"上次写入意外中断。请先点击「中断恢复」。";
    if(line1.empty()){
        if(newer())line1=L"有新的稳定版，安装前将自动备份当前程序。";
        else if(preview)line1=L"尝鲜版来自上游 main，未经本项目完整适配。需单独确认。";
        else line1=L"稳定版包含已适配的核心。检查更新不会自动安装。";
    }
    wstring line2=L"更新全部包含稳定版和 CLI。桌面应用请在各自的官方入口更新。";
    if(updating())line2=committing?L"正在验证，完成后将重启启动器。不会修改 API 配置。":
        L"下载期间可以关闭窗口取消。不会更改密钥和客户端配置。";
    else if(task==Task::Cli)line2=L"由 Google 的 CLI 负责更新，完成后请在新终端使用。";
    text(dc,26,383,498,25,line1,NOTE,warning||interrupted||(!notice.size()&&preview)?c.warning:c.ink);
    text(dc,26,409,498,22,line2,CAPTION,c.muted);
}
} // namespace updates
