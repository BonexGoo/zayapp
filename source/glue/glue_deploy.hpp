#pragma once
#include "glue_deploy_connection.hpp"
#include "glue_deploy_local.hpp"
#include "glue_site_page.hpp"
#include "glue_deploy_remote.hpp"
#include "glue_deploy_github.hpp"

//bx261219 The widget edits fields in-app. The host validates each change,
// stores the encrypted profile and builds the transfer from public files only.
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
inline bool revisionId(const String& s) {
    //bx261219 R0 is the initial snapshot. Keep 00, 01 and other aliases invalid.
    if(!s || s.Length()>9 || (s.Length()>1 && s[0]=='0'))return false;
    for(int i=0;i<s.Length();++i) if(s[i]<'0'||s[i]>'9') return false;
    return true;
}
// Keep WinSCP aliases readable until a direct connection for the same
// protocol is saved. Never return the stored secret to the editor.
struct Destination {
    using Site=FileSystem::RemoteSite;
    String mode,local,ftp,ftpPath,sftp,sftpPath;
    Site ftpSite,sftpSite;
    FileSystem::GitHubSite github;
    const Site& site() const {return mode=="ftp"?ftpSite:sftpSite;}
    String session() const {return mode=="ftp"?ftp:sftp;}
    String parent() const {
        if(mode=="github")return github.parent.c_str();
        return mode=="local"?local:mode=="ftp"?ftpPath:sftpPath;
    }
    bool valid() const {
        if(mode=="local") return local.Length()>=3 && LocalFiles::detail::absolute(local)==local;
        if(mode=="github")return FileSystem::ValidGitHubSite(github);
        if(mode!="ftp" && mode!="sftp")return false;
        //bx261219 Use the same path parser on restore and save, including legacy aliases.
        if(session().Length()) {
            const auto path=parent();
            return profileName(session()) && FileSystem::ValidRemoteParent(
                std::string((chars)path,path.Length()),mode=="sftp");
        }
        return FileSystem::ValidRemoteSite(site(),mode=="sftp") && parent()==site().parent.c_str();
    }
    String label() const {
        if(!valid())return {};
        if(mode=="local")return local;
        if(mode=="github")return String(github.owner.c_str())+"/"+github.repo.c_str()+
            " @ "+github.branchName.c_str()+"  ·  "+parent();
        if(session().Length())return session()+"  ·  "+parent();
        return String(site().host.c_str())+":"+site().port.c_str()+"  ·  "+parent();
    }
    // All fields are flat to match the Context reader. Only ciphertext
    // goes into the profile and the private transfer request.
    static String fields(const Site& r,const String& prefix) {
        auto pair=[&](chars name,const std::string& value) {
            return ","+quoted(prefix+name)+":"+quoted(String(value.c_str()));
        };
        return pair("host",r.host)+pair("port",r.port)+pair("user",r.user)+
               pair("secret",r.secret)+pair("fingerprint",r.fingerprint);
    }
    //bx261219 A separate namespace keeps the GitHub owner distinct from the
    // widget origin. Requests carry only the selected destination's fields.
    String githubFields(const String& prefix) const {
        auto pair=[&](chars name,const std::string& value) {
            return ","+quoted(prefix+name)+":"+quoted(String(value.c_str()));
        };
        return pair("owner",github.owner)+pair("repo",github.repo)+pair("branch",github.branchName)+
            pair("parent",github.parent)+pair("url",github.url)+pair("secret",github.secret);
    }
    String encode(const String& owner) const {
        return "{\"owner\":"+quoted(owner)+",\"mode\":"+quoted(mode)+",\"local\":"+quoted(local)+
            ",\"ftp\":"+quoted(ftp)+",\"ftpPath\":"+quoted(ftpPath)+
            ",\"sftp\":"+quoted(sftp)+",\"sftpPath\":"+quoted(sftpPath)+
            fields(ftpSite,"ftp_")+fields(sftpSite,"sftp_")+githubFields("github_")+"}";
    }
    void restore(const String& path,const String& owner) {
        Context doc;
        if(!Files::file(path) || !GlueText::load(doc,Files::read(path)))return;
        auto get=[&](chars k){return GlueText::decoded(doc(k).GetText());};
        if(get("owner")!=owner)return;
        mode=get("mode"); local=get("local"); ftp=get("ftp"); ftpPath=get("ftpPath");
        sftp=get("sftp"); sftpPath=get("sftpPath");
        auto loadSite=[&](Site& r,const String& pre,const String& parentPath) {
            r.host=(chars)get(pre+"host"); r.port=(chars)get(pre+"port");
            r.user=(chars)get(pre+"user"); r.secret=(chars)get(pre+"secret");
            r.fingerprint=(chars)get(pre+"fingerprint"); r.parent=(chars)parentPath;
        };
        loadSite(ftpSite,"ftp_",ftpPath); loadSite(sftpSite,"sftp_",sftpPath);
        github.owner=(chars)get("github_owner");
        github.repo=(chars)get("github_repo");
        github.branchName=(chars)get("github_branch");
        github.parent=(chars)get("github_parent");
        github.url=(chars)get("github_url");
        github.secret=(chars)get("github_secret");
        if(!valid())mode.Empty();
    }
};

