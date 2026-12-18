#pragma once
#include "file_system_engine.hpp"
#include "glue_deploy_local.hpp"
#include "glue_deploy_remote.hpp"

// bx261218  Destination selection belongs to the host. The widget can request
// a version, never an executable, password, arbitrary source or network URL.
namespace SiteDeploy {
using namespace BOSS;
namespace Files = LocalFiles;
using GlueText::quoted;

inline bool profileName(const String& s) {
    if(!s || s.Length()>64) return false;
    for(int i=0; i<s.Length(); ++i) {
        const char c=s[i];
        if((c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9')
            || c=='_' || (i && (c=='.' || c=='-'))) continue;
        return false;
    }
    return true;
}
inline bool remoteParent(const String& s) {
    if(s=="/") return true;
    if(s.Left(1)!="/" || s.Length()>1024 || s.Right(1)=="/") return false;
    for(int start=1;start<s.Length();) {
        const int slash=s.Find(start,"/");
        const auto part=slash<0?s.Offset(start):s.Middle(start,slash-start);
        if(!part || !part.CompareNoCase(".genzay") || part.Length()>255)return false;
        if(slash<0)break;
        start=slash+1;
    }
    for(int i=1;i<s.Length();++i) {
        const unsigned char c=s[i];
        if(c=='/' && (s[i-1]=='/' || s[i-1]=='.' || s[i-1]==' ')) return false;
        if(c==' ' && s[i-1]=='/') return false;
        if(c>=128 || c=='/' || c==' ' || c=='_' || c=='-' || c=='.' ||
            (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9')) continue;
        return false;
    }
    return s.Right(1)!="." && s.Right(1)!=" ";
}
inline bool revisionId(const String& s) {
    if(!s || s.Length()>9 || s[0]=='0') return false;
    for(int i=0;i<s.Length();++i) if(s[i]<'0'||s[i]>'9') return false;
    return true;
}
struct Destination {
    String mode,local,ftp,ftpPath,sftp,sftpPath;
    String session() const {return mode=="ftp"?ftp:sftp;}
    String parent() const {return mode=="local"?local:mode=="ftp"?ftpPath:sftpPath;}
    bool valid() const {
        if(mode=="local") return local.Length()>=3 && LocalFiles::detail::absolute(local)==local;
        return (mode=="ftp"||mode=="sftp") && profileName(session()) && remoteParent(parent());
    }
    String label() const {
        if(!valid())return {};
        return mode=="local"?local:session()+"  ·  "+parent();
    }
    String encode(const String& owner) const {
        return "{\"owner\":"+quoted(owner)+",\"mode\":"+quoted(mode)+",\"local\":"+quoted(local)+
            ",\"ftp\":"+quoted(ftp)+",\"ftpPath\":"+quoted(ftpPath)+
            ",\"sftp\":"+quoted(sftp)+",\"sftpPath\":"+quoted(sftpPath)+"}";
    }
    void restore(const String& path,const String& owner) {
        Context doc;
        if(!Files::file(path) || !GlueText::load(doc,Files::read(path)))return;
        auto get=[&](chars k){return GlueText::decoded(doc(k).GetText());};
        if(get("owner")!=owner)return;
        mode=get("mode"); local=get("local"); ftp=get("ftp"); ftpPath=get("ftpPath");
        sftp=get("sftp"); sftpPath=get("sftpPath");
        if(!valid())mode.Empty();
    }
    String pick(const String& kind,const String& lang) {
        if(kind=="local") {
            const auto selected=FileSystem::Engine::PickDirectory();
            if(selected.empty())return "cancel";
            local=Files::join(selected.c_str(),"",false);
            if(!local)return "invalid";
        } else if(kind=="ftp" || kind=="sftp") {
            if(String(Platform::Utility::GetOSName())!="WINDOWS")return "platform";
            String& alias=kind=="ftp"?ftp:sftp;
            String& path=kind=="ftp"?ftpPath:sftpPath;
            const auto title=kind.Upper()+"  ·  WinSCP";
            if(!Platform::Popup::TextDialog(alias,title,lang=="ko"?
                u8"WinSCP에 저장한 사이트 이름 (예: zaystart, 영문·숫자·_·-·.)":
                lang=="ja"?u8"WinSCP の保存済みサイト名（例: zaystart）":
                "Saved WinSCP site name (e.g. zaystart)"))return "cancel";
            alias=alias.Trim();
            if(!profileName(alias))return "invalid";
            if(!path)path="/";
            if(!Platform::Popup::TextDialog(path,title,lang=="ko"?
                u8"서버 상위 폴더 (예: /www). 아래에 프로젝트 ID가 붙습니다.":
                lang=="ja"?u8"親フォルダー（例: /www）。プロジェクト ID が追加されます。":
                "Remote parent (e.g. /www). The project ID is appended."))return "cancel";
            path=path.Trim();
            if(path.Length()>1 && path.Right(1)=="/")path.SubTail(1);
            if(!remoteParent(path))return "invalid";
        } else return "invalid";
        mode=kind;
        return "ok";
    }
};

class Session {
    Destination dest;
    String config,owner,job,jobKey,jobRev,cacheKey,cacheRev;
    uint64 deadline=0,nextRead=0,checkLaunch=0;
    bool configuring=false;
    // Only a generated job directory is passed here. Ignore reparse points.
    static void discard(const String& dir,int depth=0) {
        if(!dir || depth>55 || !Files::folder(dir))return;
        for(const auto& name:Files::list(dir)) {
            if(!Files::detail::component(name))continue;
            const String child=Files::join(dir,name,false);
            if(!child)continue;
            if(Files::file(child))Platform::File::Remove(WString::FromChars(child));
            else if(Files::folder(child))discard(child,depth+1);
        }
        Platform::File::RemoveDir(WString::FromChars(dir));
    }
    String identity(const String& root,const String& id) const {
        return owner+"\n"+root+"\n"+id+"\n"+dest.mode+"\n"+dest.label()+"\n";
    }
    String receipt(const String& key) const {
        uint32 hash=2166136261u;
        for(int i=0;i<key.Length();++i)hash=(hash^uint08(key[i]))*16777619u;
        return config+"."+String::FromInteger(hash)+".rev";
    }
    String finish(const String& status) {
        if(job)discard(job);
        job.Empty();
        if(status=="ok") {
            cacheKey=jobKey; cacheRev=jobRev;
            Files::write(receipt(jobKey),jobKey+"#REV#"+jobRev);
        }
        jobKey.Empty(); jobRev.Empty();
        return status;
    }
public:
    void init(const String& file,const String& who) {
        if(!file)return;
        config=file+".deploy.json"; owner=who;
        dest.restore(config,owner);
    }
    String field(const String& key) const {
        if(key=="mode")return dest.mode;
        if(key=="path")return dest.label();
        return {};
    }
    String revision(const String& root,const String& id) {
        if(!dest.valid() || !root || !AppSite::detail::validId(id))return "0";
        const auto key=identity(root,id);
        if(cacheKey!=key) {
            cacheKey=key; cacheRev="0";
            const auto file=receipt(key);
            const auto value=Files::file(file)?Files::read(file):String();
            const auto prefix=key+"#REV#";
            if(value.Left(prefix.Length())==prefix && revisionId(value.Offset(prefix.Length())))
                cacheRev=value.Offset(prefix.Length());
        }
        return cacheRev;
    }
    template<class Alive>
    String configure(const String& mode,const String& lang,Alive alive) {
        if(job || configuring)return "busy";
        Destination candidate=dest;
        configuring=true;
        const String result=candidate.pick(mode,lang);
        configuring=false;
        if(result!="ok")return result;
        if(!alive() || !config || !Files::write(config,candidate.encode(owner)))return "save";
        dest=candidate;
        return "ok";
    }
    String start(const String& root,const String& id,const String& rev) {
        if(job || configuring)return "busy";
        if(!dest.valid())return "unset";
        if(!AppSite::detail::validId(id)||!revisionId(rev))return "invalid";
        const auto source=Files::join(root,id+"/.genzay/revisions/"+rev,false);
        if(!source || !local_detail::sameApp(source,id))return "source";
        jobKey=identity(root,id); jobRev=rev;
        if(dest.mode=="local")return finish(publish(source,dest.local,id)?"ok":"copy");
        if(String(Platform::Utility::GetOSName())!="WINDOWS")return finish("platform");
        char token[]="zay-deploy-XXXXXXXXXXXX";
        if(!Platform::File::Tempname(token,sizeof(token)-1))return finish("stage");
        const auto dir=Files::join(Platform::File::RootForData(),token);
        if(!dir || !Files::make(dir,true))return finish("stage");
        job=dir;
        // A fresh snapshot contains only public package files, never .genzay.
        const auto request="{\"protocol\":"+quoted(dest.mode)+",\"session\":"+quoted(dest.session())+
            ",\"parent\":"+quoted(dest.parent())+",\"id\":"+quoted(id)+"}";
        if(!AppSite::snapshot(source,Files::join(job,"site")) ||
           !Files::write(Files::join(job,"request.json"),request))return finish("stage");
        // As with the agent launcher, the command is compiled into the host.
        // Never interpolate project paths, site names or credentials here.
        const auto now=Platform::Utility::CurrentTimeMsec();
        nextRead=now+250; deadline=now+330000; checkLaunch=now+15000;
        const String args=String("-NoLogo -NoProfile -NonInteractive -Command \"")+remoteScript+"\"";
        Platform::Popup::OpenProgramDialog("powershell.exe",args,false,true,job);
        return "running";
    }
    String poll() {
        if(!job)return "idle";
        const auto now=Platform::Utility::CurrentTimeMsec();
        if(now<nextRead)return "running";
        nextRead=now+250;
        const auto path=Files::join(job,"result.txt",false);
        if(path && Files::file(path)) {
            const auto code=Files::read(path).Trim();
            for(chars status:{"ok","missing","profile","protocol","transfer","invalid","timeout","launch"})
                if(code==status)return finish(code);
        }
        if(checkLaunch && now>=checkLaunch && now<deadline) {
            checkLaunch=0;
            if(!Files::file(Files::join(job,"started.txt",false)))return finish("launch");
        }
        return now>=deadline?finish("timeout"):String("running");
    }
};
} // namespace SiteDeploy
