#include <boss.hpp>
#include "glue_uv_apng.hpp"
#include "uv_apng_engine.hpp"
#include "file_media_bridge.hpp"
#include "file_media_engine.hpp"
#include "pointer_area_state.hpp"
#include <element/boss_image.hpp>
#include <format/boss_bmp.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace UV=BOSS::UvApng;
namespace FM=BOSS::FileMedia;
namespace PA=BOSS::PointerArea;
using ResourceFunction=std::function<bool(chars,const Image*&,sint32&,sint32&)>;
constexpr std::size_t CacheInputLimit=96u*1024u*1024u;
constexpr std::size_t CacheAssetLimit=2;

bool assetNameValid(const std::string& asset) {
    if(asset.empty()||asset.size()>1024||asset.front()=='/'||asset.find(':')!=std::string::npos||asset.find('\\')!=std::string::npos)return false;
    std::size_t begin=0;
    while(begin<asset.size()) {
        const auto end=asset.find('/',begin);
        const auto part=asset.substr(begin,end==std::string::npos?end:end-begin);
        if(part.empty()||part=="."||part=="..")return false;
        if(end==std::string::npos)break;begin=end+1;
    }
    return true;
}
bool domNameValid(const String& dom) {
    return dom.Left(2)=="d."&&dom.Length()>2&&dom.Length()<=250&&dom.Right(1)!=".";
}
bool sourceRegion(const std::string& name,UV::SourceRegion& region) {
    if(name=="full")region=UV::SourceRegion::Full;
    else if(name=="spread_left")region=UV::SourceRegion::SpreadLeft;
    else if(name=="spread_right")region=UV::SourceRegion::SpreadRight;
    else return false;
    return true;
}
struct CachedAsset {
    UV::Decoder decoder;
    std::uint64_t touched=0;
    Image output;
    std::size_t frame=std::size_t(-1);
    std::string source_a,source_b;
    const void* bitmap_a=nullptr;
    const void* bitmap_b=nullptr;
    std::uint64_t revision_a=0,revision_b=0;
    UV::SourceRegion region_a=UV::SourceRegion::Full,region_b=UV::SourceRegion::Full;
    UV::Sampling sampling=UV::Sampling::Nearest;
    double aspect=-1;
    bool ordinary_rgba=false;
};
struct Source {
    UV::TextureView pixels;
    const void* bitmap=nullptr;
    std::uint64_t revision=0;
};
struct Runtime {
    ZayGlue::Host host;
    ZayObject* view;
    const ZayWidget* widget;
    String viewname;
    std::shared_ptr<ResourceFunction> find_resource;
    std::map<std::string,std::unique_ptr<CachedAsset>> assets;
    std::map<std::string,PA::State> pointers;
    std::uint64_t clock=0;
    std::string last_asset,last_error;
    explicit Runtime(const ZayGlue::Bindings& b):host(b.host),view(b.view),widget(b.widget),viewname(b.viewname),
        find_resource(b.host.Find<bool(chars,const Image*&,sint32&,sint32&)>("resource.find_image")) {}

