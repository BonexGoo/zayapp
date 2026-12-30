//bx261219 FTP / SFTP / GitHub validation and credential storage. No UI here.
#include "glue_deploy_connection.hpp"
#include <string>
#include <vector>
#include <sstream>

#if defined(_WIN32) && !defined(BOSS_FILE_SYSTEM_DISABLE_NATIVE) && !defined(__EMSCRIPTEN__)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>
#include <dpapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "Crypt32.lib")
#endif
#define GZ_DESKTOP_DEPLOY 1
#else
#define GZ_DESKTOP_DEPLOY 0
#endif

namespace BOSS::FileSystem {
namespace {
using Str=std::string;
bool alphaNum(unsigned char c) {
    return (c>='A'&&c<='Z') || (c>='a'&&c<='z') || (c>='0'&&c<='9');
}
bool line(const Str& v,size_t limit) {
    if(v.empty() || v.size()>limit)return false;
    for(unsigned char c:v)if(c<32 || c==127)return false;
    return true;
}
bool positive(const Str& s,unsigned maxValue) {
    if(s.empty() || s.size()>5)return false;
    unsigned n=0;
    for(char c:s) {
        if(c<'0'||c>'9')return false;
        n=n*10+unsigned(c-'0');
    }
    return n>0 && n<=maxValue;
}
bool serverName(const Str& s) {
    if(s.empty() || s.size()>253 || s.back()=='.')return false;
    bool numeric=s.find_first_not_of("0123456789.")==Str::npos;
    size_t count=0;
    for(size_t i=0;i<s.size();) {
        auto j=s.find('.',i);
        if(j==Str::npos)j=s.size();
        if(j==i || j-i>63 || s[i]=='-' || s[j-1]=='-')return false;
        if(numeric) {
            const auto field=s.substr(i,j-i);
            if(field!="0" && (field[0]=='0' || !positive(field,255)))return false;
        }
        for(auto k=i;k<j;++k)if(!alphaNum(s[k]) && s[k]!='-')return false;
        ++count;
        i=j+1;
    }
    return !numeric || count==4;
}
bool directory(const Str& s,bool sftp=false) {
    if(s=="/")return true;
    if(!line(s,1024) || s.front()!='/' || s.back()=='/')return false;
    for(size_t first=1;first<s.size();) {
        auto next=s.find('/',first);
        if(next==Str::npos)next=s.size();
        if(next==first || next-first>255 || s[first]==' ' || s[next-1]==' ' || s[next-1]=='.')return false;
        //bx261219 Only the first SFTP component can be a Windows drive.
        // All remaining components still follow the ordinary directory rules.
        if(sftp && first==1 && next==3 && s[2]==':' &&
            (('A'<=s[1] && s[1]<='Z') || ('a'<=s[1] && s[1]<='z'))) {
            first=next+1;
            continue;
        }
        Str part=s.substr(first,next-first);
        for(char& ch:part) {
            unsigned char c=static_cast<unsigned char>(ch);
            if(c<128 && !alphaNum(c) && c!='_' && c!='.' && c!='-' && c!=' ')return false;
            if(c>='A' && c<='Z')ch=char(c-'A'+'a');
        }
        if(part==".genzay")return false;
        first=next+1;
    }
    return true;
}
bool normalizeKey(Str& key) {
    if(!line(key,180))return false;
    Str algo,bits,hash,other;
    std::istringstream in(key);
    if(!(in>>algo>>bits>>hash) || (in>>other))return false;
    if(algo!="ssh-ed25519" && algo!="ssh-rsa" && algo!="ssh-dss" && algo!="ssh-ed448"
        && algo!="ecdsa-sha2-nistp256" && algo!="ecdsa-sha2-nistp384" && algo!="ecdsa-sha2-nistp521")return false;
    if(!positive(bits,65535))return false;
    if(hash.compare(0,7,"SHA256:")==0)hash.erase(0,7);
    if(hash.size()==44 && hash[43]=='=')hash.pop_back();
    if(hash.size()!=43)return false;
    for(char c:hash)if(!alphaNum(c) && c!='+' && c!='/')return false;
    key=algo+" "+bits+" "+hash;
    return true;
}
Str validate(RemoteSite& s,bool sftp) {
    if(!serverName(s.host))return "host";
    if(!positive(s.port,65535))return "port";
    s.port.erase(0,s.port.find_first_not_of('0'));
    if(!line(s.user,256) || s.user.find_first_not_of(' ')==Str::npos)return "user";
    if(s.parent.size()>2 && s.parent.back()=='/')s.parent.pop_back();
    if(!ValidRemoteParent(s.parent,sftp))return "parent";
    if(sftp && !normalizeKey(s.fingerprint))return "fingerprint";
    if(!sftp)s.fingerprint.clear();
    return "ok";
}
Str binding(const RemoteSite& s,bool sftp) {
    return Str(sftp?"sftp":"ftp")+"\n"+s.host+"\n"+s.port+"\n"+s.user+"\n"+s.parent+"\n"+s.fingerprint;
}
//bx261219 Use only safe components for the GitHub API paths.
bool branchName(const Str& s) {
    if(!line(s,255) || s.front()=='-' || s.back()=='/' || s=="HEAD" || s.find("..")!=Str::npos)return false;
    for(char c:s)if(!alphaNum(c) && c!='_' && c!='-' && c!='.' && c!='/')return false;
    for(size_t first=0;first<s.size();) {
        auto next=s.find('/',first);
        if(next==Str::npos)next=s.size();
        if(first==next || s[first]=='.' || s[next-1]=='.')return false;
        if(next-first>=5 && s.compare(next-5,5,".lock")==0)return false;
        first=next+1;
    }
    return true;
}
bool serviceUrl(Str& url) {
    // Optional public URL for display. Credentials never go to this host.
    if(url.empty())return true;
    const auto head=url.compare(0,8,"https://")==0?8u:url.compare(0,7,"http://")==0?7u:0u;
    if(!line(url,2048) || !head || url.find(' ')!=Str::npos)return false;
    const auto slash=url.find('/',head);
    const auto authority=url.substr(head,slash-head);
    const auto port=authority.find(':');
    if(!serverName(authority.substr(0,port)))return false;
    if(port!=Str::npos && !positive(authority.substr(port+1),65535))return false;
    if(url.back()!='/')url+='/';
    if(url.size()>2048 || url.find("//",head)!=Str::npos)return false;
    return slash==Str::npos || slash+1==url.size() || directory(url.substr(slash,url.size()-slash-1));
}
Str validate(GitHubSite& s) {
    if(!line(s.owner,39) || s.owner.front()=='-' || s.owner.back()=='-' ||
        s.owner.find("--")!=Str::npos)return "ghowner";
    for(char c:s.owner)if(!alphaNum(c) && c!='-')return "ghowner";
    if(!line(s.repo,100) || s.repo=="." || s.repo=="..")return "ghrepo";
    for(char c:s.repo)if(!alphaNum(c) && c!='-' && c!='_' && c!='.')return "ghrepo";
    if(!branchName(s.branchName))return "ghbranch";
    if(s.parent.size()>2 && s.parent.back()=='/')s.parent.pop_back();
    if(!directory(s.parent) || s.parent.find("/.")!=Str::npos)return "parent";
    if(!serviceUrl(s.url))return "ghurl";
    return "ok";
}
Str binding(const GitHubSite& s) {
    return "github\n"+s.owner+"\n"+s.repo+"\n"+s.branchName+"\n"+s.parent+"\n"+s.url;
}
#if GZ_DESKTOP_DEPLOY
bool sameEndpoint(const RemoteSite& a,const RemoteSite& b) {
    return a.host==b.host && a.port==b.port && a.user==b.user && a.fingerprint==b.fingerprint;
}

DATA_BLOB asBlob(const Str& s) {
    return {static_cast<DWORD>(s.size()),reinterpret_cast<BYTE*>(const_cast<char*>(s.data()))};
}
struct LocalBlob {
    DATA_BLOB data{};
    ~LocalBlob() {
        if(data.pbData) {
            SecureZeroMemory(data.pbData,data.cbData);
            LocalFree(data.pbData);
        }
    }
};
bool seal(const DATA_BLOB& plain,const Str& scope,Str& out) {
    auto input=plain;
    auto entropy=asBlob(scope);
    LocalBlob sealed;
    if(!CryptProtectData(&input,L"GenZay", &entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed.data))return false;
    constexpr DWORD flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
    DWORD n=0;
    if(!CryptBinaryToStringA(sealed.data.pbData,sealed.data.cbData,flags,nullptr,&n) || !n)return false;
    std::vector<char> result(n);
    if(!CryptBinaryToStringA(sealed.data.pbData,sealed.data.cbData,flags,result.data(),&n))return false;
    out.assign(result.data(),n);
    if(!out.empty() && out.back()=='\0')out.pop_back();
    return !out.empty();
}
bool moveSecret(const Str& secret,const Str& oldScope,const Str& newScope,Str& out) {
    auto entropy=asBlob(oldScope);
    if(secret.empty() || secret.size()>32768)return false;
    std::vector<BYTE> raw(secret.size());
    DWORD n=static_cast<DWORD>(raw.size());
    if(!CryptStringToBinaryA(secret.c_str(),n,CRYPT_STRING_BASE64,raw.data(),&n,nullptr,nullptr))return false;
    DATA_BLOB cipher{n,raw.data()};
    LocalBlob original;
    if(!CryptUnprotectData(&cipher,nullptr,&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&original.data))return false;
    return seal(original.data,newScope,out);
}
#endif
} // namespace

bool ValidRemoteParent(const std::string& path,bool sftp) {
    return directory(path,sftp);
}

bool ValidRemoteSite(const RemoteSite& site,bool sftp) {
    RemoteSite s=site;
    return validate(s,sftp)=="ok" && binding(s,sftp)==binding(site,sftp) && line(site.secret,32768);
}

bool ValidGitHubSite(const GitHubSite& site) {
    GitHubSite s=site;
    if(validate(s)!="ok" || binding(s)!=binding(site) || !line(site.secret,32768))return false;
    for(char c:site.secret)if(!alphaNum(c) && c!='+' && c!='/' && c!='=')return false;
    return true;
}

#if GZ_DESKTOP_DEPLOY
std::string PrepareGitHubSite(GitHubSite& s,const GitHubSite& saved,const std::string& token) {
    const auto result=validate(s);
    if(result!="ok")return result;
    if(token.empty()) {
        if(s.owner!=saved.owner || s.repo!=saved.repo || !ValidGitHubSite(saved))return "ghtoken";
        if(binding(s)==binding(saved))s.secret=saved.secret;
        else if(!moveSecret(saved.secret,binding(saved),binding(s),s.secret))return "crypto";
    } else {
        if(!line(token,1024))return "ghtoken";
        for(char c:token)if(!alphaNum(c) && c!='_' && c!='-')return "ghtoken";
        if(!seal(asBlob(token),binding(s),s.secret))return "crypto";
    }
    return "ok";
}

std::string PrepareRemoteSite(RemoteSite& s,const RemoteSite& saved,const std::string& password,bool sftp) {
    const auto result=validate(s,sftp);
    if(result!="ok")return result;
    if(password.empty()) {
        if(!sameEndpoint(s,saved) || !ValidRemoteSite(saved,sftp))return "password";
        if(s.parent==saved.parent)s.secret=saved.secret;
        else if(!moveSecret(saved.secret,binding(saved,sftp),binding(s,sftp),s.secret))return "crypto";
    } else {
        if(!line(password,1024))return "password";
        if(!seal(asBlob(password),binding(s,sftp),s.secret))return "crypto";
    }
    return "ok";
}
#else
std::string PrepareGitHubSite(GitHubSite&,const GitHubSite&,const std::string&) {
    return "platform";
}
std::string PrepareRemoteSite(RemoteSite&,const RemoteSite&,const std::string&,bool) {
    return "platform";
}
#endif
} // namespace BOSS::FileSystem
