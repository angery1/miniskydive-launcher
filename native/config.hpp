#pragma once
#include <wincrypt.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstddef>
#include <cstdio>
using std::wstring;
using std::string;
using std::vector;
static wstring root;
static const char *profiles[]={"deepseek","openai"};
static const char *modes[]={"codex","antigravity","agy","desktop"};
static const wchar_t* names[]={L"DeepSeek",L"GPT"};
static const wchar_t* modeNames[]={L"Codex",L"Antigravity",L"Anti CLI",L"独立悬浮窗"};
static const string factoryURL[]={"https://api.deepseek.com","https://api.openai.com/v1"};
static const string factoryModel[]={"deepseek-flash","gpt-6.1-terra"};
static wstring wide(const string &s) {
    if(s.empty())return L"";
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.c_str(),(int)s.size(),nullptr,0);
    wstring w(n,0); if(n)MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);
    return w;
}
static void eraseSecret(string& s){
    if(s.size())SecureZeroMemory(&s[0],s.size());
    s.clear();
}
static string trim(const string& s){
    size_t a=s.find_first_not_of(" \t\r\n");
    return a==string::npos?"":s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
static bool exists(const wstring &p){
    DWORD attr=GetFileAttributesW(p.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&FILE_ATTRIBUTE_DIRECTORY);
}
static bool readAll(const wstring &p,string& data){
    HANDLE h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD size=GetFileSize(h,nullptr),n=0;bool ok=false;
    if(size>0 && size<131072){
        data.resize(size);ok=ReadFile(h,&data[0],size,&n,nullptr)&&n==size;
    }
    CloseHandle(h);return ok;
}
static bool putAtomic(const wstring& file,const string& value){
    wstring tmp=file+L".pending."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
    HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;
    bool ok=WriteFile(h,value.c_str(),(DWORD)value.size(),&n,nullptr) && n==value.size() && FlushFileBuffers(h);
    CloseHandle(h);
    if(ok)ok=MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if(!ok)DeleteFileW(tmp.c_str());
    return ok;
}
static bool isOfficial(int i,const string& s){
    return s==factoryURL[i] || (!i && s==factoryURL[0]+"/v1");
}
static bool alphaNum(char c){return (c>='a' && c<='z')||(c>='A' && c<='Z')||(c>='0'&&c<='9');}
static bool hasSecret(const string& s){
    string v=s;
    for(char &c:v)if(c>='A'&&c<='Z')c+=32;
    return v.find("sk-")!=string::npos;
}
static bool validModel(const string& s){
    if(s.empty()||s.size()>120||!alphaNum(s[0])||hasSecret(s))return false;
    for(char c:s)if(!alphaNum(c)&&!strchr("_./:+-",c))return false;
    return true;
}
static bool validURL(int i,const string &s){
    if(isOfficial(i,s))return true;
    if(s.size()>230||s.size()<9||s.compare(0,8,"https://")||s.back()=='/'||hasSecret(s))return false;
    const size_t slash=s.find('/',8);
    string host=s.substr(8,slash==string::npos?string::npos:slash-8);
    size_t colon=host.find(':');
    if(colon!=string::npos){
        string port=host.substr(colon+1);
        if(port.empty()||port[0]=='0'||port.size()>5 || port.find_first_not_of("0123456789")!=string::npos||atoi(port.c_str())>65535)return false;
        host.resize(colon);
    }
    if(host=="api.deepseek.com"||host=="api.openai.com"||host.empty()||host.back()=='.')return false;
    for(size_t at=0;at<host.size();){
        size_t end=host.find('.',at);if(end==string::npos)end=host.size();
        if(end==at||end-at>63||!alphaNum(host[at])||!alphaNum(host[end-1]))return false;
        for(size_t j=at;j<end;j++)if((host[j]>='A'&&host[j]<='Z')||(!alphaNum(host[j])&&host[j]!='-'))return false;
        at=end+1;
    }
    if(slash!=string::npos){
        for(size_t at=slash+1;at<s.size();){
            size_t end=s.find('/',at);if(end==string::npos)end=s.size();
            string segment=s.substr(at,end-at);
            if(segment.empty()||segment=="."||segment=="..")return false;
            for(char c:segment)if(!alphaNum(c)&&!strchr("_.~-",c))return false;
            at=end+1;
        }
        string suffix="/chat/completions";
        if(s.size()>=suffix.size() && !s.compare(s.size()-suffix.size(),suffix.size(),suffix))return false;
    }
    return true;
}
static wstring keyPath(int p,bool custom){
    return root+L"\\private\\"+wide(profiles[p])+(custom?L".custom.dpapi":L".dpapi");
}
static bool crypt(const string &src,string &dst,bool encrypt){
    DATA_BLOB in{(DWORD)src.size(),(BYTE*)src.data()},out{};
    BOOL ok=encrypt?CryptProtectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out):
        CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out);
    if(!ok)return false;
    dst.assign((char*)out.pbData,out.cbData);SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);
    return true;
}
static bool saved(int p,const string &url){
    bool custom=!isOfficial(p,url);string enc,raw;
    if(!readAll(keyPath(p,custom),enc)||!crypt(enc,raw,false))return false;
    bool ok=custom?raw.find(url+"\n")==0&&raw.size()>url.size()+1:raw.size()>12;
    eraseSecret(raw);return ok;
}
static bool validKey(int p,bool custom,const string& value){
    if(value.size()<(custom?8u:18u)||value.size()>515)return false;
    if(!custom && value.compare(0,3,"sk-"))return false;
    for(char c:value)if(!alphaNum(c) && !strchr(custom?"._~+/=-":"._-",c))return false;
    if(!custom && p==0 && (value.find("sk-proj-")==0||value.find("sk-svcacct-")==0||value.find("sk-admin-")==0))return false;
    if(!custom && p==1 && value.size()==35 && value.find_first_not_of("0123456789abcdefABCDEF",3)==string::npos)return false;
    return true;
}
static bool reusedKey(int p,const string &url,const string &value){
    bool custom=!isOfficial(p,url);
    for(int i=0;i<2;i++)for(int j=0;j<2;j++){
        if(i==p && !j&&!custom)continue;
        string enc,raw;
        if(readAll(keyPath(i,j!=0),enc)&&crypt(enc,raw,false)){
            auto pos=raw.find('\n');size_t offset=(pos==string::npos?0:pos+1);
            bool match=raw.compare(offset,string::npos,value)==0;
            bool same=custom&&j&&i==p&&pos!=string::npos&&raw.compare(0,pos,url)==0;
            eraseSecret(raw);
            if(match && !same)return true;
        }
    }
    return false;
}
static bool makeEncrypted(int p,const string& url,const string& key,string& enc){
    string raw,verify;
    if(!isOfficial(p,url))raw=url+"\n";
    raw.append(key);
    bool ok=crypt(raw,enc,true) && crypt(enc,verify,false) && verify==raw;
    eraseSecret(raw);eraseSecret(verify);return ok;
}
// Preserve unknown keys, comments and unrelated configuration verbatim.
struct Profile {
    int provider=0,mode=0;
    string model[2],url[2],raw;
    wstring file()const{return root+L"\\config\\profiles.toml";}
    static bool item(string &data,const string& group,const string& key,string &value,bool set){
        string section;size_t pos=data.find("\xEF\xBB\xBF")==0?3:0;
        while(pos<data.size()){
            size_t end=data.find('\n',pos);if(end==string::npos)end=data.size();
            string line=data.substr(pos,end-pos),s=trim(line);
            if(!s.empty()&&s[0]=='['){
                size_t right=s.find(']');if(right==string::npos)return false;
                section=s.substr(1,right-1);
            }else if(section==group){
                size_t eq=line.find('=');
                if(eq!=string::npos && trim(line.substr(0,eq))==key){
                    size_t l=line.find_first_of("\"'",eq+1);
                    if(l==string::npos)return false;
                    size_t r=line.find(line[l],l+1);if(r==string::npos)return false;
                    if(set)data.replace(pos+l+1,r-l-1,value);
                    else value=line.substr(l+1,r-l-1);
                    return true;
                }
            }
            pos=end+1;
        }
        return false;
    }
    bool load(){
        if(!readAll(file(),raw))return false;
        string value;
        if(!item(raw,"","default_provider",value,false)||(value!=profiles[0]&&value!=profiles[1]))return false;
        provider=(value==profiles[1]);
        mode=0;
        if(item(raw,"","launcher_control",value,false))for(int j=0;j<4;j++)if(value==modes[j])mode=j;
        for(int j=0;j<2;j++)if(!item(raw,profiles[j],"model",model[j],false)||
            !item(raw,profiles[j],"base_url",url[j],false)||!validModel(model[j])||!validURL(j,url[j]))return false;
        return true;
    }
    bool commit(int p=-1,const string& encrypted=""){
        string actual;
        if(!readAll(file(),actual)||actual!=raw)return false;
        string changed=raw,value=profiles[provider];
        if(!item(changed,"","default_provider",value,true))return false;
        value=modes[mode];
        if(!item(changed,"","launcher_control",value,true)){
            size_t first=changed.find("default_provider"); if(first==string::npos)return false;
            changed.insert(first,"launcher_control = \""+value+"\""+(changed.find("\r\n")==string::npos?"\n":"\r\n"));
        }
        for(int j=0;j<2;j++)if(!validModel(model[j])||!validURL(j,url[j])||
            !item(changed,profiles[j],"model",model[j],true)||!item(changed,profiles[j],"base_url",url[j],true))return false;
        wstring dest;string old;bool had=false;
        if(!encrypted.empty() && p>=0){
            dest=keyPath(p,!isOfficial(p,url[p]));had=exists(dest);
            if(had&&!readAll(dest,old))return false;
            if(!putAtomic(dest,encrypted))return false;
        }
        if(changed!=raw&&!putAtomic(file(),changed)){
            if(!dest.empty()){
                if(had)putAtomic(dest,old);else DeleteFileW(dest.c_str());
            }
            return false;
        }
        raw=changed;
        return true;
    }
};
