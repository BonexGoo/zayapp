#include <boss.hpp>
#include "glue_local.hpp"
#include "glue_files_local.hpp"
#include "glue_appsite.hpp"
#include "glue_site_brain.hpp"
#include "glue_site_page.hpp"
#include "glue_preview.hpp"
#include "glue_text.hpp"
#include "glue_agent.hpp"
#include "glue_deploy.hpp" //bx261218
#include "glue_site_picker.hpp"
#include "glue_site_secret.hpp"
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
    SiteDeploy::SecretEntry secret;
    SitePicker::Session picker;
    String formMode;
    AppPreview::Session preview;
    bool eligible=false, granted=false, asking=false;
    bool current() const {
        return eligible && host.IsAlive() && origin==cleanUrl(Asset::GetWebFilesUrl());
    }
    bool allowed() const { return granted && current(); }
    String storagePath(const String& site) const {
        // Keep v0.7.0 deployment profiles and receipts in their original namespace.
        uint32 hash=2166136261u;
        for(int i=0;i<site.Length();++i)hash=(hash^uint08(site[i]))*16777619u;
        return F::join(Platform::File::RootForData(),
            "zay-local-"+name+"-"+String::FromInteger(hash)+".grant");
    }
    String storageKey(const String& site) const { return "v1\n"+name+"\n"+site+"\n"; }
    void init() {
        //bx261219  GenZay is a desktop tool. Decide once from the native
        // widget identity and the actual asset URL, never from a DOM field.
        if(Platform::Utility::GetLaunchParameter("preview").Length() ||
            !AppSite::detail::validId(name))return;
        const bool desktop=name=="genzay";
        const bool published=desktop && origin=="https://zaystart.com/genzay";
        const bool loopback=local(origin);
        eligible=published || loopback;
        if(!current())return;
        if(desktop && (published || origin.Right(7)=="/genzay")) {
            // The old HTTP shortcut now downloads via HTTPS. Preserve its
            // separate saved destination, without trusting HTTP assets.
            String profile=origin;
            if(published) {
                const auto launch=cleanUrl(Platform::Utility::GetLaunchParameter("url").Trim());
                if(launch=="http://zaystart.com/genzay")profile=launch;
            }
            deployment.init(storagePath(profile),storageKey(profile));
            granted=true;
            return;
        }
        // Other widgets keep their existing opt-in semantics.
        const auto file=storagePath(origin);
        deployment.init(file,storageKey(origin));
        granted=file.Length() && readText(file)==storageKey(origin);
    }
    int status() const { return !current()?0:granted?2:1; }
    int change(const String& lang,bool enable) {
        // Even cached GenZay widgets calling local_access() cannot prompt.
        if(name=="genzay" || !current() || asking || granted==enable)return status();
        const auto file=storagePath(origin);
        if(!file.Length())return 3;
        if(enable) {
            const String title=lang=="ko"?u8"로컬 작업 허용":lang=="ja"?u8"ローカル作業の許可":"Allow local access";
            const String question=lang=="ko"?u8"이 위젯이 로컬 파일을 읽고 쓰고, 로컬 AI 서비스를 시작하고 연결하도록 허용할까요?\n신뢰하는 사이트만 허용하세요. 이 주소의 선택을 기억합니다. 배포 대상은 설정에서 지정합니다.":
                lang=="ja"?u8"このウィジェットにローカルファイルの読み書きとローカル AI サービスの起動と接続を許可しますか？\n信頼できるサイトにのみ許可してください。このアドレスの選択を記憶します。":
                "Allow this widget to read and write local files and start or connect to local AI services?\nOnly allow sites you trust. Your choice is remembered for this address.";
            asking=true;
            const auto result=Platform::Popup::MessageDialog(title,origin+"\n"+name+"\n\n"+question,DBT_YesNo);
            asking=false;
            if(!current())return 0;
            if(result!=0)return result==1?4:0;
            if(!F::write(file,storageKey(origin)) || readText(file)!=storageKey(origin))return 3;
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
            const String& beforeZ,const String& beforeD,
            const String& rev=String(),const String& meta=String(),const String& base=String()) {
    if(!F::folder(dir)||!AppSite::detail::validId(id)||!T::document(zay,dom))return false;
    const auto z=F::join(dir,"widget/"+id+".zay"), d=F::join(dir,"widget/"+id+".json");
    if(!z.Length() || !d.Length())return false;
    if(beforeZ.Length() ? readText(z)!=beforeZ : F::file(z))return false;
    if(beforeD.Length() ? readText(d)!=beforeD : F::file(d))return false;
    //bx261219 Save the public description with the same revision as the widget.
    // Keep an unmarked hand-written page intact, including on failed saves.
    String path,oldPage,page;
    bool existed=false;
    if(rev.Length()) {
        if(!SiteDeploy::revisionId(rev))return false;
        path=F::join(dir,"index.html");
        if(!path.Length() || F::folder(path))return false;
        existed=F::file(path);
        if(existed)oldPage=readText(path);
        if(!existed || SitePage::managed(oldPage,id)) {
            page=SitePage::render(id,rev,meta,dom,base);
            if(!page.Length())return false;
        }
    }
    if(!F::write(z,zay))return false;
    const bool saved=F::write(d,dom);
    const bool updated=saved && page.Length() && F::write(path,page);
    if(saved && (!page.Length() || updated) && AppSite::index(dir))return true;
    if(updated) {
        if(existed)F::write(path,oldPage);
        else Platform::File::Remove(WString::FromChars(path));
    }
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
        if(w.name=="genzay")return; // Old widgets must not invoke system dialogs.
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
    //bx261219  GenZay renders the picker. Input fields pass comment keys,
    // and the selected source for site_import stays within this Binding.
    bind("site_picker",3,"[OutputDom][Action][InitialFolder|EditComment|Row]",[](Binding& w,const P& p){
        const auto out=w.dom(arg(p,0)), cmd=arg(p,1);
        if(w.name!="genzay" || !out.Length()){answer(p,"invalid");return;}
        if(cmd=="changed") {
            const auto input=w.memo(arg(p,2));
            ok(p,input!=w.picker.path());
            return;
        }
        const auto value=(cmd=="go" || cmd=="mkdir")?w.memo(arg(p,2)):arg(p,2);
        const auto fallback=cmd=="deploy"?w.deployment.profile("local","parent"):w.root;
        auto& picker=w.picker;
        const auto result=picker.action(cmd,value,fallback);
        DOM::RemoveVariables(out+".");
        if(cmd!="cancel") {
            text(out+".path",picker.path());text(out+".file",picker.file());
            number(out+".count",picker.visible());number(out+".page",picker.page());
            number(out+".pages",picker.pages());number(out+".canselect",picker.canSelect());
            number(out+".ok",result=="ok");number(out+".cancelled",0);
            for(int i=0;i<picker.visible();++i) {
                const auto row=out+"."+String::FromInteger(i);
                text(row+".name",picker.name(i));number(row+".dir",picker.isFolder(i));
            }
        }
        answer(p,result);
    });
    bind("site_import",2,"[OutputDom][ReferenceStem]",[](Binding& w,const P& p){
        const auto out=w.dom(arg(p,0)), stem=arg(p,1);
        if(w.name!="genzay" || !out.Length())return;
        DOM::RemoveVariables(out+".");
        const int slash=stem.Find(0,"/");
        const String marker="/.genzay/references/";
        if(slash<=0 || !AppSite::detail::validId(stem.Left(slash)) ||
            stem.Find(slash,marker)!=slash || stem.Length()<=slash+marker.Length())return;
        for(int i=slash+marker.Length();i<stem.Length();++i)if(stem[i]<'0'||stem[i]>'9')return;
        const auto name=w.picker.file(), ext=SitePicker::extension(name), rel=stem+ext;
        if(!ext.Length() || !w.picker.importFile(w.path(rel)))return;
        text(out+".name",name);text(out+".path",rel);
        number(out+".image",ext==".png"||ext==".jpg"||ext==".jpeg"||ext==".webp");
        number(out+".ok",1);
    });
    // Preserve literal paths and filenames. Generic setvalue and direct
    // variable-to-variable assignment reparse strings as Solver formulas.
    bind("site_path",0,"",[](Binding& w,const P& p){
        answer(p,w.name=="genzay"?w.root:String());
    });
    bind("site_text",1,"[Dom]#[LiteralValue]",[](Binding& w,const P& p){
        const auto field=w.dom(arg(p,0));
        if(w.name!="genzay" || !field.Length()){answer(p,"");return;}
        if(p.ParamCount()==1)answer(p,DOM::ExistVariable(field)?DOM::GetValue(field).ToText():String());
        else text(field,arg(p,1));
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
    bind("site_valid_id",1,"[Id]#[create]",[](Binding& w,const P& p){
        const auto id=arg(p,0);
        ok(p,w.name=="genzay" && arg(p,1)=="create"?SiteBrain::detail::project(id):AppSite::detail::validId(id));
    });
    bind("text_present",1,"[Comment]",[](Binding& w,const P& p){
        ok(p,w.memo(arg(p,0)).Trim().Length()!=0);
    });
    bind("site_new",2,"[Path][Id]#[AssetPrefix][IconId]",[](Binding& w,const P& p){
        const auto id=arg(p,1);
        if(w.name=="genzay" && !SiteBrain::detail::project(id)){ok(p,false);return;}
        ok(p,AppSite::init(w.path(arg(p,0)),id,arg(p,2),arg(p,3)));
    });
    bind("site_commit",4,"[Path][Id][WidgetComment][DomComment]#[OldWidget][OldDom][Meta][Revision][Language]",[](Binding& w,const P& p){
        String rev;
        if(w.name=="genzay")rev=p.ParamCount()==4?String("0"):arg(p,7);
        const auto meta=rev=="0"?String("{\"lang\":")+T::quoted(arg(p,8))+"}":w.memo(arg(p,6));
        ok(p,commit(w.path(arg(p,0)),arg(p,1),w.memo(arg(p,2)),w.memo(arg(p,3)),w.memo(arg(p,4)),w.memo(arg(p,5)),
            rev,meta,w.deployment.field("url")));
    });
    bind("site_snapshot",2,"[Source][Target]",[](Binding& w,const P& p){
        ok(p,AppSite::snapshot(w.path(arg(p,0)),w.path(arg(p,1))));
    });
    bind("site_publish",3,"[Source][Parent][Id]",[](Binding& w,const P& p){
        const auto source=w.path(arg(p,0)),id=arg(p,2);
        const auto dest=F::join(arg(p,1),id);
        ok(p,AppSite::detail::validId(id)&&dest.Length()&&source!=dest&&AppSite::snapshot(source,dest,F::folder(dest)));
    });
    //bx261218  Keep site_publish intact for older widgets.
    bind("site_destination",1,"[mode|path|url|r0|github]",[](Binding& w,const P& p){
        answer(p,w.deployment.field(arg(p,0)));
    });
    //bx261219  File and connection editors are rendered in the widget.
    // A cached legacy widget cannot reopen the old platform configuration UI.
    bind("site_configure",2,"[Deprecated][Language]",[](Binding&,const P& p){answer(p,"version");});
    //bx261219 Extend an existing binding so older hosts can still load the widget.
    bind("site_inputs",0,"#[Operation][Id][Output|Revision][Request|Meta]",[](Binding& w,const P& p){
        if(w.name!="genzay"){ok(p,false);return;}
        const auto op=arg(p,0),id=arg(p,1);
        if(!op.Length())ok(p,true);
        else if(op=="brain")answer(p,SiteBrain::enabled(w.root)?"local-v1":"off");
        else if(op=="brain.recall") {
            ok(p,w.put(arg(p,2),SiteBrain::recall(w.root,id,w.memo(arg(p,3)))));
        } else if(op=="brain.remember") {
            const auto rev=arg(p,2);
            ok(p,SiteBrain::detail::project(id) && SiteDeploy::revisionId(rev)
                && F::file(w.path(id+"/.genzay/revisions/"+rev+"/widget/"+id+".zay"))
                && SiteBrain::remember(w.root,id,rev,w.memo(arg(p,3))));
        } else if(op=="share.copy") {
            const auto url=SitePage::shareUrl(id,w.deployment.field("url"));
            if(w.deployment.field("mode")!="github" || !url.Length()){answer(p,"no_url");return;}
            Platform::Utility::SendToTextClipboard(url);
            answer(p,Platform::Utility::RecvFromTextClipboard()==url?"copied":"failed");
        } else ok(p,false);
    });
    bind("site_profile",2,"[Mode][Field]",[](Binding& w,const P& p){
        if(w.name=="genzay")answer(p,w.deployment.profile(arg(p,0),arg(p,1)));
    });
    bind("site_folder",1,"[Parent]",[](Binding& w,const P& p){
        const auto parent=arg(p,0);
        if(w.name!="genzay" || !w.picker.canSelect() || w.picker.path()!=parent) {answer(p,"invalid");return;}
        answer(p,w.deployment.configureLocal(parent));
    });
    //bx261219 GitHub uses the same masked editor and poll loop as remote deployment.
    bind("site_form",2,"[open|save|cancel|clear|test][ftp|sftp|github]",[](Binding& w,const P& p){
        const auto op=arg(p,0), mode=arg(p,1);
        const bool github=mode=="github";
        if(w.name!="genzay" || (mode!="ftp" && mode!="sftp" && !github)){answer(p,"invalid");return;}
        const String prefix=w.name+".transfer.";
        auto reset=[&](){
            w.secret.clear();
            w.formMode.Empty();
            DOM::RemoveVariables(prefix);
        };
        if(op=="cancel"){reset();answer(p,"cancel");return;}
        if(op=="open"){
            reset();w.formMode=mode;
            if(github) {
                for(chars key:{"owner","repo","branch","parent","url"})
                    DOM::SetComment(prefix+key,w.deployment.profile(mode,key));
            } else {
                for(chars key:{"host","port","user","parent","fingerprint"})
                    DOM::SetComment(prefix+key,w.deployment.profile(mode,key));
            }
            answer(p,"ok");return;
        }
        if(mode!=w.formMode){answer(p,"invalid");return;}
        if(op=="clear"){w.secret.clear();answer(p,"ok");return;}
        if(op!="save" && !(github && op=="test")){answer(p,"invalid");return;}
        if(w.secret.invalid()){answer(p,github?"ghtoken":"badsecret");return;}
        if(github) {
            FileSystem::GitHubSite site;
            site.owner=(chars)DOM::GetComment(prefix+"owner").Trim();
            site.repo=(chars)DOM::GetComment(prefix+"repo").Trim();
            site.branchName=(chars)DOM::GetComment(prefix+"branch").Trim();
            site.parent=(chars)DOM::GetComment(prefix+"parent").Trim();
            site.url=(chars)DOM::GetComment(prefix+"url").Trim();
            const auto result=w.deployment.configureGitHub(site,w.secret.bytes(),op=="test");
            if(result=="ok")reset();
            answer(p,result);return;
        }
        // edit_box DualSave is off. Read raw comments to preserve quotes and
        // UTF-8 without evaluating them as Solver expressions.
        FileSystem::RemoteSite site;
        site.host=(chars)DOM::GetComment(prefix+"host").Trim();
        site.port=(chars)DOM::GetComment(prefix+"port").Trim();
        site.user=(chars)DOM::GetComment(prefix+"user");
        site.parent=(chars)DOM::GetComment(prefix+"parent").Trim();
        site.fingerprint=(chars)DOM::GetComment(prefix+"fingerprint").Trim();
        const auto result=w.deployment.configureRemote(mode,site,w.secret.bytes());
        if(result=="ok")reset();
        answer(p,result);
    });

    // A BOSS component with its own capture, no OS controls. The generic
    // edit_box has a clipboard-copy path and stores its text in the document.
    zay.AddComponent(ZayExtend::ComponentType::ContentWithParameter,"site_password",
        ZAY_DECLARE_COMPONENT(panel,p,b) {
            if(p.ParamCount()==1 && b->name=="genzay" && b->allowed() && b->formMode.Length()) {
                const String ui=b->name+".gz_secret";
                const bool focus=(panel.state(ui)&PS_Captured)!=0;
                ZAY_INNER_UI_SCISSOR(panel,0,ui,ZAY_GESTURE_VNTXY(v,n,t,x,y,b) {
                    if(!b->allowed() || !b->formMode.Length())return;
                    if(t==GT_Pressed)v->setCapture(n);
                    else if(t==GT_KeyPressed) {
                        if(y==13 || y==27 || x==16777216 || x==16777220 || x==16777221)
                            v->clearCapture();
                        else if((x==113 && !y) || x==16777265 || y==22) {
                            const auto str=Platform::Utility::RecvFromTextClipboard();
                            b->secret.insert(std::string_view((chars)str,str.Length()));
                        } else b->secret.key(x,y);
                    } else return;
                    v->invalidate();
                }) {
                    if(!focus && b->secret.empty()) {
                        ZAY_RGBA(panel,113,127,145,255)
                            panel.text(p.Param(0).ToText(),UIFA_LeftMiddle,UIFE_Right);
                    } else {
                        const auto label=b->secret.mask(focus);
                        panel.text(label.c_str(),UIFA_LeftMiddle,UIFE_Left);
                    }
                }
            }
            return panel._push_pass();
        },"[Placeholder]","Masked deployment password");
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
    //bx261221 A capture source is native and scoped to this widget. It accepts no
    // widget path, prompt or DOM result. Local file access still requires allowed().
    AgentClient::CaptureCall capture;
    if(auto slot=ctx.host.Find<AgentClient::CaptureCall&()>("agent.capture."+ctx.viewname))
        capture=(*slot)();
    auto task=[&](chars name,chars action) {
        const bool inlineInstall=String(name)=="site_install";
        zay.AddGlue(name,ZAY_DECLARE_GLUE(p,b,inlineInstall,action,capture) {
            Binding& w=*b;
            if(p.ParamCount()==1 && arg(p,0)=="@capture") {
                const String op=action;
                const bool supported=op=="status" || op=="login" || op=="generate" || op=="poll";
                ok(p,supported && capture && w.host.IsAlive() && w.origin==cleanUrl(Asset::GetWebFilesUrl()) &&
                    capture(action,std::shared_ptr<AgentClient::Session>(b,&w.agent)));
                return;
            }
            if(!p.ParamCount() || !w.allowed()) {ok(p,false);return;}
            const String out=w.dom(arg(p,0));
            if(!out.Length())return;
            if(String(action)=="status" && arg(p,1)=="cancel") {
                w.agent.call("cancel-status",out);
                return;
            }
            if(inlineInstall) {
                // Only the GenZay account page has this explicit, in-widget confirmation.
                if(w.name!="genzay" || out!="genzay.agent" || arg(p,1)!="confirmed" ||
                    DOM::GetValue(out+".busy").ToInteger()!=0)return;
                auto state=DOM::GetValue(out+".state").ToText();
                if(state!="missing" && state!="installerror")return;
            } else if(String(action)=="install") {
                if(w.name=="genzay")return;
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
        },"[ResultDom]#[PromptComment][ImageList]","Agent operations");
    };
    task("agent_status","status");task("agent_login","login");task("agent_logout","logout");
    task("site_install","install");
    task("agent_install","install");task("agent_generate","generate");task("agent_poll","poll");
    return true;
}
