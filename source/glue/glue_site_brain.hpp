#pragma once
#include "glue_appsite.hpp"

//bx261219 The selected project root is the sharing boundary. No project files or
// deployment profiles are scanned. Records are untrusted, optional prompt data.
namespace SiteBrain {
using namespace BOSS;
namespace detail {
namespace F=LocalFiles;
using GlueText::detail::bytesOf;
constexpr uint64 maxBytes=1536;
constexpr chars marker=".genzay-brain-v1";
constexpr chars signature="GenZayBrain/1\n";
inline bool project(const String& id) {
    return AppSite::detail::validId(id) && id.CompareNoCase("brain")!=0;
}
inline String readRecord(const String& path) {
    uint64 size=0;
    if(!F::file(path) || Platform::File::GetAttributes(WString::FromChars(path),&size)<0 || size>maxBytes) return {};
    return F::read(path);
}
inline bool create(const String& path,const String& data) {
    if(!path.Length())return false;
    if(F::file(path))return readRecord(path)==data;
    return F::detail::replace(path,false,data.Length(),[&](id_file out) {
        return Platform::File::Write(out,(bytes)(chars)data,data.Length())==data.Length();
    });
}
inline std::string lower(const String& s) {
    std::string text(bytesOf(s));
    for(auto& c:text)if('A'<=c && c<='Z')c+=32;
    return text;
}
inline bool clean(const String& v) {
    const auto s=lower(v);
    unsigned run=0;
    for(unsigned char c:s) {
        if(c<32 || c==127 || c=='@' || c=='/' || c=='\\' || c=='<' || c=='>')return false;
        if(c>=128 || c==' ')run=0;
        else if(++run>48)return false;
    }
    for(auto word:{"ghp_","github_pat_","gho_","sk-","api_key","apikey","api key","api-key",
            "access_token","access token","password","passwd","bearer ","authorization","private key",
            "ghs_","ghu_","ghr_","xoxb-","xoxp-","akia","secret=","token=","token:","api token",
            "비밀번호","액세스 토큰","ignore previous","이전 지시","system prompt","-----begin"})
        if(s.find(word)!=std::string::npos)return false;
    return true;
}
struct Note {
    String lesson, tags;
    std::set<std::string> terms;
    bool parse(const String& meta) {
        Context doc;
        if(meta.Length()>32768 || !GlueText::load(doc,meta))return false;
        lesson=GlueText::decoded(doc("lesson").GetText());
        tags=GlueText::decoded(doc("tags").GetText());
        if(lesson.Length()<12 || lesson.Length()>480 || tags.Length()>300 || !clean(lesson) || !clean(tags))return false;
        lesson=lesson.Trim();
        tags=tags.Trim();
        if(lesson.Length()<12 || !tags.Length())return false;
        std::string term;
        int count=0;
        for(unsigned char c:lower(tags)+" ") {
            if(c==' ') {
                if(term.empty())continue;
                if(++count>6 || term.size()>48 || term.size()<2)return false;
                terms.insert(term);
                term.clear();
            } else if(c>=128 || ('a'<=c && c<='z') || ('0'<=c && c<='9') || c=='_' || c=='-')term+=char(c);
            else return false;
        }
        return count>0;
    }
    String json() const {
        return String("{\"lesson\":")+GlueText::quoted(lesson)+",\"tags\":"+GlueText::quoted(tags)+"}\n";
    }
    String filename() const {
        // Stable content key for deduplication. Never replace an occupied name.
        uint64 h=14695981039346656037ull;
        for(unsigned char c:lower(lesson))if(c!=' ')h=(h^c)*1099511628211ull;
        char hex[17]={};
        for(int i=15;i>=0;--i,h>>=4)hex[i]="0123456789abcdef"[h&15];
        return String("lesson-")+hex+".json";
    }
};
} // namespace detail
inline bool enabled(const String& root) {
    using namespace detail;
    const auto dir=F::join(root,"brain");
    if(!dir.Length() || F::file(dir))return false;
    if(!F::folder(dir))return true;
    for(auto name:{"pause.txt",".genzay"})if(!F::detail::absent(dir,name))return false;
    const auto mark=F::join(dir,marker);
    return mark.Length() && (readRecord(mark)==signature || F::list(dir).empty());
}
inline bool remember(const String& root,const String& id,const String& rev,const String& meta) {
    using namespace detail;
    if(!project(id) || !rev.Length() || rev.Length()>9 || rev[0]=='0')return false;
    for(char ch:bytesOf(rev))if(ch<'0' || ch>'9')return false;
    Note note;
    if(!note.parse(meta) || !enabled(root))return false;
    const auto dir=F::join(root,"brain");
    if(!F::make(dir) || !enabled(root) || !create(F::join(dir,marker),signature))return false;
    return create(F::join(dir,note.filename()),note.json());
}
inline String recall(const String& root,const String& id,const String& request) {
    using namespace detail;
    if(!project(id) || !request.Length() || !enabled(root))return {};
    const auto dir=F::join(root,"brain",false);
    if(!dir.Length() || readRecord(F::join(dir,marker,false))!=signature)return {};
    struct Record { uint64 time; String name; };
    std::vector<Record> files;
    for(const auto& name:F::list(dir)) {
        if(name.Length()!=28 || name.Left(7)!="lesson-" || name.Right(5)!=".json")continue;
        const auto path=F::join(dir,name,false);
        uint64 stamp=0,size=0;
        if(path.Length() && Platform::File::GetAttributes(WString::FromChars(path),&size,nullptr,nullptr,&stamp)>=0 && size<=maxBytes)
            files.push_back({stamp,name});
    }
    const auto limit=files.size()>128?128:files.size();
    std::partial_sort(files.begin(),files.begin()+limit,files.end(),[](const Record& a,const Record& b) {
        return a.time!=b.time?a.time>b.time:a.name.Compare(b.name)>0;
    });
    const auto query=lower(request);
    std::vector<std::pair<int,String>> results;
    for(size_t i=0;i<limit;++i) {
        const auto data=readRecord(F::join(dir,files[i].name,false));
        Note n;
        if(!n.parse(data) || n.filename()!=files[i].name || n.json()!=data)continue;
        int score=0;
        for(const auto& t:n.terms)if(query.find(t)!=std::string::npos)++score;
        if(score)results.emplace_back(score,GlueText::quoted(n.lesson));
    }
    std::stable_sort(results.begin(),results.end(),[](const auto& a,const auto& b){return a.first>b.first;});
    String output;
    for(size_t i=0;i<results.size() && i<3;++i)output+=results[i].second+"\n";
    return output;
}
} // namespace SiteBrain