class Session {
    Destination dest;
    String config,owner,job,jobKey,jobRev,cacheKey,cacheRev;
    uint64 deadline=0,nextRead=0,checkLaunch=0;
    bool testing=false;
    String commit(const Destination& candidate) {
        if(!candidate.valid())return "invalid";
        if(!config || !Files::write(config,candidate.encode(owner)))return "save";
        dest=candidate;
        return "ok";
    }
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
        String result=owner+"\n"+root+"\n"+id+"\n"+dest.mode+"\n"+dest.label()+"\n";
        if((dest.mode=="ftp" || dest.mode=="sftp") && !dest.session().Length())
            result+=String(dest.site().user.c_str())+"\n"+dest.site().fingerprint.c_str()+"\n";
        return result;
    }
    String receipt(const String& key) const {
        uint32 hash=2166136261u;
        for(int i=0;i<key.Length();++i)hash=(hash^uint08(key[i]))*16777619u;
        return config+"."+String::FromInteger(hash)+".rev";
    }
    String finish(const String& status) {
        if(job)discard(job);
        job.Empty();
        //bx261219 Only a real publish may update this project's revision dot.
        testing=false;
        if(status=="ok" && jobKey && revisionId(jobRev)) {
            cacheKey=jobKey; cacheRev=jobRev;
            Files::write(receipt(jobKey),jobKey+"#REV#"+jobRev);
        }
        jobKey.Empty(); jobRev.Empty();
        return status;
    }
    //bx261219 A connection test runs with a temporary profile and no snapshot.
    String launch(const Destination& target,const String& source,const String& id,bool test) {
        if(String(Platform::Utility::GetOSName())!="WINDOWS")return finish("platform");
        char token[]="zay-deploy-XXXXXXXXXXXX";
        if(!Platform::File::Tempname(token,sizeof(token)-1))return finish("stage");
        const auto dir=Files::join(Platform::File::RootForData(),token);
        if(!dir || !Files::make(dir,true))return finish("stage");
        job=dir;
        const bool useGitHub=target.mode=="github";
        testing=test;
        String request="{\"protocol\":"+quoted(target.mode)+",\"id\":"+quoted(id);
        if(useGitHub) {
            request+=target.githubFields("")+",\"rev\":"+quoted(jobRev);
            request+=test?",\"test\":true}":",\"test\":false}";
        } else {
            request+=",\"session\":"+quoted(target.session())+",\"parent\":"+quoted(target.parent())+
                (target.session().Length()?String():Destination::fields(target.site(),""))+"}";
        }
        if(!test) {
            const auto stage=Files::join(job,"site");
            if(!AppSite::snapshot(source,stage))return finish("stage");
            //bx261219 Rebuild only the staged landing page for the current public URL.
            const auto page=SitePage::forDeploy(source,id,jobRev,useGitHub?String(target.github.url.c_str()):String());
            if(page.Length() && !Files::write(Files::join(stage,"index.html",false),page))return finish("stage");
            // The public revision index was checked by snapshot(). Reuse it
            // for Git so fresh staging timestamps don't create new commits.
            if(useGitHub && !Files::copy(Files::join(source,"zayapp_index.json",false),
                Files::join(stage,"zayapp_index.json",false),true))return finish("stage");
        }
        if(!Files::write(Files::join(job,"request.json"),request))return finish("stage");
        // As with the agent launcher, the command is compiled into the host.
        // Never interpolate project paths, site names or credentials here.
        const auto now=Platform::Utility::CurrentTimeMsec();
        nextRead=now+250; deadline=now+330000; checkLaunch=now+15000;
        const String args=String("-NoLogo -NoProfile -NonInteractive -Command \"")+(useGitHub?githubScript:remoteScript)+"\"";
        Platform::Popup::OpenProgramDialog("powershell.exe",args,false,true,job);
        return "running";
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
        if(key=="r0" || key=="github")return "1";
        if(key=="url" && dest.mode=="github")return dest.github.url.c_str();
        return {};
    }
    // A fixed list protects both the encrypted secret and the settings file.
    // Read the requested protocol even if another destination is active.
    String profile(const String& mode,const String& key) const {
        if(mode=="local" && key=="parent")return dest.local;
        if(mode=="github") {
            const auto& g=dest.github;
            if(key=="saved")return FileSystem::ValidGitHubSite(g)?"1":"0";
            if(key=="owner")return g.owner.empty()?"BonexGoo":g.owner.c_str();
            if(key=="repo")return g.repo.empty()?"solutions":g.repo.c_str();
            if(key=="branch")return g.branchName.empty()?"main":g.branchName.c_str();
            if(key=="parent")return g.parent.empty()?"/":g.parent.c_str();
            if(key=="url")return g.url.c_str();
            return {};
        }
        if(mode!="ftp" && mode!="sftp")return {};
        const bool sftp=mode=="sftp";
        const auto& site=sftp?dest.sftpSite:dest.ftpSite;
        if(key=="host")return site.host.c_str();
        if(key=="port")return site.port.empty()?(sftp?"22":"21"):site.port.c_str();
        if(key=="user")return site.user.c_str();
        if(key=="parent")return site.parent.empty()?"/":site.parent.c_str();
        if(key=="fingerprint" && sftp)return site.fingerprint.c_str();
        if(key=="saved")return FileSystem::ValidRemoteSite(site,sftp)?"1":"0";
        return {};
    }
    String revision(const String& root,const String& id) {
        //bx261219 A missing receipt must not mark the initial revision as deployed.
        if(!dest.valid() || !root || !AppSite::detail::validId(id))return "-1";
        const auto key=identity(root,id);
        if(cacheKey!=key) {
            cacheKey=key; cacheRev="-1";
            const auto file=receipt(key);
            const auto value=Files::file(file)?Files::read(file):String();
            const auto prefix=key+"#REV#";
            if(value.Left(prefix.Length())==prefix && revisionId(value.Offset(prefix.Length())))
                cacheRev=value.Offset(prefix.Length());
        }
        return cacheRev;
    }
    // These calls are synchronous. There is no dialog or nested event loop.
    String configureLocal(const String& parent) {
        if(job)return "busy";
        Destination candidate=dest;
        candidate.local=Files::join(parent,"",false);
        candidate.mode="local";
        return commit(candidate);
    }
    String configureRemote(const String& mode,Destination::Site site,const std::string& password) {
        if(job)return "busy";
        if(mode!="ftp" && mode!="sftp")return "invalid";
        if(String(Platform::Utility::GetOSName())!="WINDOWS")return "platform";
        const bool sftp=mode=="sftp";
        const auto& previous=sftp?dest.sftpSite:dest.ftpSite;
        const auto result=FileSystem::PrepareRemoteSite(site,previous,password,sftp);
        if(result!="ok")return String(result.c_str());
        Destination candidate=dest;
        candidate.mode=mode;
        if(sftp) {
            candidate.sftpSite=site;
            candidate.sftpPath=site.parent.c_str();
            candidate.sftp.Empty();
        } else {
            candidate.ftpSite=site;
            candidate.ftpPath=site.parent.c_str();
            candidate.ftp.Empty();
        }
        return commit(candidate);
    }
    String configureGitHub(FileSystem::GitHubSite site,const std::string& token,bool test=false) {
        if(job)return "busy";
        if(String(Platform::Utility::GetOSName())!="WINDOWS")return "platform";
        const auto result=FileSystem::PrepareGitHubSite(site,dest.github,token);
        if(result!="ok")return String(result.c_str());
        Destination candidate=dest;
        candidate.mode="github";
        candidate.github=site;
        if(!candidate.valid())return "invalid";
        return test?launch(candidate,String(),String(),true):commit(candidate);
    }
    String start(const String& root,const String& id,const String& rev) {
        if(job)return "busy";
        if(!dest.valid())return "unset";
        if(!AppSite::detail::validId(id)||!revisionId(rev))return "revision";
        const auto source=Files::join(root,id+"/.genzay/revisions/"+rev,false);
        if(!source || !local_detail::sameApp(source,id))return "source";
        jobKey=identity(root,id); jobRev=rev;
        if(dest.mode=="local")return finish(publish(source,dest.local,id,SitePage::forDeploy(source,id,rev,String()))?"ok":"copy");
        return launch(dest,source,id,false);
    }
    String poll() {
        if(!job)return "idle";
        const auto now=Platform::Utility::CurrentTimeMsec();
        if(now<nextRead)return "running";
        nextRead=now+250;
        const auto path=Files::join(job,"result.txt",false);
        if(path && Files::file(path)) {
            const auto code=Files::read(path).Trim();
            if((testing && code=="ok") || (!testing && code=="tested"))return finish("invalid");
            for(chars status:{"ok","tested","missing","profile","protocol","transfer","invalid","timeout",
                "launch","secret","version","ghauth","ghaccess","ghref","ghconflict","ghlimit",
                "ghnetwork","ghwrite","ghfile"})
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
