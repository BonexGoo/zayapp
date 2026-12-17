#pragma once
#include <algorithm>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include <boss.hpp>
#include <boss_context.hpp>

namespace GlueText {
using BOSS::String;
using BOSS::Context;
namespace detail {
using View=std::string_view;
inline View bytesOf(const String& s) { return {(BOSS::chars)s, unsigned(s.Length())}; }
inline String str(View v) { return String(v.data(),int(v.size())); }
inline int hex4(View v) {
    if(v.size()<4) return -1;
    int n=0;
    for(char ch:v.substr(0,4)) {
        if('0'<=ch && ch<='9') n=n*16+ch-'0';
        else if('a'<=ch && ch<='f') n=n*16+10+ch-'a';
        else if('A'<=ch && ch<='F') n=n*16+10+ch-'A';
        else return -1;
    }
    return n;
}
inline void utf8(std::string& out,int cp) {
    if(cp<0x80) { out+=char(cp); return; }
    int shift=cp<0x800?6:cp<0x10000?12:18;
    out+=char((shift==6?0xc0:shift==12?0xe0:0xf0)|(cp>>shift));
    while(shift) { shift-=6; out+=char(0x80|((cp>>shift)&63)); }
}
inline bool numberToken(View s) {
    auto eat=[&](char c){ if(s.empty() || s.front()!=c) return false; s.remove_prefix(1); return true; };
    auto digits=[&](){
        const auto old=s.size();
        while(!s.empty() && '0'<=s.front() && s.front()<='9') s.remove_prefix(1);
        return old!=s.size();
    };
    eat('-');
    if(!eat('0') && !digits()) return false;
    if(eat('.') && !digits()) return false;
    if(eat('e') || eat('E')) { if(!eat('-')) eat('+'); if(!digits()) return false; }
    return s.empty();
}
}

inline String decoded(const String& raw) {
    auto s=detail::bytesOf(raw);
    if(s.find('\\')==s.npos) return raw;
    std::string out;
    out.reserve(s.size());
    while(!s.empty()) {
        char c=s.front(); s.remove_prefix(1);
        if(c!='\\') { out+=c; continue; }
        if(s.empty()) return {};
        c=s.front(); s.remove_prefix(1);
        if(c=='u') {
            int cp=detail::hex4(s);
            if(cp<0) return {};
            s.remove_prefix(4);
            if(cp>=0xd800 && cp<=0xdbff && s.substr(0,2)=="\\u") {
                int next=detail::hex4(s.substr(2));
                if(next>=0xdc00 && next<=0xdfff) {
                    cp=0x10000+((cp-0xd800)<<10)+(next-0xdc00);
                    s.remove_prefix(6);
                }
            }
            detail::utf8(out,(cp>=0xd800 && cp<=0xdfff)?0xfffd:cp);
        } else {
            constexpr detail::View codes="\"\\/bfnrt";
            const auto pos=codes.find(c);
            if(pos==codes.npos) return {};
            out+="\"\\/\b\f\n\r\t"[pos];
        }
    }
    return detail::str(out);
}

// Encode backslashes as Unicode so a path ending in '\' also works in Context.
inline String quoted(const String& raw) {
    constexpr char hex[]="0123456789abcdef";
    std::string out="\"";
    for(unsigned char c:detail::bytesOf(raw)) {
        if(c=='"') out+="\\\"";
        else if(c=='\\' || c<32) { out+="\\u00"; out+=hex[c>>4]; out+=hex[c&15]; }
        else out+=char(c);
    }
    out+='"';
    return detail::str(out);
}

inline String literal(const String& raw) {
    std::string out="'";
    for(char c:detail::bytesOf(raw)) {
        if(c=='\\' || c=='\'' || c=='"') out+='\\';
        out+=c?c:' ';
    }
    out+='\'';
    return detail::str(out);
}

// Bound the native parser and normalize only its copy. Context stores the
// original JSON escape sequences in GetText(), so use decoded() exactly once.
inline bool load(Context& result,const String& raw) {
    using namespace detail;
    auto s=bytesOf(raw);
    if(s.substr(0,3)=="\xef\xbb\xbf") s.remove_prefix(3);
    const auto first=s.find_first_not_of(" \r\n\t");
    if(first==s.npos || s[first]!='{' || s.size()>96*1024*1024) return false;
    s=s.substr(first,s.find_last_not_of(" \r\n\t")-first+1);
    std::string buf, stack;
    char prev=0;
    unsigned count=0;
    for(unsigned i=0;i<s.size();++i) {
        const char c=s[i];
        if(c==' ' || c=='\t' || c=='\r' || c=='\n') continue;
        if(prev && stack.empty()) return false;
        const bool key=prev=='{' || (prev==',' && stack.back()=='{');
        const bool value=!prev || prev=='[' || prev==':' || (prev==',' && !key);
        if(c=='{' || c=='[') {
            if(!value || stack.size()>=70) return false;
            stack+=c;
        } else if(c=='}' || c==']') {
            if(stack.empty() || stack.back()!=(c=='}'?'{':'[') || (prev!=stack.back() && prev!='v')) return false;
            stack.pop_back();
        } else if(c==',' || c==':') {
            if(prev!=(c==','?'v':'k')) return false;
        } else if(c=='"') {
            if(!key && !value) return false;
            auto start=i;
            const auto opening=i;
            while(++i<s.size() && s[i]!='"') {
                if(static_cast<unsigned char>(s[i])<32) return false;
                if(s[i]!='\\') continue;
                if(++i>=s.size() || View("\"\\/bfnrtu").find(s[i])==s.npos) return false;
                if(s[i]=='u') { if(hex4(s.substr(i+1))<0) return false; i+=4; }
                else if(s[i]=='\\') {
                    buf+=s.substr(start,i-1-start);
                    buf+="\\u005c"; start=i+1;
                }
            }
            if(i==s.size() || (key && (i<=opening+1 || i-opening>1024))) return false;
            buf+=s.substr(start,i-start+1);
            prev=key?'k':'v';
            continue;
        } else {
            if(!value) return false;
            auto end=s.find_first_of(",]} \r\n\t",i);
            if(end==s.npos) return false;
            const auto token=s.substr(i,end-i);
            if(token!="true" && token!="false" && token!="null" && !numberToken(token)) return false;
            buf+=token; i=unsigned(end-1); prev='v';
            continue;
        }
        if(++count>400000) return false;
        buf+=c;
        prev=(c=='}' || c==']')?'v':c;
    }
    if(!stack.empty()) return false;
    result.Clear();
    return result.LoadJson(BOSS::SO_NeedCopy,buf.c_str(),int(buf.size()));
}

inline String between(const String& raw,const String& markA,const String& markB) {
    auto src=detail::bytesOf(raw), a=detail::bytesOf(markA), b=detail::bytesOf(markB);
    auto i=src.find(a), j=src.find(b);
    if(a.empty() || b.empty() || i==src.npos || j==src.npos || i+a.size()>=j ||
       src.find(a,i+1)!=src.npos || src.find(b,j+1)!=src.npos) return {};
    const auto nl=[](char c){return c=='\r' || c=='\n';};
    if((i && !nl(src[i-1])) || !nl(src[i+a.size()]) || !nl(src[j-1]) ||
       (j+b.size()<src.size() && !nl(src[j+b.size()]))) return {};
    i+=a.size();
    i+=src.substr(i,2)=="\r\n"?2:1;
    j-=j>=2 && src.substr(j-2,2)=="\r\n"?2:1;
    return i<j?detail::str(src.substr(i,j-i)):String();
}

inline std::vector<String> lines(const String& text,int width) {
    String normalized=text;
    normalized.Replace("\t","    ").Replace("\r","");
    auto s=detail::bytesOf(normalized);
    std::vector<String> result;
    unsigned start=0, last=0;
    int units=0, word=-1, index=0;
    for(unsigned i=0;i<s.size();) {
        const auto ch=static_cast<unsigned char>(s[i]);
        const int w=(ch<0xc4)?1:2;
        if(ch=='\n' || (i>start && units+w>width)) {
            auto end=(ch!='\n' && last>start && word>index-14)?last:i;
            result.push_back(detail::str(s.substr(start,end-start)));
            start=i=end+(ch=='\n');
            units=0; last=0; word=-1; index=0;
            continue;
        }
        do { ++i; } while(i<s.size() && (s[i]&0xc0)==0x80);
        ++index;
        if(ch==' ') { last=i; word=index; }
        units+=w;
    }
    result.push_back(detail::str(s.substr(start)));
    return result;
}

inline std::vector<int> tags(const String& text,char left,char right) {
    auto s=detail::bytesOf(text);
    std::vector<int> ids;
    std::set<int> seen;
    for(unsigned i=0;i<s.size();++i) {
        if(s[i]!=left) continue;
        unsigned j=i+1;
        long long id=0;
        while(j<s.size() && '0'<=s[j] && s[j]<='9' && id<=2147483647) id=id*10+s[j++]-'0';
        if(j>i+1 && j<s.size() && s[j]==right && id<=2147483647) {
            if(seen.insert(int(id)).second) ids.push_back(int(id));
            i=j;
        }
    }
    return ids;
}

namespace detail {
inline bool oneOf(View s,std::initializer_list<View> choices) {
    return std::find(choices.begin(),choices.end(),s)!=choices.end();
}
inline bool word(char c) {
    return ('a'<=c && c<='z') || ('A'<=c && c<='Z') || ('0'<=c && c<='9') || c=='_';
}
// Arguments and assignment RHSs are Solver expressions, never nested GLUE.
inline bool expression(View s) {
    int depth=0; char quote=0, prior=0;
    for(char c:s) {
        if(c=='\\' || c=='\0') return false;
        if(quote) { if(c==quote) quote=0; continue; }
        if(c=='\'' || c=='"') quote=c;
        if(c=='(' && (word(prior) || ++depth>64)) return false;
        if(c==')' && --depth<0) return false;
        if(c!=' ' && c!='\t') prior=c;
    }
    return !depth && !quote;
}
inline bool condition(View name) {
    return oneOf(name,{"if","elif","ifpressed","elifpressed","ifhovered","elifhovered",
                       "iffocused","eliffocused","break","continue"});
}
inline bool action(const Context& node) {
    if(node.LengthOfNamable()==1) {
        BOSS::chararray key;
        auto value=node(0,&key).GetText();
        const String name(key);
        auto k=bytesOf(name);
        return !k.empty() && std::all_of(k.begin(),k.end(),word) && value.Length()>0 && expression(bytesOf(value));
    }
    const String value=node.GetText();
    const auto s=bytesOf(value);
    if(oneOf(s,{"else","endif","ifdoubleclicked","iflongpressed","ifrepeatpressed","ifoutreleased","ifcancelreleased"})) return true;
    const auto pos=s.find('(');
    if(pos==s.npos || !pos || s.back()!=')') return false;
    auto name=s.substr(0,pos), arg=s.substr(pos+1,s.size()-pos-2);
    if(!expression(arg)) return false;
    if(name=="clearcapture") return arg.empty();
    if(arg.empty()) return false;
    if(name=="update" || condition(name)) return true;
    const auto end=arg.find('\'',1);
    if(arg[0]!='\'' || end==arg.npos || end<2) return false;
    auto path=arg.substr(1,end-1);
    if(path.find("..")!=path.npos) return false;
    if(name=="playsound" || name=="stopsound")
        return path.substr(0,6)=="sound/" && path.find(':')==path.npos;
    if(name=="jumpcall" || name=="movescrollv") return std::all_of(path.begin(),path.end(),word);
    if(name!="setvalue" && name!="setcomment") return false;
    const auto dot=path.find('.',2);
    return path.substr(0,2)=="d." && dot!=path.npos && dot>2 &&
           !oneOf(path.substr(2,dot-2),{"settings","main","program"}) &&
           std::all_of(path.begin(),path.end(),[](char c){return c=='.' || word(c);});
}
inline bool commands(const Context& actions) {
    if(actions.LengthOfNamable() || actions.HasValue()) return false;
    for(int i=0;i<actions.LengthOfIndexable();++i) if(!action(actions[i])) return false;
    return true;
}
inline bool tree(const Context& list,bool gates=false) {
    if(list.LengthOfNamable() || list.HasValue()) return false;
    for(int i=0;i<list.LengthOfIndexable();++i) {
        const auto& node=list[i];
        const auto kind=node("compname").GetText();
        const auto k=bytesOf(kind);
        if((k=="gate")!=gates) return false;
        if(!oneOf(k,{"code","jump","gate","ltrb","xywh","xyrr","inner","align","move","hscroll","vscroll",
                     "color","hexcolor","color_clear","mask","font","freefont","zoom","zoom_clear",
                     "scissor_clear","erase","fill","rect","circle","line","icon","stretch","ninepatch",
                     "pattern","text","text_box","edit_box","button","scroll_view","back_buffer",
                     "user_content","loop"})) {
            if(!action(node("compname")) || !(condition(k.substr(0,k.find('('))) || oneOf(k,{"else","endif"}))) return false;
        } else if(!node("compid").HasValue()) return false;
        if(k=="code" && !node("compinputs").LengthOfIndexable()) return false;
        if(k=="user_content") {
            const auto& rows=node("compvalues");
            if(!rows.LengthOfIndexable()) return false;
            for(int j=0;j<rows.LengthOfIndexable();++j)
                if(!oneOf(bytesOf(rows[j][0].GetText()),{"'apng'","'dragarea'"})) return false;
        }
        for(const auto key:{"compinputs","onclick","onset","ontouch"}) if(!commands(node(key))) return false;
        if(!tree(node("ui"))) return false;
        const auto& inside=node("insiders");
        for(int j=0;j<inside.LengthOfIndexable();++j) if(!tree(inside[j]("ui"))) return false;
    }
    return true;
}
}

// Preflight only. The caller keeps both original files and controls access
// separately when instantiating the new widget.
inline bool document(const String& zay,const String& dom) {
    if(zay.Length()>4*1024*1024 || dom.Length()>4*1024*1024) return false;
    Context z,d;
    if(!load(z,zay) || !load(d,dom) || !z("ui").LengthOfIndexable()) return false;
    for(auto group:{"atlas","fonts","apng","sounds"}) {
        const auto& items=d(group);
        if(items.HasValue() || items.LengthOfNamable()) return false;
        for(int i=0;i<items.LengthOfIndexable();++i) {
            const auto path=items[i]("path").GetText();
            if(path.Length()==0 || path[0]=='/' || path.Find(0,"..")>=0 ||
               path.Find(0,":")>=0 || path.Find(0,"\\")>=0) return false;
        }
    }
    return detail::commands(z("oncreate")) && detail::tree(z("extends"),true) && detail::tree(z("ui"));
}
} // namespace GlueText
