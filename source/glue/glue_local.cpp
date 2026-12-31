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
    return F::read(path);
}

// One session per widget. The executable supplies its native operations.
// A URL identifies the session and its saved settings, never an app exception.
struct Binding {
    ZayGlue::Host host;
    String name, origin, root, statePath, stateBytes, syncName, syncText;
    AgentClient::Session agent;
    SiteDeploy::Session deployment;
    SiteDeploy::SecretEntry secret;
    SitePicker::Session picker;
    String formMode;
    AppPreview::Session preview;
    bool initialized=false, enabled=true;
    bool current() const {
        return initialized && host.IsAlive() && origin==cleanUrl(Asset::GetWebFilesUrl());
    }
    bool active() const { return enabled && current(); }
    String storagePath(const String& site) const {
        // Keep v0.7.0 deployment profiles and receipts in their original namespace.
        uint32 hash=2166136261u;
        for(int i=0;i<site.Length();++i)hash=(hash^uint08(site[i]))*16777619u;
        return F::join(Platform::File::RootForData(),
            "zay-local-"+name+"-"+String::FromInteger(hash)+".grant");
    }
    String storageKey(const String& site) const { return "v1\n"+name+"\n"+site+"\n"; }
    void init() {
        // Widget namespaces follow the deck format. Project creation has
        // its own shorter identifier limit and does not govern a running app.
        if(name.Length()>128 || !key(name) || name.Find(0,".")>=0)return;
        if(!host.IsAlive() || origin!=cleanUrl(Asset::GetWebFilesUrl()))return;
        // Hosts without a native service retain their built-in resources only.
        const auto native=host.Find<bool()>("local.available");
        if(native ? !(*native)() : origin.Length()!=0)return;
        initialized=true;
        // Keep deployment settings for shortcuts upgraded from HTTP to HTTPS.
        String profile=origin;
        if(origin.Left(8)=="https://") {
            const auto launch=cleanUrl(Platform::Utility::GetLaunchParameter("url").Trim());
            if(launch.Left(7)=="http://" && launch.Middle(7,launch.Length()-7)==origin.Middle(8,origin.Length()-8) &&
               F::file(storagePath(launch)+".deploy.json"))profile=launch;
        }
        deployment.init(storagePath(profile),storageKey(profile));
    }
    int status() const { return !current()?0:enabled?2:1; }
    // Compatibility for older widgets. This only changes their own session.
    int change(bool enable) {
        if(!current() || enabled==enable)return status();
        enabled=enable;
        if(!enabled) {
            root.Empty(); statePath.Empty(); stateBytes.Empty(); syncName.Empty(); syncText.Empty();
            secret.clear(); formMode.Empty(); picker=SitePicker::Session();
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
            if(!job->active()) { job->agent.reset(); changed=true; }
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

// BEGIN CREATE
// Older widgets made these directories before they could copy the site.
// Allow only that unfinished layout, with no user content or state marker.
bool emptyProjectShell(const String& dir,const String& guard) {
    using File=Platform::File;
    if(File::Search(dir,nullptr,nullptr,false)<0) return false;
    for(const auto& name:F::list(dir)) {
        if(name!=".genzay") return false;
        const auto priv=F::join(dir,name,false);
        if(!F::folder(priv) || File::Search(priv,nullptr,nullptr,false)<0) return false;
        for(const auto& part:F::list(priv)) {
            const auto path=F::join(priv,part,false);
            if(part=="web.config") {
                uint64 size=0;
                if(!F::file(path) || File::GetAttributes(WString::FromChars(path),&size)<0
                    || size!=uint64(guard.Length()) || F::read(path)!=guard) return false;
            } else if((part!="revisions" && part!="references") || !F::folder(path)
                || File::Search(path,nullptr,nullptr,false)!=0) return false;
        }
    }
    return true;
}

// The widget supplies the seed and initial book. Keep the old session until
// the new R0, its index and the final marker have all been written and read.
String createProject(AppSite::detail::Install& tx,const String& root,const String& id,
                     const String& icon,const String& lang,const String& base,
                     const String& guard,const String& zay,const String& dom,
                     const String& state,String& failedPath) {
    if(!AppSite::detail::validId(id) || !F::folder(root)) return "invalid";
    const auto dir=F::join(root,id);
    if(!dir) return "invalid";
    if(F::file(dir)) return "conflict";
    if(F::folder(dir)) {
        if(F::file(F::join(dir,".genzay/state.json",false))) return "exists";
        if(!emptyProjectShell(dir,guard)) return "conflict";
    }
    if(!guard || !state || state=="{}" || !T::document(zay,dom)) return "template";
    failedPath=id;
    if(!tx.make(dir)) return "write";
    for(chars part:{".genzay",".genzay/revisions",".genzay/references"}) {
        failedPath=part;
        if(!tx.make(F::join(dir,part))) return "write";
    }
    failedPath=".genzay/web.config";
    const auto config=F::join(dir,failedPath);
    if(F::file(config)) { if(F::read(config)!=guard) return "conflict"; }
    else if(!tx.save(config,guard)) return "write";
    if(!AppSite::initInto(tx,dir,id,"",icon)) {
        failedPath=tx.failedPath;
        return tx.error.Length()?tx.error:String("init");
    }
    failedPath.Empty();
    const auto meta=String("{\"lang\":")+T::quoted(lang)+"}";
    if(!commit(dir,id,zay,dom,"","","0",meta,base)) return "commit";
    tx.files.push_back(F::join(dir,"widget/"+id+".zay",false));
    tx.files.push_back(F::join(dir,"widget/"+id+".json",false));
    tx.files.push_back(F::join(dir,"zayapp_index.json",false));
    if(!AppSite::snapshot(dir,F::join(dir,".genzay/revisions/0"),false,&tx)) return "snapshot";
    const auto marker=F::join(dir,".genzay/state.json");
    if(!tx.save(marker,state) || F::read(marker)!=state) return "state";
    return "ok";
}
// END CREATE
} // namespace

bool GlueLocal::Register(ZaySon& zay,const ZayGlue::Bindings& ctx) {
    if(!ctx.host.IsAlive())return false;
    auto b=std::make_shared<Binding>();
    b->name=ctx.viewname; b->host=ctx.host; b->origin=cleanUrl(Asset::GetWebFilesUrl());
    b->init();
    auto add=[&](chars name,int minCount,chars help,auto fn,bool needsFiles) {
        zay.AddGlue(name,ZAY_DECLARE_GLUE(p,b,minCount,fn,needsFiles) {
            auto hold=b;
            if(p.ParamCount()<minCount || !(needsFiles?hold->active():hold->host.IsAlive())) {ok(p,false);return;}
            fn(*hold,p);
        },help,"Local operations for this widget");
    };
    auto bind=[&](chars name,int count,chars help,auto fn){add(name,count,help,fn,true);};
    auto bindText=[&](chars name,int count,chars help,auto fn){add(name,count,help,fn,false);};
    zay.AddGlue("local_enabled",ZAY_DECLARE_GLUE(p,b){ok(p,b->active());},"","Check the local session");
    zay.AddGlue("local_access_state",ZAY_DECLARE_GLUE(p,b){
        if(p.CanReturn())p.Return(String::FromInteger(b->status()));
    },"","Local session: 0 unavailable, 1 inactive, 2 active");
    zay.AddGlue("local_access_origin",ZAY_DECLARE_GLUE(p,b){
        answer(p,b->current()?b->origin:String());
    },"","Current session address");
    zay.AddGlue("local_access",ZAY_DECLARE_GLUE(p,b){
        auto hold=b;
        const String requested=arg(p,1);
        if(p.ParamCount()!=2 || (requested!="1" && requested!="0")){ok(p,false);return;}
        const auto result=hold->change(requested=="1");
        if(p.CanReturn())p.Return(String::FromInteger(result));
    },"[Language][Enable]","Enable or stop this widget session (language retained for compatibility)");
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
        const auto path=w.path(arg(p,0));
        bool success=false;
        const auto str=F::readChecked(path,success);
        ok(p,success && w.put(arg(p,1),str));
    });
    bind("local_write",2,"[Path][Comment]",[](Binding& w,const P& p){
        ok(p,w.dom(arg(p,1)).Length()&&F::write(w.path(arg(p,0)),w.memo(arg(p,1))));
    });
    // Compare raw editor comments. Solver text may have different escaping.
    bind("local_sync",2,"[Path][Comment]",[](Binding& w,const P& p){
        if(!w.dom(arg(p,1)).Length()) {ok(p,false);return;}
        const auto name=w.path(arg(p,0)),raw=w.memo(arg(p,1));
        if(!name.Length()){ok(p,false);return;}
        if(name==w.syncName && raw==w.syncText && F::file(name)) {
            bool read=false;
            const auto current=F::readChecked(name,read);
            if(!read || current==raw){ok(p,read);return;}
        }
        const bool saved=F::write(name,raw);
        if(saved){w.syncName=name;w.syncText=raw;}
        ok(p,saved);
    });
    bindText("text_edit",2,"[Comment][Value]",[](Binding& w,const P& p){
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
        if(!Platform::Popup::FileDialog(DST_FileOpen,absolute,&shortName,"Open")||!w.active())return;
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
    //bx261219  The widget renders the picker. Input fields pass comment keys,
    // and the selected source for site_import stays within this Binding.
    bind("site_picker",3,"[OutputDom][Action][InitialFolder|EditComment|Row]",[](Binding& w,const P& p){
        const auto out=w.dom(arg(p,0)), cmd=arg(p,1);
        if(!out.Length()){answer(p,"invalid");return;}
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
        if(!out.Length())return;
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
        answer(p,w.root);
    });
    bindText("site_text",1,"[Dom]#[LiteralValue]",[](Binding& w,const P& p){
        const auto field=w.dom(arg(p,0));
        if(!field.Length()){answer(p,"");return;}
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
    bindText("text_join",2,"[Comment][CommentOrText...]",[](Binding& w,const P& p){
        String res;
        for(int i=1;i<p.ParamCount();++i){
            const auto v=arg(p,i);
            if(v=="@lf")res+='\n';
            else if(v.Left(3)=="@d.")res+=w.memo(v.Offset(1));
            else res+=v;
        }
        ok(p,w.put(arg(p,0),res));
    });
    bindText("text_section",4,"[Comment][FromComment][Start][End]",[](Binding& w,const P& p){
        auto bytesText=T::between(w.memo(arg(p,1)),arg(p,2),arg(p,3));
        ok(p,w.put(arg(p,0),bytesText)&&bytesText.Length());
    });
    bindText("text_field",3,"[OutputDom][FromComment][Key]",[](Binding& w,const P& p){
        auto dest=w.dom(arg(p,0));Context fields;
        if(!dest.Length()||!T::load(fields,w.memo(arg(p,1)))){ok(p,false);return;}
        auto value=T::decoded(fields(arg(p,2)).GetText());
        text(dest,value);DOM::SetComment(dest+".raw",value);ok(p,value.Length()>0);
    });
    bindText("text_tags",4,"[OutputDom][Comment][Left][Right]",[](Binding& w,const P& p){
        auto out=w.dom(arg(p,0));
        if(!out.Length()||!arg(p,2).Length()||!arg(p,3).Length())return;
        DOM::RemoveVariables(out+".");int count=0;
        for(int id:T::tags(w.memo(arg(p,1)),arg(p,2)[0],arg(p,3)[0]))
            number(out+"."+String::FromInteger(count++),id);
        number(out+".count",count);
    });
    bindText("text_lines",5,"[OutputDom][Start][Comment][Width][Type]",[](Binding& w,const P& p){
        auto out=w.dom(arg(p,0));if(!out.Length())return;
        int n=(int)p.Param(1).ToInteger();
        for(const auto& line:T::lines(w.memo(arg(p,2)),(int)p.Param(3).ToInteger())){
            const auto row=out+"."+String::FromInteger(n++)+".";
            text(row+"text",line);text(row+"type",arg(p,4));
        }
        if(p.CanReturn())p.Return(String::FromInteger(n));
    });
    bindText("text_value",2,"[OutputDom][Comment]",[](Binding& w,const P& p){
        const auto out=w.dom(arg(p,0)); if(out.Length())text(out,w.memo(arg(p,1)));
    });
    bindText("site_valid_id",1,"[Id]#[create]",[](Binding& w,const P& p){
        const auto id=arg(p,0);
        ok(p,AppSite::detail::validId(id));
    });
    bindText("text_present",1,"[Comment]",[](Binding& w,const P& p){
        ok(p,w.memo(arg(p,0)).Trim().Length()!=0);
    });
    bind("site_new",2,"[Path][Id]#[AssetPrefix][IconId]",[](Binding& w,const P& p){
        const auto id=arg(p,1);
        ok(p,AppSite::init(w.path(arg(p,0)),id,arg(p,2),arg(p,3)));
    });
    bind("site_commit",4,"[Path][Id][WidgetComment][DomComment]#[OldWidget][OldDom][Meta][Revision][Language]",[](Binding& w,const P& p){
        const String rev=p.ParamCount()==4?String("0"):arg(p,7);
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
    bindText("site_configure",2,"[Deprecated][Language]",[](Binding&,const P& p){answer(p,"version");});
    //bx261219 Extend an existing binding so older hosts can still load the widget.
    bindText("site_inputs",0,"#[Operation][Id][Output|Revision][Request|Meta]",[](Binding& w,const P& p){
        const auto op=arg(p,0),id=arg(p,1);
        if(!op.Length())ok(p,true);
        else if(!w.active()) {ok(p,false);return;}
        else if(op=="brain")answer(p,SiteBrain::enabled(w.root)?"local-v1":"off");
        else if(op=="project.v1") ok(p,true);
        else if(op=="project.create") {
            // [Id][Seed DOM][Live DOM][Language][Source icon]
            const auto seed=w.dom(arg(p,2)), book=w.dom(arg(p,3));
            if(!seed || !book || !w.root || p.ParamCount()!=6) {answer(p,"invalid");return;}
            const auto state=saveValues(seed+".book");
            AppSite::detail::Install tx;
            String failedPath;
            const auto result=createProject(tx,w.root,id,arg(p,5),arg(p,4),w.deployment.field("url"),
                DOM::GetComment(seed+".guard"),DOM::GetComment(seed+".starter_zay"),
                DOM::GetComment(seed+".starter_dom"),state,failedPath);
            text(seed+".path",failedPath);
            if(result!="ok") {answer(p,result);return;}
            const auto marker=w.path(id+"/.genzay/state.json");
            if(!marker || !loadValues(book,state)) {answer(p,"state");return;}
            w.statePath=marker; w.stateBytes=state; w.syncName.Empty(); w.syncText.Empty();
            tx.done=true;
            answer(p,"ok");
        }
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
        answer(p,w.deployment.profile(arg(p,0),arg(p,1)));
    });
    bind("site_folder",1,"[Parent]",[](Binding& w,const P& p){
        const auto parent=arg(p,0);
        if(!w.picker.canSelect() || w.picker.path()!=parent) {answer(p,"invalid");return;}
        answer(p,w.deployment.configureLocal(parent));
    });
    //bx261219 GitHub uses the same masked editor and poll loop as remote deployment.
    bind("site_form",2,"[open|save|cancel|clear|test][ftp|sftp|github]",[](Binding& w,const P& p){
        const auto op=arg(p,0), mode=arg(p,1);
        const bool github=mode=="github";
        if(mode!="ftp" && mode!="sftp" && !github){answer(p,"invalid");return;}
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
            if(p.ParamCount()==1 && b->active() && b->formMode.Length()) {
                const String ui=b->name+".gz_secret";
                const bool focus=(panel.state(ui)&PS_Captured)!=0;
                ZAY_INNER_UI_SCISSOR(panel,0,ui,ZAY_GESTURE_VNTXY(v,n,t,x,y,b) {
                    if(!b->active() || !b->formMode.Length())return;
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
    // widget path, prompt or DOM result. Local file access still requires active().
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
            if(!p.ParamCount() || !w.active()) {ok(p,false);return;}
            const String out=w.dom(arg(p,0));
            if(!out.Length())return;
            if(String(action)=="status" && arg(p,1)=="cancel") {
                w.agent.call("cancel-status",out);
                return;
            }
            if(String(action)=="install" && !w.origin.Length()) {
                if(DOM::GetValue(out+".busy").ToInteger()!=0)return;
            } else if(inlineInstall) {
                if(out!=w.name+".agent" || arg(p,1)!="confirmed" ||
                    DOM::GetValue(out+".busy").ToInteger()!=0)return;
                auto state=DOM::GetValue(out+".state").ToText();
                if(state!="missing" && state!="installerror")return;
            } else if(String(action)=="install") {
                if(arg(p,1).Length()==0 || DOM::GetValue(out+".busy").ToInteger()!=0)return;
                if(!w.active())return;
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
