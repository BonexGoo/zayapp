#pragma once
#include "glue_text.hpp"
#include "glue_files_local.hpp"
#include <boss_asset.hpp>
#include <boss_context.hpp>

// ZayApp v1 package operations. The caller grants directory access and
// supplies the asset prefix. No application state or account data is copied.
namespace AppSite {
using namespace BOSS;
namespace detail {
namespace F = LocalFiles;
using File = Platform::File;
static const char* const roots[] = {"apng","font","image","sound","widget"};
static const char* const headers[] = {"zayapp_deck.json","index.html","rebuild_zayapp_index.bat"};

inline bool validId(const String& id) {
    if(!id.Length() || id.Length()>48) return false;
    for(sint32 i=0; i<id.Length(); ++i) {
        const char c=id[i];
        if(('a'<=c && c<='z') || ('A'<=c && c<='Z')) continue;
        if(!i || (c!='_' && (c<'0' || '9'<c))) return false;
    }
    return true;
}
inline bool relative(const String& name) {
    bool start=true;
    for(sint32 i=0; i<name.Length(); ++i) {
        const auto c=(uint08)name[i];
        if((start && (c=='.' || c=='/' || c==' ')) || c<32 || c=='\\'
            || c==':' || c=='"' || c=='*' || c=='?' || c=='<' || c=='>' || c=='|') return false;
        start=c=='/';
    }
    return !start;
}
inline bool asset(const String& path) {
    if(!relative(path)) return false;
    const auto sep=path.Find(0,"/");
    if(sep<1) return false;
    const auto folder=path.Left(sep);
    const auto ext=[&](chars s) { return path.Right(String(s).Length()).CompareNoCase(s)==0; };
    if(folder=="widget") return ext(".zay") || ext(".json");
    if(folder=="apng") return ext(".apng") || ext(".png");
    if(folder=="image") return ext(".png") || ext(".jpg") || ext(".jpeg") || ext(".webp") || ext(".bmp") || ext(".gif");
    if(folder=="font") return ext(".otf") || ext(".ttf") || ext(".ttc") || ext("-LICENSE.txt");
    if(folder=="sound") return ext(".wav") || ext(".mp3") || ext(".ogg") || ext(".flac");
    return false;
}
// Clean up only names created here, never a whole user directory.
struct Install {
    std::vector<String> dirs,files;
    bool done=false;
    String error, failedPath;
    bool fail(chars reason, const String& path) {
        error=reason; failedPath=path;
        return false;
    }
    bool make(const String& path) {
        if(F::folder(path)) return true;
        if(!F::make(path,true)) return false;
        dirs.push_back(F::join(path,"",false));
        return true;
    }
    bool parent(const String& path,sint32 depth=0) {
        if(depth>48) return false;
        for(sint32 i=path.Length()-1; i>=2; --i) if(path[i]=='/') {
            const auto dir=path.Left(i==2 ? 3 : i);
            return F::folder(dir) || (i>2 && parent(dir,depth+1) && make(dir));
        }
        return false;
    }
    bool save(const String& target,const String& text) {
        if(!target || !F::detail::replace(target,false,text.Length(),[&](id_file out) {
            return File::Write(out,(bytes)(chars)text,text.Length())==text.Length();
        })) return false;
        files.push_back(target);
        return true;
    }
    ~Install() {
        if(done) return;
        for(const auto& file:files) File::Remove(WString::FromChars(file));
        for(auto i=dirs.rbegin();i!=dirs.rend();++i) File::RemoveDir(WString::FromChars(*i));
    }
};
// Git can convert text line endings after the index was generated. Accept
// only the exact alternate length of a uniform LF or CRLF license. Never
// rewrite its contents or relax the size test for images, fonts or sounds.
inline bool licenseSize(const String& path,bytes data,sint32 size,sint64 expected) {
    if(path.Left(5)!="font/" || path.Right(12).CompareNoCase("-LICENSE.txt")) return false;
    sint32 lf=0,cr=0;
    for(sint32 i=0;i<size;++i) {
        const auto c=data[i];
        if(c=='\n') ++lf;
        else if(c=='\r') {
            if(i+1==size || data[i+1]!='\n') return false;
            ++cr;
        } else if(c<32 && c!='\t') return false;
    }
    return lf>0 && ((!cr && size+lf==expected) || (cr==lf && size-cr==expected));
}
inline bool loadAsset(Install& tx,const String& name, const String& target, sint64 expected,
                      const String& relativeName=String()) {
    if(!target || !tx.parent(target) || F::file(target) || F::folder(target)) return tx.fail("write",name);
    auto src=Asset::OpenForRead(name);
    if(!src) return tx.fail("read",name);
    const auto size=Asset::Size(src);
    bool ok=false;
    chars error="read";
    if(size>0 && size<=128*1024*1024) {
        buffer data=Buffer::Alloc(BOSS_DBG size);
        if(data) {
            if(Asset::Read(src,(uint08*)data,size)==size) {
                if(expected>=0 && expected!=size && !licenseSize(relativeName,(bytes)data,size,expected))
                    error="size";
                else {
                    ok=F::detail::replace(target,false,size,[&](id_file out) {
                        return File::Write(out,(bytes)data,size)==size;
                    });
                    error="write";
                }
            }
            Buffer::Free(data);
        }
    }
    Asset::Close(src);
    if(!ok) return tx.fail(error,name);
    tx.files.push_back(target);
    return true;
}
inline bool collect(const String& root,const String& path,Context& rows,sint32 depth=0) {
    const auto dir=F::join(root,path,false);
    if(depth>48 || !dir || !F::folder(dir)) return false;
    if(F::file(F::join(dir,"rebuild_zayapp_index.bat"))) return true;
    for(const auto& name:F::list(dir)) {
        if(!name || name[0]=='.') continue;
        const String rel=path+"/"+name;
        const auto full=F::join(root,rel,false);
        if(!full) continue;
        uint64 size=0,created=0,accessed=0,modified=0;
        const sint32 flags=File::GetAttributes(WString::FromChars(full),&size,&created,&accessed,&modified);
        if(flags<0) return false;
        if(flags & 0x400) continue;
        if(flags & 0x10) {
            if(!collect(root,rel,rows,depth+1)) return false;
        } else if(asset(rel)) {
            auto& item=rows.AtAdding();
            item.At("path").Set(rel);
            item.At("size").Set(String::FromInteger(size));
            item.At("mtime").Set(String::FromInteger(modified));
            item.At("ctime").Set(String::FromInteger(created));
            item.At("atime").Set(String::FromInteger(accessed));
        }
    }
    return true;
}
} // detail

inline bool initInto(detail::Install& tx,const String& rootAbs,const String& id,
                     const String& assetBase,const String& sourceIconId) {
    using namespace detail;
    if(!validId(id) || (sourceIconId && !validId(sourceIconId))) return false;
    String prefix=assetBase;
    if(prefix && prefix.Right(1)!="/") prefix+='/';
    if(prefix && !relative(prefix.Left(prefix.Length()-1))) return false;
    Context manifest,kit;
    const String data=String::FromAsset(prefix+"zayapp_index.json");
    const bool hasIndex=GlueText::load(manifest,data)
        && manifest("version").GetText()=="zayapp_index_v1";
    const String fallback=String::FromAsset(prefix+"widget/resources.json");
    if(fallback && !GlueText::load(kit,fallback)) return false;
    const auto& list=hasIndex ? manifest("list") : kit("list");
    if(!list.LengthOfIndexable()) return tx.fail("read","zayapp_index.json");
    if(!tx.make(rootAbs)) return tx.fail("write",id);
    const String root=F::join(rootAbs,"",false);
    if(!root) return false;
    for(const auto name:headers) if(F::file(F::join(root,name))) return false;
    if(F::file(F::join(root,"zayapp_index.json"))) return false;
    for(const auto name:roots) if(F::folder(F::join(root,name))) return false;
    for(const auto name:roots) if(!tx.make(F::join(root,name))) return tx.fail("write",name);
    bool hasIcon=false;
    for(sint32 i=0;i<list.LengthOfIndexable();++i) {
        const auto path=GlueText::decoded(list[i]("path").GetText());
        if(path.Left(7)=="widget/") continue;
        if(!asset(path)) return tx.fail("invalid",path);
        String dest=path;
        if(sourceIconId) for(const auto suffix:{".png","_512.png"})
            if(path=="image/icon/"+sourceIconId+suffix) dest="image/icon/"+id+suffix;
        if(dest=="image/icon/"+id+".png") hasIcon=true;
        if(!loadAsset(tx,prefix+path,F::join(root,dest),list[i]("size").GetInt(-1),path)) return false;
    }
    if(sourceIconId && !hasIcon) return tx.fail("read","image/icon/"+sourceIconId+".png");
    const String bat="rebuild_zayapp_index.bat";
    const String target=F::join(root,bat);
    const auto builder=GlueText::decoded(kit("builder").GetText());
    if(builder) { if(!tx.save(target,builder)) return tx.fail("write",bat); }
    else if(!loadAsset(tx,prefix+bat,target,-1)) return false;
    Context deck;
    deck.At("version").Set("zayapp_deck_v1");
    deck.At("focus").Set("-1",-1,false);
    auto& app=deck.At("list").AtAdding();
    app.At("dom").Set(id);
    app.At("script").Set(id+".zay");
    app.At("title").Set(id);
    const String html=String("<!doctype html><html><head><meta charset=\"utf-8\"><title>")+id+
        " · ZayApp</title><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"+
        (hasIcon ? "<link rel=\"icon\" href=\"image/icon/"+id+".png\">" : String())+
        "</head><body><h1>"+id+"</h1><p>Open this site in ZayApp.</p></body></html>\r\n";
    if(!tx.save(F::join(root,"zayapp_deck.json"),deck.SaveJson())) return tx.fail("write","zayapp_deck.json");
    if(!tx.save(F::join(root,"index.html"),html)) return tx.fail("write","index.html");
    return true;
}

inline bool init(const String& rootAbs,const String& id,const String& assetBase,
                 const String& sourceIconId=String()) {
    detail::Install tx;
    tx.done=initInto(tx,rootAbs,id,assetBase,sourceIconId);
    return tx.done;
}

inline bool index(const String& rootAbs) {
    const auto root=LocalFiles::join(rootAbs,"",false);
    if(!root) return false;
    Context doc;
    doc.At("version").Set("zayapp_index_v1");
    auto& rows=doc.At("list");
    for(const auto dir:detail::roots) if(!detail::collect(root,dir,rows)) return false;
    if(!rows.LengthOfIndexable()) rows.Set("[]",-1,false);
    return LocalFiles::write(LocalFiles::join(root,"zayapp_index.json"),doc.SaveJson());
}

namespace detail {
using Names=std::vector<String>;
inline bool contains(const Names& names,const String& rel) {
    for(const auto& file:names) if(!file.CompareNoCase(rel)) return true;
    return false;
}
// Use the deck and index as the public file list. For replacement, also
// check modification times and refuse added public files or another app.
inline bool inventory(const String& root,Names& names,bool verify) {
    Context deck,doc;
    if(!GlueText::load(deck,F::read(F::join(root,"zayapp_deck.json")))
        || !GlueText::load(doc,F::read(F::join(root,"zayapp_index.json")))) return false;
    if(deck("version").GetText()!="zayapp_deck_v1" || doc("version").GetText()!="zayapp_index_v1") return false;
    const auto id=deck("list")[0]("dom").GetText();
    if(!validId(id) || deck("list")[0]("script").GetText()!=id+".zay") return false;
    for(const auto file:headers) if(!F::file(F::join(root,file,false))) return false;
    const auto& rows=doc("list");
    for(sint32 i=0;i<rows.LengthOfIndexable();++i) {
        const String rel=GlueText::decoded(rows[i]("path").GetText());
        if(!asset(rel) || contains(names,rel)) return false;
        const String full=F::join(root,rel,false);
        uint64 size=0,mtime=0;
        if(!F::file(full) || File::GetAttributes(WString::FromChars(full),&size,nullptr,nullptr,&mtime)<0
            || String::FromInteger(size)!=rows[i]("size").GetText()
            || (verify && String::FromInteger(mtime)!=rows[i]("mtime").GetText())) return false;
        names.push_back(rel);
    }
    if(verify) {
        Context current;
        for(const auto dir:roots) if(!collect(root,dir,current)) return false;
        if(current.LengthOfIndexable()!=(sint32)names.size()) return false;
    }
    return contains(names,"widget/"+id+".zay") && contains(names,"widget/"+id+".json");
}
} // detail

inline bool snapshot(const String& fromAbs,const String& toAbs,bool replace=false,
                     detail::Install* creating=nullptr) {
    using namespace detail;
    if(creating && replace) return false;
    const auto from=F::join(fromAbs,"",false);
    Names files;
    if(!from || !inventory(from,files,false)) return false;
    const bool existing=F::folder(toAbs);
    if(existing && !replace) return false;
    Install tx;
    if(!existing && !tx.make(toAbs)) return false;
    const auto to=F::join(toAbs,"",false);
    if(!to || !to.CompareNoCase(from)) return false;
    if(existing) {
        Names prior;
        if(!inventory(to,prior,true) || files.size()!=prior.size()) return false;
        for(const auto& name:files) if(!contains(prior,name)) return false;
        for(const auto name:headers) {
            const String text=F::read(F::join(from,name));
            if(!text || text!=F::read(F::join(to,name))) return false;
        }
    } else {
        for(const auto dir:roots) if(!tx.make(F::join(to,dir))) return false;
        for(const auto name:headers) files.emplace_back(name);
    }
    // Never swap the entire directory. It may contain private application
    // state, including the source of a restore. Roll back file changes if a
    // copy or the final index refresh fails.
    struct Change { String target, backup; };
    std::vector<Change> changes;
    bool ok=true;
    for(const auto& rel:files) {
        const String dest=F::join(to,rel);
        if(!dest || !tx.parent(dest)) { ok=false; break; }
        String backup;
        if(existing) {
            char token[]=".old-XXXXXXXXXXXX";
            if(!File::Tempname(token,sizeof(token)-1)) { ok=false; break; }
            backup=F::join(to,rel+token);
            if(!backup || F::file(backup) || F::folder(backup)
                || !File::Rename(WString::FromChars(dest),WString::FromChars(backup))) { ok=false; break; }
        }
        if(!F::copy(F::join(from,rel,false),dest)) {
            if(backup) File::Rename(WString::FromChars(backup),WString::FromChars(dest));
            ok=false;
            break;
        }
        changes.push_back({dest,backup});
    }
    ok=ok && index(to);
    for(const auto& item:changes) {
        if(!ok) File::Remove(WString::FromChars(item.target));
        if(item.backup) {
            if(ok) File::Remove(WString::FromChars(item.backup));
            else File::Rename(WString::FromChars(item.backup),WString::FromChars(item.target));
        }
    }
    if(ok && creating) {
        // An initial R0 belongs to its outer creation until state.json is saved.
        creating->dirs.insert(creating->dirs.end(),tx.dirs.begin(),tx.dirs.end());
        for(const auto& item:changes) creating->files.push_back(item.target);
        creating->files.push_back(F::join(to,"zayapp_index.json",false));
    }
    tx.done=ok;
    return ok;
}
} // AppSite