    std::size_t inputBytes() const {std::size_t result=0;for(const auto& item:assets)result+=item.second->decoder.InputBytes();return result;}
    std::size_t decodedBytes() const {std::size_t result=0;for(const auto& item:assets)result+=item.second->decoder.CachedBytes();return result;}
    void release(const std::string& asset) {
        if(asset.empty())assets.clear();else assets.erase(asset);
        last_error.clear();
    }
    CachedAsset* prepare(const std::string& asset) {
        last_asset=asset;last_error.clear();
        if(!host.IsAlive()){last_error="UV_HOST_CLOSED";return nullptr;}
        if(!assetNameValid(asset)){last_error="UV_ASSET_NAME_INVALID";return nullptr;}
        const auto found=assets.find(asset);
        if(found!=assets.end()){found->second->touched=++clock;return found->second.get();}
        auto file=Asset::OpenForRead(asset.c_str());
        if(!file){last_error="UV_ASSET_UNAVAILABLE";return nullptr;}
        const auto size=Asset::Size(file);
        if(size<=0||std::size_t(size)>CacheInputLimit){Asset::Close(file);last_error="APNG_INPUT_LIMIT";return nullptr;}
        while(!assets.empty()&&(assets.size()>=CacheAssetLimit||inputBytes()+std::size_t(size)>CacheInputLimit)) {
            auto oldest=assets.begin();
            for(auto it=assets.begin();it!=assets.end();++it)if(it->second->touched<oldest->second->touched)oldest=it;
            assets.erase(oldest);
        }
        // The asset handle closes even if allocating the input buffer fails.
        std::vector<std::uint8_t> bytes;
        try {bytes.resize(std::size_t(size));}
        catch(...){Asset::Close(file);last_error="UV_ALLOCATION_FAILED";return nullptr;}
        const auto read=Asset::Read(file,bytes.data(),size);Asset::Close(file);
        if(read!=size){last_error="UV_ASSET_READ_FAILED";return nullptr;}
        auto entry=std::unique_ptr<CachedAsset>(new CachedAsset);
        if(!entry->decoder.Open(std::move(bytes),last_error)||!entry->decoder.Decode(0,last_error))return nullptr;
        entry->touched=++clock;auto* result=entry.get();assets.emplace(asset,std::move(entry));return result;
    }
    Source source(const std::string& key,UV::SourceRegion region) const {
        if(key.empty()) {
            // Only an explicit empty source denotes a blank leaf. Missing or
            // not-yet-ready named slots still fail Compose's texture check.
            static const std::uint8_t white[]={255,255,255,255};
            Source result;result.bitmap=white;
            result.pixels={white,1,1,4,UV::Channels::RGBA,false,region};
            return result;
        }
        const Image* image=nullptr;std::uint64_t revision=0;
        if(key.compare(0,2,"r:")==0) {
            sint32 width=0,height=0;
            if(!find_resource||!(*find_resource)(key.c_str()+2,image,width,height))return {};
        } else {const auto borrowed=FM::BorrowImage(widget,key);image=borrowed.image;revision=borrowed.revision;}
        if(!image||!image->HasBitmap())return {};
        const auto bitmap=image->GetBitmap();
        const auto bits=Bmp::GetBitCount(bitmap);
        const auto width=Bmp::GetWidth(bitmap),height=Bmp::GetHeight(bitmap);
        if((bits!=32&&bits!=24)||width<=0||height<=0||width>16384||height>16384)return {};
        // Image's valid rectangle can differ from its backing bitmap (atlas).
        const auto left=image->L(),top=image->T(),right=image->R(),bottom=image->B();
        if(left<0||top<0||right>width||bottom>height||left>=right||top>=bottom)return {};
        const auto stride=(std::size_t(width)*std::size_t(bits/8)+3u)&~std::size_t(3);
        const auto* data=Bmp::GetBits(bitmap)+std::size_t(height-bottom)*stride+std::size_t(left)*std::size_t(bits/8);
        Source result;result.bitmap=bitmap;result.revision=revision;
        result.pixels={data,std::uint32_t(right-left),std::uint32_t(bottom-top),stride,
            bits==32?UV::Channels::BGRA:UV::Channels::BGR,true,region};
        return result;
    }
    bool draw(ZayPanel& panel,const std::string& asset,double seconds,const std::string& a,const std::string& b,
        const std::string& filter,double aspect,bool ordinary_rgba=false,
        const std::string& region_a="full",const std::string& region_b="full") {
        auto* entry=prepare(asset);if(!entry)return false;
        if(filter!="nearest"&&filter!="bilinear"){last_error="UV_SAMPLING_INVALID";return false;}
        UV::SourceRegion ra,rb;
        if(!sourceRegion(region_a,ra)||!sourceRegion(region_b,rb)){last_error="UV_SOURCE_REGION_INVALID";return false;}
        const auto sampling=filter=="bilinear"?UV::Sampling::Bilinear:UV::Sampling::Nearest;
        const auto index=entry->decoder.FrameAt(seconds);
        const auto sa=ordinary_rgba?Source():source(a,ra),sb=ordinary_rgba?Source():source(b,rb);
        if(entry->frame!=index||entry->source_a!=a||entry->source_b!=b||entry->sampling!=sampling||entry->aspect!=aspect||
            entry->bitmap_a!=sa.bitmap||entry->bitmap_b!=sb.bitmap||entry->revision_a!=sa.revision||entry->revision_b!=sb.revision||
            entry->region_a!=ra||entry->region_b!=rb||
            entry->ordinary_rgba!=ordinary_rgba) {
            const auto map=entry->decoder.Decode(index,last_error);if(!map)return false;
            UV::Frame composed;
            if(!ordinary_rgba&&!UV::Compose(*map,sa.pixels,sb.pixels,sampling,composed,last_error,aspect))return false;
            const UV::Frame& display=ordinary_rgba?*map:composed;
            const auto bitmap=Bmp::Create(4,sint32(display.width),sint32(display.height));
            auto* destination=Bmp::GetBits(bitmap);
            // Convert only final DISPLAY pixels to BOSS's bottom-up BGRA.
            // Raw UV frames never enter Image/Png/Animate, and never premultiply.
            for(std::uint32_t y=0;y<display.height;++y) {
                auto* row=destination+std::size_t(display.height-1-y)*display.width*4;
                const auto* src=display.rgba.data()+std::size_t(y)*display.width*4;
                for(std::uint32_t x=0;x<display.width;++x,row+=4,src+=4){row[0]=src[2];row[1]=src[1];row[2]=src[0];row[3]=src[3];}
            }
            Bmp::Remove(entry->output.ChangeBitmap(bitmap));
            entry->frame=index;entry->source_a=a;entry->source_b=b;entry->sampling=sampling;entry->aspect=aspect;
            entry->bitmap_a=sa.bitmap;entry->bitmap_b=sb.bitmap;entry->revision_a=sa.revision;entry->revision_b=sb.revision;
            entry->region_a=ra;entry->region_b=rb;
            entry->ordinary_rgba=ordinary_rgba;
        }
        panel.stretch(entry->output,Image::Build::Force);return true;
    }
    std::string status() const {
        const auto it=assets.find(last_asset);const UV::Info* info=it==assets.end()?nullptr:&it->second->decoder.GetInfo();
        const bool ready=last_error.empty()&&info;
        return std::string("{\"ok\":")+(ready?"1":"0")+",\"state\":"+FM::JsonQuote(ready?"ready":last_error.empty()?"idle":"failed")+
            ",\"asset\":"+FM::JsonQuote(last_asset)+",\"error_code\":"+FM::JsonQuote(last_error)+
            ",\"width\":"+std::to_string(info?info->width:0)+",\"height\":"+std::to_string(info?info->height:0)+
            ",\"frames\":"+std::to_string(info?info->frames:0)+",\"duration\":"+std::to_string(info?info->duration:0)+
            ",\"last_sec\":"+std::to_string(info?info->last_frame_start:0)+
            ",\"frame\":"+std::to_string(it!=assets.end()&&it->second->frame!=std::size_t(-1)?int(it->second->frame):-1)+
            ",\"input_bytes\":"+std::to_string(inputBytes())+",\"decoded_cache_bytes\":"+std::to_string(decodedBytes())+"}";
    }
    bool publish(const String& target,const std::string& json) {
        if(!host.IsAlive()||!domNameValid(target))return false;
        const Context value(ST_Json,SO_OnlyReference,json.c_str());const auto prefix=target.Offset(2)+'.';
        ZayWidgetDOM::RemoveVariables(prefix);ZayWidgetDOM::SetJson(value,prefix);view->invalidate();
        return value("ok").GetInt(0)!=0;
    }
    void pointerPublish(const std::string& key) {
        const auto it=pointers.find(key);if(it==pointers.end()||!host.IsAlive())return;
        const auto& s=it->second;const String dom(key.c_str());
        ZayWidgetDOM::SetValue(dom+".state",String("'")+PA::Name(s.phase)+"'");
        ZayWidgetDOM::SetValue(dom+".click.x",String::FromFloat(s.click_x));
        ZayWidgetDOM::SetValue(dom+".click.y",String::FromFloat(s.click_y));
        ZayWidgetDOM::SetValue(dom+".drag.x",String::FromFloat(s.drag_x));
        ZayWidgetDOM::SetValue(dom+".drag.y",String::FromFloat(s.drag_y));
        ZayWidgetDOM::SetValue(dom+".dragged",s.dragged?"1":"0");
        ZayWidgetDOM::SetValue(dom+".seq",String::FromInteger(sint64(s.sequence)));
        view->invalidate();
    }
    void pointerReset(const std::string& key) {
        for(auto& item:pointers)if(key.empty()||item.first==key)if(item.second.Cancel())pointerPublish(item.first);
        view->clearCapture();view->invalidate();
    }
};
template<class Params>void publishResult(const Params& p,const std::shared_ptr<Runtime>& runtime,int index) {
    const bool ok=runtime->publish(p.Param(index).ToText(),runtime->status());if(p.CanReturn())p.Return(ok?"1":"0");
}
}

