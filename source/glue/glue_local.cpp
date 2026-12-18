#include <boss.hpp>
#include "glue_local.hpp"
#include "glue_files_local.hpp"
#include "glue_appsite.hpp"
#include "glue_preview.hpp"
#include "glue_text.hpp"
#include "glue_agent.hpp"
#include "glue_deploy.hpp" // bx261218
#include <algorithm>
#include <memory>

ZAY_DECLARE_GLUE_CLASS("local", GlueLocal)

namespace {
using namespace BOSS;
using DOM = ZayWidgetDOM;
namespace F = LocalFiles;
namespace T = GlueText;
using P = ZayExtend::Payload;

String cleanUrl(String url) {
    if(url.Right(1)=="/") url=url.Left(url.Length()-1);
    return url;
}
bool local(const String& url) {
    if(url.Length()>1024) return false;
    // Only display unambiguous loopback site names in the native dialog.
    for(int i=0;i<url.Length();++i) {
        const auto c=url[i];
        if((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') ||
            c=='.' || c=='-' || c=='_' || c=='/' || c==':' || c=='~')continue;
        return false;
    }
    String addr=cleanUrl(url);
    if(addr.Left(7)=="http://") addr=addr.Offset(7);
    else if(addr.Left(8)=="https://") addr=addr.Offset(8);
    else return false;
    const auto end=addr.Find(0,"/");
    const String server=end<0?addr:addr.Left(end);
    const auto colon=server.Find(0,":");
    const String name=colon<0?server:server.Left(colon);
    if(name!="localhost" && name!="127.0.0.1") return false;
    if(colon>=0) {
        int port=0;
        for(int i=colon+1;i<server.Length();++i) {
            if(server[i]<'0'||server[i]>'9')return false;
            port=port*10+server[i]-'0';
            if(port>65535)return false;
        }
        if(!port)return false;
    }
    return addr.Find(0,"..")<0 && addr.Find(0,"//")<0 && addr.Find(0,"/./")<0 && addr.Right(2)!="/.";
}
bool key(const String& field) {
    if(!field.Length() || field.Left(1)=="." || field.Right(1)=="." || field.Find(0,"..")>=0) return false;
    for(int i=0;i<field.Length();++i) {
        char c=field[i];
        if(!(c>='a'&&c<='z') && !(c>='A'&&c<='Z') && !(c>='0'&&c<='9') && c!='.'&&c!='_') return false;
    }
    return true;
}
void number(const String& path,int n) {DOM::SetValue(path,String::FromInteger(n));}
void text(const String& path,const String& value) {DOM::SetValue(path,T::literal(value));}
String arg(const P& p,int i) {return i<p.ParamCount()?p.Param(i).ToText():String();}
void ok(const P& p,bool success) {if(p.CanReturn())p.Return(success?"1":"0");}
void answer(const P& p,const String& value) {if(p.CanReturn())p.Return(T::literal(value));}
String readText(const String& path) {
    uint64 size=0;
    if(!F::file(path)||Platform::File::GetAttributes(WString::FromChars(path),&size)<0||size>8*1024*1024) return {};
    return F::read(path);
}

// Permissions belong to the native host. Neither widget DOM nor command
// line arguments can grant access. Never trust a widget-supplied URL.
struct Binding {
    ZayGlue::Host host;
    String name, origin, root, statePath, stateBytes, syncName, syncText;
    AgentClient::Session agent;
    SiteDeploy::Session deployment;
    AppPreview::Session preview;
    bool eligible=false, granted=false, asking=false;
    bool current() const {
        return eligible && host.IsAlive() && origin==cleanUrl(Asset::GetWebFilesUrl());
    }
    bool allowed() const { return granted && current(); }
    String permissionPath() const {
        // The hash only selects a filename. Compare the entire record on read.
        uint32 hash=2166136261u;
        for(int i=0;i<origin.Length();++i)hash=(hash^uint08(origin[i]))*16777619u;
        return F::join(Platform::File::RootForData(),
            "zay-local-"+name+"-"+String::FromInteger(hash)+".grant");
    }
    String permissionText() const { return "v1\n"+name+"\n"+origin+"\n"; }
    void init() {
        // bx261218  The distributed GenZay site can request native access too.
        // Match the entire URL. Reuse neither localhost grants nor destinations.
        const bool distributed=name=="genzay" && (origin=="https://zaystart.com/genzay"
            || origin=="http://zaystart.com/genzay");
        eligible=AppSite::detail::validId(name) && (local(origin) || distributed) &&
            !Platform::Utility::GetLaunchParameter("preview").Length();
        if(current()) {
            const auto file=permissionPath();
            deployment.init(file,permissionText());
            granted=file.Length() && readText(file)==permissionText();
        }
    }
    int status() const { return !current()?0:granted?2:1; }
    int change(const String& lang,bool enable) {
        if(!current()||asking||granted==enable)return status();
        const auto file=permissionPath();
        if(!file.Length())return 3;
        if(enable) {
            const String title=lang=="ko"?u8"로컬 작업 허용":lang=="ja"?u8"ローカル作業の許可":"Allow local access";
            const String question=lang=="ko"?u8"이 위젯이 로컬 파일을 읽고 쓰고, 로컬 AI 서비스를 시작하고 연결하도록 허용할까요?\n신뢰하는 사이트만 허용하세요. 이 주소의 선택을 기억합니다. 배포 대상은 설정에서 지정합니다.":
                lang=="ja"?u8"このウィジェットにローカルファイルの読み書きとローカル AI サービスの起動と接続を許可しますか？\n信頼できるサイトにのみ許可してください。このアドレスの選択を記憶します。":
                "Allow this widget to read and write local files and start or connect to local AI services?\nOnly allow sites you trust. Your choice is remembered for this address.";
            asking=true;
            const String warning=origin=="http://zaystart.com/genzay" ?
                (lang=="ko"?u8"HTTP 연결입니다. 가능하면 HTTPS로 여세요.\n":
                 lang=="ja"?u8"HTTP 接続です。HTTPS を推奨します。\n":"HTTP connection. Use HTTPS if available.\n"):"";
            const auto result=Platform::Popup::MessageDialog(title,origin+"\n"+name+"\n\n"+warning+question,DBT_YesNo);
            asking=false;
            if(!current())return 0;
            if(result!=0)return result==1?4:0;
            if(!F::write(file,permissionText()) || readText(file)!=permissionText())return 3;
            granted=true;
        } else {
            if(F::file(file) && !Platform::File::Remove(WString::FromChars(file)))return 3;
            granted=false;
            root.Empty(); statePath.Empty(); stateBytes.Empty(); syncName.Empty(); syncText.Empty();
            preview.stop(); agent.reset();
        }
        return status();
    }
    String dom(const String& d) const {
        const auto prefix="d."+name+".";
        return d.Left(prefix.Length())==prefix && key(d)? d.Offset(2):String();
    }
    String path(const String& rel) const {return F::join(root,rel);}
    String memo(const String& d) const {
        const auto k=dom(d);
        return k.Length()?DOM::GetComment(k):String();
    }
    bool put(const String& d,const String& str) const {
        const auto k=dom(d);
        if(!k.Length())return false;
        DOM::SetComment(k,str);
        return true;
    }
};

// UI-thread procedure. SubProcedure is deferred, so no raw Binding pointer
// is passed to the platform. Only the widget's GLUE callbacks own a binding.
struct AgentPump {
    std::vector<std::weak_ptr<Binding>> jobs;
    sint32 id=-1;
    bool inside=false;

    static AgentPump& instance() { static AgentPump pump; return pump; }
    static void tick(payload) {
        auto& pump=instance();
        if(pump.inside)return;
        struct Guard { bool& flag; ~Guard(){flag=false;} } guard{pump.inside};
        pump.inside=true;
        bool changed=false;
        const auto snapshot=pump.jobs;
        for(const auto& weak:snapshot) {
            const auto job=weak.lock();
            if(!job || !job->agent.active())continue;
            if(!job->allowed()) { job->agent.reset(); changed=true; }
            else if(job->agent.advance())changed=true;
        }
        auto& jobs=pump.jobs;
        jobs.erase(std::remove_if(jobs.begin(),jobs.end(),[](const std::weak_ptr<Binding>& weak) {
            const auto job=weak.lock();
            return !job || !job->agent.active();
        }),jobs.end());
        if(jobs.empty() && pump.id!=-1) {
            Platform::SubProcedure(pump.id);
            pump.id=-1;
        }
        if(changed)Platform::UpdateAllViews();
    }
    void schedule(const std::shared_ptr<Binding>& job) {
        if(!job->agent.active())return;
        if(id==-1)id=Platform::AddProcedure(PE_100MSEC,tick);
        if(id==-1)return; // The widget's normal agent_poll path remains available.
        for(const auto& weak:jobs)if(weak.lock()==job)return;
        jobs.emplace_back(job);
    }
};

// Persist a flat typed DOM. Never feed document text into a Solver expression.
String saveValues(const String& prefix) {
    Context data;
    DOM::GetJson(data,prefix+".");
    String body="{";
    for(int i=0;i<data.LengthOfNamable();++i) {
        chararray charsKey;
        data(i,&charsKey);
        if(!charsKey.Count())return {};
        String field(&charsKey[0]);
        if(!key(field))return {};
        const auto v=DOM::GetValue(prefix+"."+field);
        if(i)body+=',';
        body+=T::quoted((v.GetType()==SolverValueType::Integer?"i.":"s.")+field)+":"+T::quoted(v.ToText(false,false));
    }
    return body+"}";
}
bool loadValues(const String& prefix,const String& bytesText) {
    Context json;
    if(!prefix.Length() || !T::load(json,bytesText))return false;
    for(int i=0;i<json.LengthOfNamable();++i) {
        chararray k; json(i,&k);
        if(k.Count()<=3 || (k[0]!='s'&&k[0]!='i') || k[1]!='.' || !key(&k[2])) return false;
    }
    DOM::RemoveVariables(prefix+".");
    for(int i=0;i<json.LengthOfNamable();++i) {
        chararray k; const auto& item=json(i,&k);
        const auto path=prefix+"."+String(&k[2]);
        if(k[0]=='i')number(path,item.GetInt());
        else text(path,T::decoded(item.GetText()));
    }
    return true;
}
bool commit(const String& dir,const String& id,const String& zay,const String& dom,
            const String& beforeZ,const String& beforeD) {
    if(!F::folder(dir)||!AppSite::detail::validId(id)||!T::document(zay,dom))return false;
    const auto z=F::join(dir,"widget/"+id+".zay"), d=F::join(dir,"widget/"+id+".json");
    if(!z.Length() || !d.Length())return false;
    if(beforeZ.Length() ? readText(z)!=beforeZ : F::file(z))return false;
    if(beforeD.Length() ? readText(d)!=beforeD : F::file(d))return false;
    if(!F::write(z,zay))return false;
    const bool saved=F::write(d,dom);
    if(saved && AppSite::index(dir))return true;
    if(beforeZ.Length())F::write(z,beforeZ);
    else Platform::File::Remove(WString::FromChars(z));
    if(saved) {
        if(beforeD.Length())F::write(d,beforeD);
        else Platform::File::Remove(WString::FromChars(d));
    }
    return false;
}
} // namespace

bool GlueLocal::Register(ZaySon& zay,const ZayGlue::Bindings& ctx) {
    if(!ctx.host.IsAlive())return false;
    auto b=std::make_shared<Binding>();
    b->name=ctx.viewname; b->host=ctx.host; b->origin=cleanUrl(Asset::GetWebFilesUrl());
    b->init();
    auto bind=[&](chars name,int minCount,chars help,auto fn) {
        zay.AddGlue(name,ZAY_DECLARE_GLUE(p,b,minCount,fn) {
            auto hold=b;
            if(p.ParamCount()<minCount||!hold->allowed()) {ok(p,false);return;}
            fn(*hold,p);
        },help,"Local operations for trusted widgets");
    };
    zay.AddGlue("local_enabled",ZAY_DECLARE_GLUE(p,b){ok(p,b->allowed());},"","Check local capability grant");
    zay.AddGlue("local_access_state",ZAY_DECLARE_GLUE(p,b){
        if(p.CanReturn())p.Return(String::FromInteger(b->status()));
    },"","Local access: unavailable, ask or allowed");
    zay.AddGlue("local_access_origin",ZAY_DECLARE_GLUE(p,b){
        answer(p,b->current()?b->origin:String());
    },"","Current eligible site");
    zay.AddGlue("local_access",ZAY_DECLARE_GLUE(p,b){
        auto hold=b;
        const String requested=arg(p,1);
        if(p.ParamCount()!=2 || (requested!="1" && requested!="0")){ok(p,false);return;}
        const auto result=hold->change(arg(p,0),requested=="1");
        if(p.CanReturn())p.Return(String::FromInteger(result));
    },"[Language][Enable]","Request or revoke local access for this widget");
    bind("local_mount",1,"[Folder]",[](Binding& w,const P& p){
        auto root=F::join(arg(p,0),"",false);
        if(root.Length()<=3){answer(p,"");return;}
        w.root=root;w.statePath.Empty(); w.stateBytes.Empty(); w.syncName.Empty(); answer(p,root);
    });
    bind("local_mkdir",1,"[Path]#[Exclusive]",[](Binding& w,const P& p){
        ok(p,F::make(w.path(arg(p,0)),p.ParamCount()>1&&p.Param(1).ToInteger()!=0));
    });
    bind("local_folders",2,"[OutputDom][MarkerPath]",[](Binding& w,const P& p){
        auto out=w.dom(arg(p,0));if(!out.Length())return;
        DOM::RemoveVariables(out+".");int n=0;
        for(const auto& f:F::list(w.root)) {
            auto dir=w.path(f);
            if(!F::folder(dir)||!AppSite::detail::validId(f))continue;
            if(arg(p,1).Length()&&!F::file(F::join(dir,arg(p,1))))continue;
            text(out+"."+String::FromInteger(n++),f);
        }
        number(out+".count",n);
    });
    bind("local_dom_load",2,"[Path][Dom]",[](Binding& w,const P& p){
        const auto src=w.path(arg(p,0)); const String raw=readText(src);
        bool result=loadValues(w.dom(arg(p,1)),raw);
        if(result){w.statePath=src;w.stateBytes=raw;}
        ok(p,result);
    });
    bind("local_dom_save",2,"[Path][Dom]",[](Binding& w,const P& p){
        const auto dest=w.path(arg(p,0)), dom=w.dom(arg(p,1));
        if(!dest.Length()||!dom.Length()|| (w.statePath==dest ? readText(dest)!=w.stateBytes : F::file(dest))) {ok(p,false);return;}
        const String raw=saveValues(dom);
        const bool saved=raw.Length()&&F::write(dest,raw);
        if(saved){w.statePath=dest;w.stateBytes=raw;}
        ok(p,saved);
    });
    bind("local_read",2,"[Path][Comment]",[](Binding& w,const P& p){
        auto path=w.path(arg(p,0));const auto str=readText(path);
        ok(p,w.put(arg(p,1),str)&&F::file(path));
    });
    bind("local_write",2,"[Path][Comment]",[](Binding& w,const P& p){
        ok(p,w.dom(arg(p,1)).Length()&&F::write(w.path(arg(p,0)),w.memo(arg(p,1))));
    });
    // Compare raw editor comments. Solver text may have different escaping.
    bind("local_sync",2,"[Path][Comment]",[](Binding& w,const P& p){
        if(!w.dom(arg(p,1)).Length()) {ok(p,false);return;}
        const auto name=w.root+"/"+arg(p,0),raw=w.memo(arg(p,1));
        if(name==w.syncName&&raw==w.syncText) {ok(p,true);return;}
        bool saved=F::write(w.path(arg(p,0)),raw);
        if(saved){w.syncName=name;w.syncText=raw;}
        ok(p,saved);
    });
    bind("text_edit",2,"[Comment][Value]",[](Binding& w,const P& p){
        const auto dest=w.dom(arg(p,0));if(!dest.Length())return;
        DOM::SetComment(dest,arg(p,1));
        text(dest+".text",arg(p,1));
    });
    bind("local_write_text",2,"[Path][Text]",[](Binding& w,const P& p){
        w.syncName.Empty(); ok(p,F::write(w.path(arg(p,0)),arg(p,1)));
    });
    bind("local_import",2,"[OutputDom][RelativeStem]",[](Binding& w,const P& p){
        String absolute,shortName;
        auto out=w.dom(arg(p,0)); if(!out.Length())return;
        DOM::RemoveVariables(out+".");
        if(!Platform::Popup::FileDialog(DST_FileOpen,absolute,&shortName,"Open")||!w.allowed())return;
        if(!F::file(absolute))return;
        uint64 size=0;
        if(Platform::File::GetAttributes(WString::FromChars(absolute),&size)<0 || !size || size>8u*1024u*1024u)return;
        absolute.Replace('\\','/');
        auto i=absolute.Length(); while(i>0&&absolute[i-1]!='/')--i;
        shortName=absolute.Offset(i);
        String ext;
        for(chars e:{".png",".jpg",".jpeg",".webp",".zay",".json",".txt",".csv",".md",".cpp",".hpp",".html",".css",".js",".ts",".xml",".cs",".h"}) {
            const String type=e;
            if(shortName.Length()>type.Length()&&!shortName.Right(type.Length()).CompareNoCase(type)) {ext=e;break;}
        }
        if(!ext.Length())return;
        const auto rel=arg(p,1)+ext;
        if(!F::copy(absolute,w.path(rel)))return;
        text(out+".name",shortName);text(out+".path",rel);
        number(out+".image",ext==".png"||ext==".jpg"||ext==".jpeg"||ext==".webp");
        number(out+".ok",1);
    });
    bind("local_reveal",1,"[Path]",[](Binding& w,const P& p){
        auto dir=w.path(arg(p,0));
        if(!F::folder(dir)){ok(p,false);return;}
        if(dir.Left(3)=="Q:/")dir=dir.Offset(2);
        dir.Replace("%","%25").Replace("#","%23").Replace("?","%3F").Replace(" ","%20");
        ok(p,Platform::Utility::OpenWebPageWithQuery((dir.Left(1)=="/"?"file://":"file:///")+dir,"self"));
    });
    bind("asset_field",3,"[Comment][Asset][Key]#[Find][Replacement]",[](Binding& w,const P& p){
        const auto asset=arg(p,1);
        Context fields;
        if(asset.Left(7)!="widget/" || asset.Right(5)!=".json" || !AppSite::detail::relative(asset) ||
           !T::load(fields,String::FromAsset(asset))) {ok(p,false);return;}
        String value=T::decoded(fields(arg(p,2)).GetText());
        for(int i=3;i+1<p.ParamCount();i+=2) if(arg(p,i).Length())value.Replace(arg(p,i),arg(p,i+1));
        ok(p,w.put(arg(p,0),value)&&value.Length());
    });
    bind("text_join",2,"[Comment][CommentOrText...]",[](Binding& w,const P& p){
        String res;
        for(int i=1;i<p.ParamCount();++i){
            const auto v=arg(p,i);
            if(v=="@lf")res+='\n';
            else if(v.Left(3)=="@d.")res+=w.memo(v.Offset(1));
            else res+=v;
        }
        ok(p,w.put(arg(p,0),res));
    });
    bind("text_section",4,"[Comment][FromComment][Start][End]",[](Binding& w,const P& p){
        auto bytesText=T::between(w.memo(arg(p,1)),arg(p,2),arg(p,3));
        ok(p,w.put(arg(p,0),bytesText)&&bytesText.Length());
    });
    bind("text_field",3,"[OutputDom][FromComment][Key]",[](Binding& w,const P& p){
        auto dest=w.dom(arg(p,0));Context fields;
        if(!dest.Length()||!T::load(fields,w.memo(arg(p,1)))){ok(p,false);return;}
        auto value=T::decoded(fields(arg(p,2)).GetText());
        text(dest,value);DOM::SetComment(dest+".raw",value);ok(p,value.Length()>0);
    });
    bind("text_tags",4,"[OutputDom][Comment][Left][Right]",[](Binding& w,const P& p){
        auto out=w.dom(arg(p,0));
        if(!out.Length()||!arg(p,2).Length()||!arg(p,3).Length())return;
        DOM::RemoveVariables(out+".");int count=0;
        for(int id:T::tags(w.memo(arg(p,1)),arg(p,2)[0],arg(p,3)[0]))
            number(out+"."+String::FromInteger(count++),id);
        number(out+".count",count);
    });
    bind("text_lines",5,"[OutputDom][Start][Comment][Width][Type]",[](Binding& w,const P& p){
        auto out=w.dom(arg(p,0));if(!out.Length())return;
        int n=(int)p.Param(1).ToInteger();
        for(const auto& line:T::lines(w.memo(arg(p,2)),(int)p.Param(3).ToInteger())){
            const auto row=out+"."+String::FromInteger(n++)+".";
            text(row+"text",line);text(row+"type",arg(p,4));
        }
        if(p.CanReturn())p.Return(String::FromInteger(n));
    });
    bind("text_value",2,"[OutputDom][Comment]",[](Binding& w,const P& p){
        const auto out=w.dom(arg(p,0)); if(out.Length())text(out,w.memo(arg(p,1)));
    });
    bind("site_valid_id",1,"[Id]",[](Binding&,const P& p){
        ok(p,AppSite::detail::validId(arg(p,0)));
    });
    bind("text_present",1,"[Comment]",[](Binding& w,const P& p){
        ok(p,w.memo(arg(p,0)).Trim().Length()!=0);
    });
    bind("site_new",2,"[Path][Id]#[AssetPrefix][IconId]",[](Binding& w,const P& p){
        ok(p,AppSite::init(w.path(arg(p,0)),arg(p,1),arg(p,2),arg(p,3)));
    });
    bind("site_commit",4,"[Path][Id][WidgetComment][DomComment]#[OldWidget][OldDom]",[](Binding& w,const P& p){
        ok(p,commit(w.path(arg(p,0)),arg(p,1),w.memo(arg(p,2)),w.memo(arg(p,3)),w.memo(arg(p,4)),w.memo(arg(p,5))));
    });
    bind("site_snapshot",2,"[Source][Target]",[](Binding& w,const P& p){
        ok(p,AppSite::snapshot(w.path(arg(p,0)),w.path(arg(p,1))));
    });
    bind("site_publish",3,"[Source][Parent][Id]",[](Binding& w,const P& p){
        const auto source=w.path(arg(p,0)),id=arg(p,2);
        const auto dest=F::join(arg(p,1),id);
        ok(p,AppSite::detail::validId(id)&&dest.Length()&&source!=dest&&AppSite::snapshot(source,dest,F::folder(dest)));
    });
    // bx261218  Keep site_publish intact for older widgets.
    bind("site_destination",1,"[mode|path]",[](Binding& w,const P& p){
        answer(p,w.deployment.field(arg(p,0)));
    });
    bind("site_configure",2,"[local|ftp|sftp][Language]",[](Binding& w,const P& p){
        answer(p,w.deployment.configure(arg(p,0),arg(p,1),[&w](){return w.allowed();}));
    });
    bind("site_deploy",2,"[Id][Revision]",[](Binding& w,const P& p){
        answer(p,w.deployment.start(w.root,arg(p,0),arg(p,1)));
    });
    bind("site_deploy_poll",0,"",[](Binding& w,const P& p){
        answer(p,w.deployment.poll());
    });
    bind("site_deployed",1,"[Id]",[](Binding& w,const P& p){
        if(p.CanReturn())p.Return(w.deployment.revision(w.root,arg(p,0)));
    });
    bind("site_preview",2,"[Path][Id]",[](Binding& w,const P& p){
        ok(p,w.preview.open(w.path(arg(p,0)),arg(p,1)));
    });
    bind("site_preview_tick",0,"",[](Binding& w,const P& p){ok(p,w.preview.tick());});
    auto task=[&](chars name,chars action) {
        bind(name,1,"[ResultDom]#[PromptComment][ImageList]",[action,b](Binding& w,const P& p){
            const String out=w.dom(arg(p,0));
            if(!out.Length())return;
            if(String(action)=="status" && arg(p,1)=="cancel") {
                w.agent.call("cancel-status",out);
                return;
            }
            if(String(action)=="install") {
                if(arg(p,1).Length()==0 || DOM::GetValue(out+".busy").ToInteger()!=0)return;
                const String lang=arg(p,1);
                const String prompt=lang=="ko"?u8"npm으로 OpenAI Codex CLI를 현재 사용자용 폴더에 설치하고 실행할까요?":
                    lang=="ja"?u8"npm で OpenAI Codex CLI をユーザー専用フォルダーにインストールして起動しますか？":
                    "Install OpenAI Codex CLI in your user folder via npm and start it?";
                if(Platform::Popup::MessageDialog("OpenAI Codex CLI",prompt,DBT_YesNo)!=0 || !w.allowed())return;
            }
            std::vector<String> attachments;
            const String list=w.dom(arg(p,2));
            if(list.Length()){
                const int count=(int)DOM::GetValue(list+".count").ToInteger();
                if(count<0||count>5){number(out+".ok",0);number(out+".busy",0);text(out+".error","IMAGE_LIMIT");return;}
                for(int i=0;i<count;++i) {
                    auto path=w.path(DOM::GetValue(list+"."+String::FromInteger(i)).ToText());
                    if(!F::file(path)) {number(out+".ok",0);number(out+".busy",0);text(out+".error","MISSING_FILE");return;}
                    attachments.push_back(path);
                }
            }
            w.agent.call(action,out,w.memo(arg(p,1)),attachments);
            if(String(action)!="poll")AgentPump::instance().schedule(b);
        });
    };
    task("agent_status","status");task("agent_login","login");task("agent_logout","logout");
    task("agent_install","install");task("agent_generate","generate");task("agent_poll","poll");
    return true;
}
