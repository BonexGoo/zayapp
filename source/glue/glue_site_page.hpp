#pragma once
#include "glue_appsite.hpp"
#include "glue_site_template.hpp"

//bx261219 A revision owns its public description. Deployment resolves only
// the public URL and icon, without reading conversations, notes or settings.
namespace SitePage {
using BOSS::String;
namespace detail {
using BOSS::Context;
using GlueText::detail::bytesOf;
using GlueText::detail::str;
using View=std::string_view;
using Text=std::string;
constexpr View marker="<!-- GenZay:page-v1 -->";
constexpr View prefix="<!-- GenZay:public ";
constexpr View hex="0123456789ABCDEF";

inline bool digit(char c) { return '0'<=c && c<='9'; }
inline bool valid(const String& id,View rev) {
    return AppSite::detail::validId(id) && !rev.empty() && rev.size()<=9
        && (rev.size()==1 || rev.front()!='0') && std::all_of(rev.begin(),rev.end(),digit);
}
inline Text escaped(View value) {
    Text out;
    for(char c:value) switch(c) {
        case '&':out+="&amp;";break;
        case '<':out+="&lt;";break;
        case '>':out+="&gt;";break;
        case '"':out+="&quot;";break;
        case '\'':out+="&#39;";break;
        default:out+=c;
    }
    return out;
}
inline bool alnum(char c) {
    return digit(c) || ('a'<=c && c<='z') || ('A'<=c && c<='Z');
}
inline Text encoded(View value,bool path=false) {
    Text out;
    for(unsigned char c:value) {
        if(alnum(c) || c=='-' || c=='_' || c=='.' || c=='~' || (path && c=='/')) out+=char(c);
        else { out+='%'; out+=hex[c>>4]; out+=hex[c&15]; }
    }
    return out;
}
// The GitHub profile already validates its service URL. Accept only the
// public HTTP/HTTPS origin and path here. Never add a repository or upload path.
inline Text siteUrl(View base,const Text& id) {
    const auto head=base.substr(0,8)=="https://"?8u:base.substr(0,7)=="http://"?7u:0u;
    if(!head || base.size()>2048 || base.find("//",head)!=base.npos) return {};
    const auto slash=base.find('/',head);
    const auto authority=base.substr(head,slash-head);
    const auto colon=authority.find(':');
    const auto host=authority.substr(0,colon);
    if(host.empty() || host.size()>253 || !alnum(host.front()) || !alnum(host.back())
        || host.find("..")!=host.npos) return {};
    for(char c:host) if(!alnum(c) && c!='-' && c!='.') return {};
    if(colon!=authority.npos) {
        const auto port=authority.substr(colon+1);
        if(port.empty() || port.size()>5 || !std::all_of(port.begin(),port.end(),digit)) return {};
        int n=0;
        for(char c:port) n=n*10+c-'0';
        if(n==0 || n>65535) return {};
    }
    Text path=slash==base.npos?"/":Text(base.substr(slash));
    if(path.back()!='/') path+='/';
    for(unsigned char c:path) if(c<128 && !alnum(c) && c!='-' && c!='_' && c!='.' && c!='/') return {};
    if(path.find("./")!=path.npos) return {};
    return Text(base.substr(0,head))+Text(authority)+encoded(path,true)+id+"/";
}

inline Text field(const Context& node,size_t limit) {
    if(!node.HasValue()) return {};
    const auto value=GlueText::decoded(node.GetText());
    Text out;
    if(value.Length()>32768) return {};
    bool space=false;
    for(unsigned char c:bytesOf(value)) {
        if(c<=32 || c==127) { space=!out.empty(); continue; }
        if((c&0xc0)!=0x80) { if(!limit) break; --limit; }
        if(space) { out+=' '; space=false; }
        out+=char(c);
    }
    return out=="null"?Text():out;
}
struct Info {
    Text lang,app,description,howto;
    void load(const String& meta,const String& dom,const Text& id,bool starter) {
        Context m,d;
        if(GlueText::load(m,meta)) {
            lang=field(m("lang"),8);
            app=field(m("app"),80);
            description=field(m("description"),360);
            howto=field(m("howto"),600);
        }
        if(lang!="en" && lang!="ja") lang="ko";
        if(app.empty() && GlueText::load(d,dom)) {
            const auto& title=d("title");
            app=field(title(lang.c_str()),80);
            if(app.empty()) app=field(title,80);
            for(auto key:{"ko","en","ja"}) if(app.empty()) app=field(title(key),80);
        }
        const bool en=lang=="en",ja=lang=="ja";
        if(starter && (app.empty() || app=="Counter" || app==u8"카운터" || app==u8"カウンター")) {
            if(app.empty()) app=en?"Counter":ja?u8"カウンター":u8"카운터";
            if(description.empty()) description=en?"Keep count of repetitions, laps or items with a tap.":
                ja?u8"タップするだけで、運動の回数や物の数を記録できます。":u8"운동 횟수나 물건 개수를 한 번에 하나씩 세어 보세요.";
            if(howto.empty()) howto=en?"Tap + 1 to add one. Choose Reset to start again at zero.":
                ja?u8"「+ 1」で数を増やし、「リセット」でゼロに戻します。":u8"‘+ 1’을 누르면 숫자가 하나씩 늘어납니다. ‘초기화’를 누르면 0부터 다시 셀 수 있어요.";
        }
        if(app.empty()) app=id;
        if(description.empty()) description=en?"Open "+app+" in your browser with ZayApp.":
            ja?app+u8" をブラウザで使える ZayApp として公開しています。":app+u8" · 브라우저에서 바로 사용할 수 있는 ZayApp입니다.";
        if(howto.empty()) howto=en?"Select Launch app to start. Share this page to invite others.":
            ja?u8"「実行する」を押してアプリを開きます。このページのリンクを友達にも送れます。":u8"‘실행하기’를 누르면 앱이 열립니다. 이 페이지의 링크를 친구에게 보내 보세요.";
    }
    // Encode only the four public strings. Hex keeps even '-->' and '<'
    // out of the comment and preserves unescaped text across deployments.
    Text comment() const {
        const auto q=[](const Text& v){return GlueText::quoted(str(v));};
        const String json=String("{\"lang\":")+q(lang)+",\"app\":"+q(app)+
            ",\"description\":"+q(description)+",\"howto\":"+q(howto)+"}";
        Text out(prefix);
        for(unsigned char c:bytesOf(json)) { out+=hex[c>>4]; out+=hex[c&15]; }
        return out+" -->\r\n";
    }
};
inline String metadata(View html) {
    auto at=html.find(prefix);
    if(at==html.npos) return {};
    at+=prefix.size();
    const auto end=html.find(" -->",at);
    if(end==html.npos || end-at>32768 || (end-at)%2) return {};
    Text out;
    for(;at<end;at+=2) {
        const auto hi=hex.find(html[at]), lo=hex.find(html[at+1]);
        if(hi==hex.npos || lo==hex.npos) return {};
        out+=char(hi*16+lo);
    }
    return str(out);
}
inline String build(const Text& id,const Text& rev,const Info& info,const Text& icon,View base,
                    const Text& largeIcon=Text()) {
    const Text site=siteUrl(base,id);
    const Text launch=site.empty()?"#":"https://zayapphome.com/?app="+id+"&url="+encoded(site);
    Text social;
    if(!site.empty()) {
        const Text url=escaped(site);
        social="<link rel=\"canonical\" href=\""+url+"index.html\">\n  <meta property=\"og:url\" content=\""+url+"index.html\">";
        const Text& preview=largeIcon.empty()?icon:largeIcon;
        if(!preview.empty()) social+="\n  <meta property=\"og:image\" content=\""+url+preview+
            "\">\n  <meta name=\"twitter:image\" content=\""+url+preview+"\">";
    }
    Text image=icon;
    if(image.empty()) {
        // A missing optional project icon must never request the HTML file as an image.
        image="data:image/svg+xml,"+encoded(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 80 80'>"
            "<rect width='80' height='80' rx='16' fill='#3459c9'/>"
            "<text x='40' y='57' text-anchor='middle' fill='white' font-family='sans-serif' font-size='50'>"
            +id.substr(0,1)+"</text></svg>");
    }
    // Single pass over the trusted template. User text can contain {{ID}}.
    struct Token { View name; Text value; };
    const Token tokens[]={
        {"ID",id},{"APP",escaped(info.app)},{"DESCRIPTION",escaped(info.description)},
        {"HOWTO",escaped(info.howto)},{"VERSION","v1.0."+rev},{"REV","R"+rev},
        {"LANG",info.lang},{"ICON",escaped(image)},{"SITE",escaped(site)},
        {"SHARE",site.empty()?Text():escaped(site+"index.html")},
        {"LAUNCH",escaped(launch)},{"SOCIAL",social}
    };
    View rest=pageTemplate;
    Text out;
    out.reserve(rest.size()+4096);
    while(!rest.empty()) {
        const auto open=rest.find("{{");
        if(open==rest.npos) { out+=rest; break; }
        out+=rest.substr(0,open);
        rest.remove_prefix(open+2);
        const auto close=rest.find("}}");
        if(close==rest.npos) return {};
        const auto name=rest.substr(0,close);
        for(const auto& token:tokens) if(name==token.name) { out+=token.value; break; }
        rest.remove_prefix(close+2);
    }
    if(out.find(marker)==out.npos) out+="\r\n"+Text(marker);
    out+="\r\n"+info.comment();
    return str(out);
}
inline String read(const String& root,const String& name,uint64 limit) {
    const auto path=LocalFiles::join(root,name,false);
    uint64 size=0;
    if(!path || BOSS::Platform::File::GetAttributes(BOSS::WString::FromChars(path),&size)<0 || size>limit) return {};
    return LocalFiles::read(path);
}
} // detail

inline String shareUrl(const String& id,const String& base) {
    if(!AppSite::detail::validId(id)) return {};
    const auto site=detail::siteUrl(detail::bytesOf(base),detail::Text(detail::bytesOf(id)));
    return site.empty()?String():detail::str(site+"index.html");
}

inline bool managed(const String& oldHtml,const String& id) {
    if(!AppSite::detail::validId(id)) return false;
    auto html=detail::bytesOf(oldHtml);
    if(html.find(detail::marker)!=html.npos) return true;
    // Recognize only the exact two historical AppSite::init variants.
    if(html.substr(0,3)=="\xef\xbb\xbf") html.remove_prefix(3);
    while(!html.empty() && (html.back()=='\r' || html.back()=='\n')) html.remove_suffix(1);
    const detail::Text name(detail::bytesOf(id));
    const auto head="<!doctype html><html><head><meta charset=\"utf-8\"><title>"+name+
        u8" · ZayApp</title><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">";
    const auto tail="</head><body><h1>"+name+"</h1><p>Open this site in ZayApp.</p></body></html>";
    return html==head+tail || html==head+"<link rel=\"icon\" href=\"image/icon/"+name+".png\">"+tail;
}
inline String render(const String& id,const String& rev,const String& meta,const String& dom,const String& base) {
    if(!detail::valid(id,detail::bytesOf(rev))) return {};
    const detail::Text name(detail::bytesOf(id));
    detail::Info info;
    info.load(meta,dom,name,rev=="0");
    return detail::build(name,detail::Text(detail::bytesOf(rev)),info,"image/icon/"+name+".png",detail::bytesOf(base));
}
inline String forDeploy(const String& sourceDir,const String& id,const String& rev,const String& base) {
    if(!detail::valid(id,detail::bytesOf(rev))) return {};
    const auto html=detail::read(sourceDir,"index.html",1024*1024);
    if(!managed(html,id)) return {};
    const auto meta=detail::metadata(detail::bytesOf(html));
    const auto dom=meta?String():detail::read(sourceDir,"widget/"+id+".json",4*1024*1024);
    const detail::Text name(detail::bytesOf(id));
    detail::Info info;
    info.load(meta,dom,name,rev=="0");
    // A snapshot may contain other files. Only its manifest is deployed.
    BOSS::Context index;
    const auto manifest=detail::read(sourceDir,"zayapp_index.json",8*1024*1024);
    if(manifest) GlueText::load(index,manifest);
    const auto listed=[&](const String& path) {
        if(!manifest) return true;
        const auto& rows=index("list");
        for(int i=0;i<rows.LengthOfIndexable();++i)
            if(GlueText::decoded(rows[i]("path").GetText())==path) return true;
        return false;
    };
    const auto iconPath=[&](const String& suffix) {
        const String path="image/icon/"+id+suffix;
        if(listed(path) && LocalFiles::file(LocalFiles::join(sourceDir,path,false)))
            return detail::Text(detail::bytesOf(path));
        return detail::Text();
    };
    const auto icon=iconPath(".png"),preview=iconPath("_512.png");
    return detail::build(name,detail::Text(detail::bytesOf(rev)),info,
        icon.empty()?preview:icon,detail::bytesOf(base),preview);
}
} // SitePage
