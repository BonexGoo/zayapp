#pragma once
#include "glue_appsite.hpp"

namespace SiteDeploy {
namespace local_detail {
using namespace BOSS;
namespace F = LocalFiles;
using File = Platform::File;

inline bool sameApp(const String& root, const String& id) {
    Context deck;
    return GlueText::load(deck, F::read(F::join(root, "zayapp_deck.json", false)))
        && deck("version").GetText() == "zayapp_deck_v1"
        && deck("list")[0]("dom").GetText() == id
        && deck("list")[0]("script").GetText() == id + ".zay";
}

// Stage before replacing any public files. The destination can be a live
// project containing the revision itself, so never rename or prune its tree.
struct Update {
    struct Item {
        String target, stage, old;
        bool replaced = false, installed = false;
    };
    AppSite::detail::Install dirs;
    std::vector<Item> items;
    bool overwrite = false;

    bool prepare(const String& root, const String& rel, const String& source,
                 const String& indexText = String()) {
        const String target = F::join(root, rel);
        if(!target || !dirs.parent(target) || F::folder(target)) return false;
        if(!overwrite && F::file(target)) return false;
        char token[] = ".deploy-XXXXXXXXXXXX";
        if(!File::Tempname(token, sizeof(token)-1)) return false;
        const String temp = F::join(root, rel + token);
        const String old = F::join(root, rel + token + ".bak");
        if(!temp || !old || F::file(temp) || F::folder(temp) || F::file(old) || F::folder(old))
            return false;
        if(source ? !F::copy(source, temp) : (!indexText || !F::write(temp, indexText))) return false;
        items.push_back({target, temp, old});
        return true;
    }
    bool install(Item& item) {
        const auto target = WString::FromChars(item.target);
        if(F::file(item.target)) {
            if(!overwrite || !File::Rename(target, WString::FromChars(item.old))) return false;
            item.replaced = true;
        }
        item.installed = File::Rename(WString::FromChars(item.stage), target);
        return item.installed;
    }
    ~Update() {
        for(auto i = items.rbegin(); i != items.rend(); ++i) {
            if(dirs.done) {
                if(i->replaced) File::Remove(WString::FromChars(i->old));
                continue;
            }
            if(i->installed) File::Remove(WString::FromChars(i->target));
            else File::Remove(WString::FromChars(i->stage));
            // On a restore failure leave the backup intact.
            if(i->replaced) File::Rename(WString::FromChars(i->old), WString::FromChars(i->target));
        }
    }
};
} // namespace local_detail

inline bool publish(const BOSS::String& sourceAbs, const BOSS::String& parentAbs, const BOSS::String& id,
                    const BOSS::String& page=BOSS::String()) {
    using namespace local_detail;
    namespace pkg = AppSite::detail;
    if(!pkg::validId(id)) return false;
    const auto source = F::join(sourceAbs, "", false);
    const auto target = F::join(parentAbs, id);
    if(!source || !target || !target.CompareNoCase(source)
        || !target.Left(source.Length()+1).CompareNoCase(source + "/")) return false;
    pkg::Names assets;
    if(!sameApp(source, id) || !pkg::inventory(source, assets, false)) return false;

    Update tx;
    if(!tx.dirs.make(target)) return false;
    tx.overwrite = sameApp(target, id);
    for(const auto dir : pkg::roots) if(!tx.dirs.make(F::join(target, dir))) return false;
    for(const auto& rel : assets)
        if(!tx.prepare(target, rel, F::join(source, rel, false))) return false;
    //bx261219 Install the revision's page within the existing rollback transaction.
    for(const auto rel : pkg::headers) {
        if(page.Length() && String(rel)=="index.html") {
            if(!tx.prepare(target,rel,String(),page))return false;
        } else if(!tx.prepare(target, rel, F::join(source, rel, false))) return false;
    }
    for(auto& item : tx.items) if(!tx.install(item)) return false;

    // Rebuild from this revision's allowlist, not a directory scan. This
    // keeps old assets and unrelated local files out of the public index.
    Context doc;
    doc.At("version").Set("zayapp_index_v1");
    auto& rows = doc.At("list");
    for(const auto& rel : assets) {
        const auto path = F::join(target, rel, false);
        uint64 size=0, created=0, accessed=0, modified=0;
        if(!path || File::GetAttributes(WString::FromChars(path), &size, &created, &accessed, &modified)<0)
            return false;
        auto& row = rows.AtAdding();
        row.At("path").Set(rel);
        row.At("size").Set(String::FromInteger(size));
        row.At("mtime").Set(String::FromInteger(modified));
        row.At("ctime").Set(String::FromInteger(created));
        row.At("atime").Set(String::FromInteger(accessed));
    }
    if(!tx.prepare(target, "zayapp_index.json", String(), doc.SaveJson())) return false;
    tx.dirs.done = tx.install(tx.items.back());
    return tx.dirs.done;
}
} // namespace SiteDeploy
