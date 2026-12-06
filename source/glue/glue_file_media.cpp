#include <boss.hpp>
#include "glue_file_media.hpp"
#include "file_media_engine.hpp"
#include "file_media_bridge.hpp"
#include <element/boss_image.hpp>
#include <service/boss_zay.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <exception>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>

namespace {
namespace FM = BOSS::FileMedia;
struct Services;
std::map<const ZayWidget*,std::weak_ptr<Services>>& servicesByWidget() {
    static std::map<const ZayWidget*,std::weak_ptr<Services>> records;return records;
}
constexpr std::uint64_t ResidentPixelBudget = 64ull * 1024 * 1024;
bool nativeAvailable() {
#if BOSS_WASM
    return false;
#else
    return true;
#endif
}
bool keyValid(const std::string& s) {
    if(s.empty()||s.size()>64)return false;
    for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
        (c>='0'&&c<='9')||c=='_'||c=='-'))return false;
    return true;
}
std::string error(const char* code) {return std::string("{\"ok\":0,\"state\":\"failed\",\"error_code\":")+FM::JsonQuote(code)+"}";}
struct Slot {
    std::string session,source,name,asset,state="loading",failure;
    int index=-1,width=0,height=0;
    std::uint64_t revision=0;
    std::unique_ptr<Image> image;
    std::future<FM::ImageBytes> work;
    ~Slot() {clearAsset();}
    void clearAsset() {
        image.reset();width=height=0;
        if(!asset.empty()) {
            std::error_code ec;
            const String root=Platform::File::RootForAssetsRem();
            std::filesystem::remove(std::filesystem::u8path(std::string((chars)root)+asset),ec);
            asset.clear();
        }
    }
    std::string json()const {
        return "{\"ok\":"+std::string(failure.empty()?"1":"0")+",\"state\":"+FM::JsonQuote(state)+
            ",\"session\":"+FM::JsonQuote(session)+",\"name\":"+FM::JsonQuote(name)+",\"index\":"+std::to_string(index)+
            ",\"width\":"+std::to_string(width)+",\"height\":"+std::to_string(height)+
            ",\"error_code\":"+FM::JsonQuote(failure)+"}";
    }
    void fail(const char* why){clearAsset();state="failed";failure=why;}
};
struct Services {
    BOSS::ZayGlue::Host host;
    ZayObject* view;
    const ZayWidget* widget;
    std::map<std::string,std::shared_ptr<const FM::Directory>> directories;
    std::map<std::string,std::unique_ptr<FM::LayoutCache>> layouts;
    std::map<std::string,std::shared_ptr<Slot>> slots;
    std::shared_ptr<std::atomic<unsigned>> activeReads=std::make_shared<std::atomic<unsigned>>(0);
    std::uint64_t identity;
    unsigned long long serial=0;
    explicit Services(const BOSS::ZayGlue::Bindings& b):host(b.host),view(b.view),widget(b.widget) {
        static std::atomic<std::uint64_t> next{0};identity=++next;
    }
    ~Services() {
        for(auto& layout:layouts)layout.second->Cancel();
        const auto it=servicesByWidget().find(widget);
        if(it!=servicesByWidget().end()&&it->second.expired())servicesByWidget().erase(it);
    }
    bool publish(const String& target,const std::string& json) {
        if(!host.IsAlive()||target.Left(2)!="d."||target.Length()<3||target.Right(1)==".")return false;
        const Context value(ST_Json,SO_OnlyReference,json.c_str());
        const String header=target.Offset(2)+'.';
        ZayWidgetDOM::RemoveVariables(header);ZayWidgetDOM::SetJson(value,header);
        if(view)view->invalidate();
        return value("ok").GetInt(1)!=0;
    }
    std::string open(const std::string& path,const std::string& filters) {
        if(!nativeAvailable())return error("UNSUPPORTED_PLATFORM");
        if(directories.size()>=4)return error("DIRECTORY_SESSION_LIMIT");
        auto d=FM::OpenDirectory(path,filters);
        if(!d.error.empty())return error(d.error.c_str());
        const auto id="dir_"+std::to_string(identity)+"_"+std::to_string(++serial);
        const auto json="{\"ok\":1,\"state\":\"ready\",\"session\":"+FM::JsonQuote(id)+
            ",\"root_path\":"+FM::JsonQuote(d.root)+",\"title\":"+FM::JsonQuote(d.title)+
            ",\"path_key\":"+FM::JsonQuote(FM::PathKey(d.root))+
            ",\"total\":"+std::to_string(d.entries.size())+",\"error_code\":\"\"}";
        directories.emplace(id,std::make_shared<const FM::Directory>(std::move(d)));return json;
    }
    std::string query(const std::string& id,int offset,int limit)const {
        const auto it=directories.find(id);if(it==directories.end())return error("DIRECTORY_SESSION_NOT_FOUND");
        const auto& e=it->second->entries;offset=std::max(0,offset);limit=std::max(1,std::min(200,limit));
        const auto end=std::min(e.size(),std::size_t(offset)+std::size_t(limit));
        std::string r="{\"ok\":1,\"offset\":"+std::to_string(offset)+",\"total\":"+std::to_string(e.size())+
            ",\"count\":"+std::to_string(end>std::size_t(offset)?end-std::size_t(offset):0)+",\"items\":[";
        for(auto i=std::size_t(offset);i<end;++i){if(i!=std::size_t(offset))r+=',';r+=FM::EntryJson(e[i],int(i));}
        return r+"]}";
    }
    std::string find(const std::string& id,const std::string& name)const {
        const auto it=directories.find(id);if(it==directories.end())return error("DIRECTORY_SESSION_NOT_FOUND");
        const auto index=FM::FindName(*it->second,name);
        return "{\"ok\":1,\"found\":"+std::to_string(index>=0?1:0)+",\"index\":"+std::to_string(index)+"}";
    }
    std::string layout(const std::string& id,int index,int capacity) {
        const auto it=directories.find(id);if(it==directories.end())return error("DIRECTORY_SESSION_NOT_FOUND");
        auto& cache=layouts[id];if(!cache)cache.reset(new FM::LayoutCache(it->second));
        const auto result=cache->Query(index,capacity);
        if(!result.error.empty())return error(result.error.c_str());
        const auto group=[](const FM::PageGroup& value) {
            return "{\"index\":"+std::to_string(value.index)+",\"count\":"+std::to_string(value.count)+
                ",\"spread\":"+(value.spread?"1":"0")+"}";
        };
        return "{\"ok\":1,\"state\":"+FM::JsonQuote(result.state)+",\"session\":"+FM::JsonQuote(id)+
            ",\"mode\":"+std::to_string(capacity)+
            ",\"requested_index\":"+std::to_string(index)+",\"current\":"+group(result.current)+
            ",\"previous\":"+group(result.previous)+",\"next\":"+group(result.next)+",\"error_code\":\"\"}";
    }
    std::string close(const std::string& id) {
        if(!directories.count(id))return error("DIRECTORY_SESSION_NOT_FOUND");
        layouts.erase(id); // Cancels its worker without joining on the UI thread.
        for(auto it=slots.begin();it!=slots.end();) {
            if(it->second->session==id)it=slots.erase(it);else ++it;
        }
        directories.erase(id);return "{\"ok\":1}";
    }
    template<class Reader>const char* startRead(Slot& slot,Reader reader) {
        const auto active=activeReads;
        if(active->fetch_add(1,std::memory_order_relaxed)>=8) {
            active->fetch_sub(1,std::memory_order_relaxed);return "IMAGE_BUSY";
        }
        try {
            std::promise<FM::ImageBytes> completion;slot.work=completion.get_future();
            // Promise-backed futures do not join a worker when their last UI
            // slot disappears. The worker owns only paths/bytes/counter, never
            // a Slot, SDK Image, Asset, host callback or Services pointer.
            std::thread([active,reader,completion=std::move(completion)]() mutable {
                try{completion.set_value(reader());}
                catch(...){try{completion.set_exception(std::current_exception());}catch(...){}}
                active->fetch_sub(1,std::memory_order_relaxed);
            }).detach();
        } catch(...) {
            active->fetch_sub(1,std::memory_order_relaxed);return "IMAGE_WORKER_UNAVAILABLE";
        }
        return nullptr;
    }
    std::string load(const std::string& id,int index,const std::string& slot) {
        if(!nativeAvailable())return error("UNSUPPORTED_PLATFORM");
        const auto it=directories.find(id);if(it==directories.end())return error("DIRECTORY_SESSION_NOT_FOUND");
        if(index<0||std::size_t(index)>=it->second->entries.size())return error("INDEX_OUT_OF_RANGE");
        if(!keyValid(slot))return error("INVALID_SLOT");
        if(!slots.count(slot)&&slots.size()>=8)return error("IMAGE_SLOT_LIMIT");
        const auto old=slots.find(slot);
        if(old!=slots.end()&&old->second->session==id&&old->second->index==index&&old->second->state!="failed")return old->second->json();
        // A prefetch slot and a visible slot share the same read/decode/Image.
        // Cross-slot promotion also preserves a prepared failure. A direct
        // retry of a sole failed slot still starts a new read as before.
        for(const auto& item:slots)if(item.first!=slot&&item.second->session==id&&item.second->index==index) {
            const auto shared=item.second;slots[slot]=shared;return shared->json();
        }
        // Limit discarded work during fast scrubbing. A cached promotion above
        // needs no new read and is safe even if the old destination is pending.
        if(old!=slots.end()&&old->second.use_count()==1&&old->second->work.valid()&&
           old->second->work.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return error("IMAGE_BUSY");
        auto s=std::make_shared<Slot>();s->session=id;s->index=index;
        const auto entry=it->second->entries[std::size_t(index)];const auto root=it->second->root;s->name=entry.name;
#if !BOSS_WASM
        if(const auto failure=startRead(*s,[entry,root]{return FM::ReadImage(entry,root);}))return error(failure);
#endif
        const auto result=s->json();slots[slot]=std::move(s);return result;
    }
    std::string poll(const std::string& key) {
        const auto found=slots.find(key);if(found==slots.end())return error("IMAGE_SLOT_NOT_FOUND");
        auto& s=*found->second;
        if(s.state!="loading"||!s.work.valid()||s.work.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return s.json();
        FM::ImageBytes b;
        try{b=s.work.get();}catch(...){s.fail("READ_FAILED");return s.json();}
        if(!b.error.empty()){s.fail(b.error.c_str());return s.json();}
        auto resident=std::uint64_t(b.width)*std::uint64_t(b.height);
        std::set<const Slot*> counted{&s};
        for(const auto& item:slots)if(counted.insert(item.second.get()).second)
            resident+=std::uint64_t(item.second->width)*std::uint64_t(item.second->height);
        if(resident>ResidentPixelBudget){s.fail("IMAGE_MEMORY_LIMIT");return s.json();}
        s.asset="file/media/"+std::to_string(identity)+"/"+std::to_string(++serial)+"."+b.extension;
        if(auto a=Asset::OpenForWrite(s.asset.c_str(),true)) {
            Asset::Write(a,b.bytes.data(),sint32(b.bytes.size()));Asset::Close(a);
        } else {s.fail("CACHE_UNAVAILABLE");return s.json();}
        s.image=std::unique_ptr<Image>(new Image);
        if(!s.image->SetName(s.asset.c_str()).Load()||!s.image->HasBitmap()){s.fail("IMAGE_DECODE_FAILED");return s.json();}
        s.width=s.image->GetWidth();s.height=s.image->GetHeight();
        if(s.width!=b.width||s.height!=b.height){s.fail("IMAGE_DIMENSION_MISMATCH");return s.json();}
        s.revision=serial;s.state="ready";return s.json();
    }
    std::string loadPath(const std::string& path,const std::string& slot) {
        if(!nativeAvailable())return error("UNSUPPORTED_PLATFORM");
        if(path.empty())return error("INVALID_PATH");
        if(!keyValid(slot))return error("INVALID_SLOT");
        if(!slots.count(slot)&&slots.size()>=8)return error("IMAGE_SLOT_LIMIT");
        const auto old=slots.find(slot);
        if(old!=slots.end()&&old->second->source==path&&old->second->state!="failed")return old->second->json();
        for(const auto& item:slots)if(item.first!=slot&&item.second->source==path) {
            const auto shared=item.second;slots[slot]=shared;return shared->json();
        }
        if(old!=slots.end()&&old->second.use_count()==1&&old->second->work.valid()&&
           old->second->work.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return error("IMAGE_BUSY");
        auto s=std::make_shared<Slot>();s->source=path;
        s->name=std::filesystem::u8path(path).filename().u8string();
#if !BOSS_WASM
        if(const auto failure=startRead(*s,[path]{return FM::ReadImagePath(path);}))return error(failure);
#endif
        const auto result=s->json();slots[slot]=std::move(s);return result;
    }
    void draw(ZayPanel& panel,const std::string& key,const std::string& fit,double zoom,double panx,double pany,const std::string& region) {
        const auto it=slots.find(key);if(it==slots.end())return;
        const auto& s=*it->second;
        if(s.state!="ready"||!s.image||s.width<1||s.height<1||panel.w()<=0||panel.h()<=0)return;
        if(region=="spread_left"||region=="spread_right") {
            // Fit the whole source into the two-leaf virtual canvas first.
            // Then select a physical half; neither RTL nor an odd image width
            // mirrors/resizes/crops the source into a separate image resource.
            const double leafWidth=panel.w(),leafHeight=panel.h();
            double ratio=std::min(leafWidth*2/s.width,leafHeight/s.height);
            if(fit=="cover")ratio=std::max(leafWidth*2/s.width,leafHeight/s.height);
            else if(fit=="width")ratio=leafWidth*2/s.width;else if(fit=="original")ratio=1;
            ratio*=std::max(0.1,std::min(8.0,zoom));
            const float w=float(s.width*ratio),h=float(s.height*ratio);
            const float x=float((leafWidth*2-w)/2+panx-(region=="spread_right"?leafWidth:0));
            const float y=float((fit=="width"?std::min(0.0,(leafHeight-h)/2):(leafHeight-h)/2)+pany);
            ZAY_INNER_SCISSOR(panel,0)
            ZAY_XYWH(panel,x,y,w,h)panel.stretch(*s.image,Image::Build::Force);
            return;
        }
        double ratio=std::min(double(panel.w())/s.width,double(panel.h())/s.height);
        if(fit=="cover")ratio=std::max(double(panel.w())/s.width,double(panel.h())/s.height);
        else if(fit=="width")ratio=double(panel.w())/s.width;else if(fit=="original")ratio=1;
        ratio*=std::max(0.1,std::min(8.0,zoom));
        const float w=float(s.width*ratio),h=float(s.height*ratio);
        const float x=float((panel.w()-w)/2+panx);
        const float y=float((fit=="width"?std::min(0.0,double(panel.h()-h)/2):double(panel.h()-h)/2)+pany);
        ZAY_XYWH(panel,x,y,w,h)panel.stretch(*s.image,Image::Build::Force);
    }
};
template<class P>void reply(const P& p,const std::shared_ptr<Services>& s,int target,const std::string& json) {
    const bool ok=s->publish(p.Param(target).ToText(),json);if(p.CanReturn())p.Return(ok?"1":"0");
}
}

namespace BOSS { namespace FileMedia {
BorrowedImage BorrowImage(const ZayWidget* widget,const std::string& slot) {
    const auto found=servicesByWidget().find(widget);
    if(found==servicesByWidget().end())return {};
    const auto service=found->second.lock();
    if(!service||!service->host.IsAlive())return {};
    const auto image=service->slots.find(slot);
    if(image==service->slots.end()||image->second->state!="ready")return {};
    return {image->second->image.get(),(service->identity<<32)^image->second->revision};
}
} }

ZAY_DECLARE_GLUE_CLASS("file_media", GlueFileMedia)

bool GlueFileMedia::Register(BOSS::ZaySon& z,const BOSS::ZayGlue::Bindings& context) {
    if(!context.view||!context.widget||!context.host.IsAlive())return false;
    const auto s=std::make_shared<Services>(context);
    servicesByWidget()[context.widget]=s;
    ZayWidgetDOM::SetValue("program.file_media_api_version","1");
    ZayWidgetDOM::SetValue("program.file_layout_api_version","1");
    z.AddGlue("file_media_capabilities",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==1)reply(p,s,0,std::string("{\"ok\":1,\"available\":")+(nativeAvailable()?"1":"0")+
            ",\"version\":1,\"natural_sort\":1,\"full_image\":1,\"max_page\":200,\"image_slots\":8,\"max_file_bytes\":"+
            std::to_string(FM::MaxFileBytes)+",\"max_image_pixels\":"+std::to_string(FM::MaxImagePixels)+
            ",\"extensions\":\"png,jpg,jpeg,bmp\",\"error_code\":"+FM::JsonQuote(nativeAvailable()?"":"UNSUPPORTED_PLATFORM")+"}");
    },"[ResultDom]","Query direct-directory and full-resolution image support");
    z.AddGlue("file_directory_open",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==3)reply(p,s,2,s->open((chars)p.Param(0).ToText(),(chars)p.Param(1).ToText()));
    },"[RootPath][Extensions:'png,jpg,jpeg,bmp'][ResultDom]","List direct child files in natural filename order");
    z.AddGlue("file_directory_query",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==4)reply(p,s,3,s->query((chars)p.Param(0).ToText(),p.Param(1).ToInteger(),p.Param(2).ToInteger()));
    },"[Session][Offset:0][Limit:100][ResultDom]","Read a bounded directory page");
    z.AddGlue("file_directory_layout",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==4)reply(p,s,3,s->layout((chars)p.Param(0).ToText(),p.Param(1).ToInteger(),p.Param(2).ToInteger()));
    },"[Session][Index:0][Capacity:2][ResultDom]","Poll canonical image groups without decoding image pixels");
    z.AddGlue("file_directory_find",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==3)reply(p,s,2,s->find((chars)p.Param(0).ToText(),(chars)p.Param(1).ToText()));
    },"[Session][ExactFilename][ResultDom]","Find a filename after rescanning a directory");
    z.AddGlue("file_directory_close",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==1||p.ParamCount()==2){const auto r=s->close((chars)p.Param(0).ToText());if(p.ParamCount()==2)reply(p,s,1,r);}
    },"[Session]#[ResultDom]","Release a directory session and its image slots");
    z.AddGlue("file_image_load",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==4)reply(p,s,3,s->load((chars)p.Param(0).ToText(),p.Param(1).ToInteger(),(chars)p.Param(2).ToText()));
    },"[Session][Index:0][Slot][ResultDom]","Load an original image asynchronously into a named slot");
    z.AddGlue("file_image_poll",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==2)reply(p,s,1,s->poll((chars)p.Param(0).ToText()));
    },"[Slot][ResultDom]","Read image state and finish decoding on the UI thread");
    z.AddGlue("file_image_load_path",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==3)reply(p,s,2,s->loadPath((chars)p.Param(0).ToText(),(chars)p.Param(1).ToText()));
    },"[FullPath][Slot][ResultDom]","Load one original image from a known local path");
    z.AddGlue("file_image_release",ZAY_DECLARE_GLUE(p,s) {
        if(p.ParamCount()==1||p.ParamCount()==2){s->slots.erase((chars)p.Param(0).ToText());if(p.ParamCount()==2)reply(p,s,1,"{\"ok\":1}");}
    },"[Slot]#[ResultDom]","Release one image and its temporary cache file");
    z.AddComponent(ZayExtend::ComponentType::ContentWithParameter,"file_image",ZAY_DECLARE_COMPONENT(panel,p,s) {
        if(p.ParamCount()>=1&&p.ParamCount()<=6)s->draw(panel,(chars)p.Param(0).ToText(),
            p.ParamCount()>1?(chars)p.Param(1).ToText():"contain",p.ParamCount()>2?p.Param(2).ToFloat():1,
            p.ParamCount()>3?p.Param(3).ToFloat():0,p.ParamCount()>4?p.Param(4).ToFloat():0,
            p.ParamCount()>5?(chars)p.Param(5).ToText():"full");
        return panel._push_pass();
    });
    return true;
}
