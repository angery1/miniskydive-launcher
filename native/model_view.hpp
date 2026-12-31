#pragma once
// Presentation-only state. Model IDs are the only account data kept here.
namespace models {
struct Row {
    string id,kind;
    bool candidate()const{return kind=="image"||kind=="candidate";}
    bool blocked()const{return kind=="retired"||kind=="no_image"||kind=="no_text";}
    const wchar_t *label()const{
        if(kind=="image")return L"支持看图";
        if(kind=="no_image")return L"不支持看图";
        if(kind=="no_text")return L"无文本输出";
        if(kind=="retired")return L"已停用";
        return kind=="candidate"?L"候选":L"待确认";
    }
};
static vector<Row> rows;
static vector<int> shown;
static bool expanded=false,loading=false,all=false,rejected=false;
static string selectedID;
static wstring error,feedback;
static int candidates(){
    return (int)std::count_if(rows.begin(),rows.end(),[](const Row& r){return r.candidate();});
}
static const Row* selectedRow(){
    for(auto &r:rows)if(r.id==selectedID)return &r;
    return nullptr;
}
static wstring filterText(){
    if(rows.empty())return L"";
    return all?L"只看候选 ("+std::to_wstring(candidates())+L")":L"全部模型 ("+std::to_wstring(rows.size())+L")";
}
static wstring hint(){
    if(!error.empty())return error;
    if(loading)return L"正在从官方接口获取模型…";
    if(!feedback.empty())return feedback;
    if(rows.empty())return L"输入 API 密钥后，点击「刷新」获取模型。";
    if(!selectedRow())return L"官方列表未返回当前模型。已保留原选择，可展开重选。";
    return editProvider==0?L"已读取官方模型列表。桌面操作需要图片输入和文本输出。":
        L"候选按名称筛选，请确认模型支持看图和 Chat Completions。";
}
static void paintButton(HDC dc,int id,int w,int h,bool hot){
    const auto &c=colors;
    if(id==PICK_MODEL){
        const bool focus=expanded||GetFocus()==item(id);
        rounded(dc,1,1,w-2,h-2,8,hot?c.hot:c.card,focus||hot?c.blue:c.line,focus?1.5f:1.f);
        const Row *r=selectedRow();
        wstring chip=r?r->label():L"";
        if(!r&&!rows.empty())chip=L"原选择";
        if(loading&&!expanded)chip=L"获取中";
        text(dc,13,0,w-(chip.empty()?56:137),h,wide(selectedID),CODETEXT,c.ink);
        if(!chip.empty())text(dc,w-122,0,81,h,chip,CAPTION,r&&r->kind=="image"?c.good:c.muted,DT_RIGHT);
        Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.ScaleTransform(factor,factor);
        Pen p(color(c.blue),1.7f);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);
        const float y=h/2.f+(expanded?2:-2);
        g.DrawLine(&p,w-27.f,y,w-22.f,y+(expanded?-5:5));
        g.DrawLine(&p,w-22.f,y+(expanded?-5:5),w-17.f,y);
    }else{
        if(hot||id==MODEL_REFRESH)
            rounded(dc,1,1,w-2,h-2,7,hot?c.tint:c.card,hot?c.blue:c.line);
        if(id==MODEL_REFRESH){
            pict(dc,RESTORE,8,(h-17)*.5f,c.blue,.72f);
            text(dc,31,0,w-31,h,loading?L"重试":L"刷新",NOTE,c.blue);
        }else text(dc,0,0,w,h,filterText(),NOTE,c.blue,DT_CENTER);
    }
}
static void header(HDC dc){
    const auto& c=colors;
    text(dc,26,135,85,27,atOfficial?L"选择模型":L"模型名称",BOLD,c.ink);
    if(!atOfficial){
        text(dc,145,135,376,27,L"自定义地址 · 手动填写模型 ID",CAPTION,c.muted,DT_RIGHT);return;
    }
    wstring line;
    if(loading)line=L"正在获取…";
    else if(!error.empty())line=rows.empty()?L"暂未获取":L"保留上次列表";
    else if(!rows.empty())line=L"官方列表  ·  "+std::to_wstring(rows.size())+L" 个";
    else line=L"等待密钥";
    text(dc,109,136,175,26,line,CAPTION,error.empty()?c.muted:c.warning);
}
static void panel(HDC dc){
    const auto& c=colors;
    rounded(dc,26,210,496,228,10,c.card,c.line,1);
    solid(dc,40,244,467,1,c.line);
    solid(dc,40,406,467,1,c.line);
    wstring summary;
    if(!feedback.empty())summary=feedback;
    else if(!error.empty())summary=error;
    else if(loading)summary=L"正在从官方接口获取模型…";
    else if(shown.empty())summary=L"没有匹配项。请修改关键词或切换到全部模型。";
    else if(editProvider==1)summary=L"候选按名称筛选，请确认支持看图和 Chat Completions。";
    else summary=L"仅支持文本的模型无法用于看图。方向键选择，Enter 确认。";
    if(!shown.empty()&&error.empty()&&feedback.empty()&&!loading)
        summary=std::to_wstring(shown.size())+L" 项  ·  "+summary;
    text(dc,39,408,471,28,summary,CAPTION,error.empty()&&feedback.empty()?c.muted:c.warning);
}
static void row(DRAWITEMSTRUCT *d){
    if(d->itemID==UINT(-1)||d->itemID>=shown.size())return;
    const Row &r=rows[shown[d->itemID]];
    const auto &c=colors;
    const bool lit=d->itemState&ODS_SELECTED;
    bool checked=r.id==selectedID;
    RECT box=d->rcItem;
    HDC dc=d->hDC;
    int state=SaveDC(dc);
    SetViewportOrgEx(dc,box.left,box.top,nullptr);
    int w=std::lround((box.right-box.left)/factor),h=std::lround((box.bottom-box.top)/factor);
    solid(dc,0,0,w+1,h+1,lit?c.tint:c.card);
    if(checked)pict(dc,SAVE,4,(h-16)*.5f,c.blue,.7f);
    text(dc,26,0,w-122,h,wide(r.id),CODETEXT,r.blocked()?c.muted:(lit||checked)?c.blue:c.ink);
    text(dc,w-100,0,89,h,r.label(),CAPTION,r.blocked()?c.warning:r.kind=="image"?c.good:c.muted,DT_RIGHT);
    RestoreDC(dc,state);
}
} // namespace models