ZAY_DECLARE_GLUE_CLASS("uv_apng",GlueUvApng)

bool GlueUvApng::Register(ZaySon& z,const ZayGlue::Bindings& context) {
    if(!context.view||!context.widget||!context.host.IsAlive())return false;
    const auto runtime=std::make_shared<Runtime>(context);
    ZayWidgetDOM::SetValue("program.uv_apng_api_version","1");
    ZayWidgetDOM::SetValue("program.pointer_area_api_version","1");
    z.AddGlue("uv_apng_prepare",ZAY_DECLARE_GLUE(p,runtime) {
        if(p.ParamCount()!=2)return;
        try{runtime->prepare((chars)p.Param(0).ToText());}
        catch(...){runtime->last_error="UV_ALLOCATION_OR_DECODE_FAILED";}
        publishResult(p,runtime,1);
    },"[Asset][ResultDom]","Validate raw RGBA8 APNG and decode its first frame");
    z.AddGlue("uv_apng_status",ZAY_DECLARE_GLUE(p,runtime) {
        if(p.ParamCount()==1)publishResult(p,runtime,0);
    },"[ResultDom]","Read last UV renderer result and bounded cache sizes");
    z.AddGlue("uv_apng_release",ZAY_DECLARE_GLUE(p,runtime) {
        if(p.ParamCount()<=1){runtime->release(p.ParamCount()?(chars)p.Param(0).ToText():"");runtime->view->invalidate();}
    },"#[Asset]","Release this widget's raw APNG cache and rendered output");
    z.AddGlue("pointer_area_reset",ZAY_DECLARE_GLUE(p,runtime) {
        if(p.ParamCount()>1)return;
        const String dom=p.ParamCount()?p.Param(0).ToText():String();
        if(!dom.Length()||domNameValid(dom))runtime->pointerReset(dom.Length()?(chars)dom.Offset(2):"");
    },"#[Dom]","Cancel active gestures and clear capture; late releases are ignored");
    z.AddComponent(ZayExtend::ComponentType::ContentWithParameter,"uv_apng",ZAY_DECLARE_COMPONENT(panel,p,runtime) {
        if(p.ParamCount()>=5&&p.ParamCount()<=8) {
            try{runtime->draw(panel,(chars)p.Param(0).ToText(),p.Param(1).ToFloat(),
                (chars)p.Param(2).ToText(),(chars)p.Param(3).ToText(),(chars)p.Param(4).ToText(),p.ParamCount()>=6?p.Param(5).ToFloat():0,false,
                p.ParamCount()>=7?(chars)p.Param(6).ToText():"full",p.ParamCount()>=8?(chars)p.Param(7).ToText():"full");}
            catch(...){runtime->last_error="UV_ALLOCATION_OR_DECODE_FAILED";}
        }
        return panel._push_pass();
    },"[Asset][Seconds][SourceA][SourceB][Sampling:'bilinear']#[SourceAspect:0][SourceARegion:'full'][SourceBRegion:'full']");
    z.AddComponent(ZayExtend::ComponentType::ContentWithParameter,"rgba_apng",ZAY_DECLARE_COMPONENT(panel,p,runtime) {
        if(p.ParamCount()==2) {
            try{runtime->draw(panel,(chars)p.Param(0).ToText(),p.Param(1).ToFloat(),"","","nearest",0,true);}
            catch(...){runtime->last_error="UV_ALLOCATION_OR_DECODE_FAILED";}
        }
        return panel._push_pass();
    },"[Asset][Seconds]","Ordinary straight RGBA APNG with the same two-frame bounded cache");
    z.AddComponent(ZayExtend::ComponentType::ContentWithParameter,"pointer_area",ZAY_DECLARE_COMPONENT(panel,p,runtime) {
        if(p.ParamCount()>=1&&p.ParamCount()<=2) {
            const String dom=p.Param(0).ToText();
            if(domNameValid(dom)) {
                const std::string key=(chars)dom.Offset(2);
                if(runtime->pointers.count(key)||runtime->pointers.size()<64) {
                    const double threshold=std::max(0.0,std::min(100.0,p.ParamCount()==2?p.Param(1).ToFloat():20));
                    const String name=runtime->viewname+".pointer_area."+dom;
                    ZAY_INNER_UI(panel,0,name,ZAY_GESTURE_VNTXY(v,n,t,x,y,runtime,key,threshold) {
                        if(!runtime->host.IsAlive())return;
                        auto& state=runtime->pointers[key];bool changed=false;
                        if(t==GT_Pressed) {
                            runtime->pointerReset("");state.Press(x,y);changed=true;
                        } else if(t==GT_InDragging||t==GT_OutDragging)changed=state.Move(x,y,threshold);
                        else if(t==GT_InReleased||t==GT_OutReleased||t==GT_CancelReleased)
                            changed=state.Release(x,y,threshold,t==GT_CancelReleased);
                        if(changed)runtime->pointerPublish(key);
                    });
                }
            }
        }
        return panel._push_pass();
    },"[Dom][Threshold:20]","pressed/dragging/released/canceled with final view-pixel coordinates");
    return true;
}
