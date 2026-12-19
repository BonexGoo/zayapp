#pragma once
#include <boss.hpp>
#include "file_system_engine.hpp"
#include "glue_files_local.hpp"
#include "glue_text.hpp"
#include <algorithm>
#include <vector>

// bx261219  One in-widget picker per authorized Binding. Only the visible rows
// are published. Recheck the host-side selection before copying a reference.
namespace SitePicker {
using namespace BOSS;
namespace Files = LocalFiles;

inline String extension(const String& name) {
    for(chars code:{".png",".jpg",".jpeg",".webp",".zay",".json",".txt",".csv",".md",
                    ".cpp",".hpp",".html",".css",".js",".ts",".xml",".cs",".h"}) {
        const String type=code;
        if(name.Length()>type.Length() && !name.Right(type.Length()).CompareNoCase(type))return type;
    }
    return {};
}

class Session {
    struct Entry { String name; bool dir; };
    static constexpr int pageSize=6;
    std::vector<Entry> rows;
    String mode,dir,selected,lastReference;
    int offset=0;

    static String parent(const String& path) {
        if(path.Length()<=3)return {};
        int end=path.Length();
        while(end>3 && path[end-1]!='/')--end;
        return path.Left(end==3?3:end-1);
    }
    static String basename(const String& path) {
        int start=path.Length();
        while(start>0 && path[start-1]!='/')--start;
        return path.Offset(start);
    }
    static String absolute(const String& value) {
        auto path=Files::detail::absolute(value);
        if(path.Length()<3)return {};
        // BOSS reserves Q:/ for the POSIX root even on Windows. Never
        // mistake a literal Q: volume for the current Windows system drive.
        const bool virtualRoot=path[0]=='Q' || path[0]=='q';
        const bool windows=String(Platform::Utility::GetOSName())=="WINDOWS";
        if(virtualRoot==windows)return {};
        if(path[0]=='q')path=String("Q")+path.Offset(1);
        return path;
    }
    static String display(const String& path) {
        return path.Left(3)=="Q:/"?path.Offset(2):path;
    }
    static bool importable(const String& path) {
        uint64 size=0;
        return Files::file(path) && extension(basename(path)).Length() &&
            Platform::File::GetAttributes(WString::FromChars(path),&size)>=0 && size && size<=8u*1024u*1024u;
    }
    void locate(const String& name) {
        if(!name.Length())return;
        for(int i=0;i<int(rows.size());++i)if(rows[i].name==name) {
            offset=i-i%pageSize;
            return;
        }
    }
    String drives() {
        dir.Empty();selected.Empty();offset=0;rows.clear();
        Context volumes;
        if(!GlueText::load(volumes,FileSystem::Engine::Drives().c_str()))return "invalid";
        const auto& items=volumes("items");
        for(int i=0;i<items.LengthOfIndexable();++i) {
            const auto path=absolute(GlueText::decoded(items[i]("path").GetText()));
            if(path.Length()==3 && items[i]("ready").GetInt()==1)rows.push_back({path,true});
        }
        return rows.empty()?"invalid":"ok";
    }
    String visit(const String& path) {
        if(!Files::folder(path))return "invalid";
        // Query each immediate child once. Traversal revalidates all ancestors
        // through LocalFiles; the cached labels are never accepted as paths.
        struct Scan { String prefix; bool includeFiles; std::vector<Entry> entries; };
        Scan scan{path,mode=="reference",{}};
        if(scan.prefix.Right(1)!="/")scan.prefix+='/';
        const auto count=Platform::File::Search(path,[](chars item,payload p) {
            auto& s=*static_cast<Scan*>(p);
            const String name=item;
            if(!Files::detail::component(name))return;
            const auto flags=Platform::File::GetAttributes(WString::FromChars(s.prefix+name));
            if(flags<0 || (flags&0x400))return;
            const bool folder=(flags&0x10)!=0;
            if(folder || (s.includeFiles && extension(name).Length()))s.entries.push_back({name,folder});
        },&scan,false);
        if(count<0)return "invalid";
        std::sort(scan.entries.begin(),scan.entries.end(),[](const Entry& a,const Entry& b) {
            if(a.dir!=b.dir)return a.dir;
            return a.name.CompareNoCase(b.name)<0;
        });
        rows.swap(scan.entries);dir=path;offset=0;selected.Empty();
        return "ok";
    }
    String go(String input) {
        selected.Empty();
        input=input.Trim();
        if(input.Length()>1 && input.Left(1)=="\"" && input.Right(1)=="\"")
            input=input.Middle(1,input.Length()-2);
        const auto path=absolute(input);
        if(mode!="reference" || !Files::file(path))return visit(path);
        if(!importable(path))return "file";
        if(visit(parent(path))!="ok")return "invalid";
        selected=basename(path);locate(selected);
        return "ok";
    }
public:
    String action(const String& cmd,const String& value,const String& fallback) {
        if(cmd=="cancel") {
            rows.clear();mode.Empty();dir.Empty();selected.Empty();offset=0;
            return "ok";
        }
        if(cmd=="project" || cmd=="deploy" || cmd=="reference") {
            mode=cmd;
            if(value.Length() && visit(absolute(value))=="ok")return "ok";
            if(cmd=="reference" && lastReference.Length() && visit(lastReference)=="ok")return "ok";
            if(fallback.Length() && visit(absolute(fallback))=="ok")return "ok";
            return drives();
        }
        if(!mode.Length())return "invalid";
        if(cmd=="roots")return drives();
        if(cmd=="go")return go(value);
        if(cmd=="up") {
            if(dir.Length()<=3)return drives();
            const auto old=basename(dir);
            const auto result=visit(parent(dir));
            if(result=="ok")locate(old);
            return result;
        }
        if(cmd=="mkdir") {
            if(mode=="reference" || !dir.Length() || !Files::detail::component(value))return "create";
            const auto child=Files::join(dir,value);
            if(!child.Length() || !Files::make(child,true))return "create";
            return visit(child);
        }
        if(cmd=="next" || cmd=="prev") {
            const int pos=offset+(cmd=="next"?pageSize:-pageSize);
            if(pos>=0 && pos<int(rows.size())){offset=pos;selected.Empty();}
            return "ok";
        }
        if(cmd=="open" && value.Length()==1 && value[0]>='0' && value[0]<'0'+visible()) {
            const auto row=rows[offset+value[0]-'0'];
            const auto path=dir.Length()?Files::join(dir,row.name,false):row.name;
            if(row.dir)return visit(path);
            selected.Empty();
            if(mode!="reference" || !importable(path))return "file";
            selected=row.name;
            return "ok";
        }
        return "invalid";
    }
    int visible() const {
        const auto left=int(rows.size())-offset;
        return left<pageSize?left:pageSize;
    }
    int page() const {return 1+offset/pageSize;}
    int pages() const {return rows.empty()?1:1+(int(rows.size())-1)/pageSize;}
    String path() const {return display(dir);}
    String name(int i) const {return dir.Length()?rows[offset+i].name:display(rows[offset+i].name);}
    bool isFolder(int i) const {return rows[offset+i].dir;}
    String file() const {return selected;}
    bool canSelect() const {
        if(mode=="reference")return selected.Length()!=0;
        return dir.Length()>3 || (mode=="deploy" && dir.Length()==3);
    }
    bool importFile(const String& destination) {
        if(mode!="reference" || !selected.Length() || !destination.Length())return false;
        const auto source=Files::join(dir,selected,false);
        if(!importable(source) || !Files::copy(source,destination))return false;
        lastReference=dir;selected.Empty();
        return true;
    }
};
} // namespace SitePicker
