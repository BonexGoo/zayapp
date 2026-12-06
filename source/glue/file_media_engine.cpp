#include "file_media_engine.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <limits>
#include <mutex>
#include <set>
#include <thread>

namespace BOSS { namespace FileMedia {
namespace fs = std::filesystem;
namespace {
std::string lower(std::string s) {
    for(char& c:s) if(c>='A'&&c<='Z') c=char(c-'A'+'a');
    return s;
}
fs::path native(const std::string& s) { return fs::u8path(s); }
std::string text(const fs::path& p) { return p.u8string(); }
bool digit(unsigned char c) { return c>='0'&&c<='9'; }
std::uint32_t big32(const unsigned char* p) {
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
}
std::uint32_t little32(const unsigned char* p) {
    return (std::uint32_t(p[3])<<24)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[1])<<8)|p[0];
}
bool dimensions(const std::vector<unsigned char>& b, std::string& ext, int& w, int& h) {
    static const unsigned char pngSignature[]={137,80,78,71,13,10,26,10};
    if(b.size()>=33 && std::equal(b.begin(),b.begin()+8,pngSignature) &&
       big32(b.data()+8)==13 && std::equal(b.begin()+12,b.begin()+16,"IHDR")) {
        const auto x=big32(b.data()+16),y=big32(b.data()+20);
        if(x>16384||y>16384||!x||!y) return false;
        w=int(x);h=int(y);ext="png";return true;
    }
    if(b.size()>=54 && b[0]=='B'&&b[1]=='M'&&little32(b.data()+14)>=40) {
        const auto x=std::int32_t(little32(b.data()+18)),y=std::int32_t(little32(b.data()+22));
        if(x<=0||x>16384||y==0||y>16384||y< -16384)return false;
        w=x;h=y<0?-y:y;ext="bmp";return true;
    }
    if(b.size()<4||b[0]!=0xff||b[1]!=0xd8)return false;
    std::size_t i=2;
    while(i+1<b.size()) {
        if(b[i++]!=0xff)return false;
        while(i<b.size()&&b[i]==0xff)++i;
        if(i==b.size())return false;
        const auto m=b[i++];
        if(m==0xd9||m==0xda)return false;
        if(m==0x01||(m>=0xd0&&m<=0xd7))continue;
        if(i+2>b.size())return false;
        const std::size_t n=std::size_t(b[i])*256+b[i+1];
        if(n<2||i+n>b.size())return false;
        const bool sof=(m>=0xc0&&m<=0xcf&&m!=0xc4&&m!=0xc8&&m!=0xcc);
        if(sof) {
            if(n<8)return false;
            h=int(b[i+3])*256+b[i+4];w=int(b[i+5])*256+b[i+6];
            if(w<1||h<1||w>16384||h>16384)return false;
            ext="jpg";return true;
        }
        i+=n;
    }
    return false;
}
}

bool NaturalLess(const std::string& a,const std::string& b) {
    const auto x=lower(a),y=lower(b);std::size_t i=0,j=0;
    while(i<x.size()&&j<y.size()) {
        if(digit(static_cast<unsigned char>(x[i]))&&digit(static_cast<unsigned char>(y[j]))) {
            const auto ia=i,ja=j;
            while(i<x.size()&&x[i]=='0')++i;
            while(j<y.size()&&y[j]=='0')++j;
            const auto is=i,js=j;
            while(i<x.size()&&digit(static_cast<unsigned char>(x[i])))++i;
            while(j<y.size()&&digit(static_cast<unsigned char>(y[j])))++j;
            if(i-is!=j-js)return i-is<j-js;
            const auto c=x.compare(is,i-is,y,js,j-js);
            if(c)return c<0;
            if(i-ia!=j-ja)return i-ia<j-ja;
        } else {
            const auto c=static_cast<unsigned char>(x[i]),d=static_cast<unsigned char>(y[j]);
            if(c!=d)return c<d;
            ++i;++j;
        }
    }
    if(i!=x.size()||j!=y.size())return i==x.size();
    return a<b;
}

Directory OpenDirectory(const std::string& requested,const std::string& extensions) {
    Directory out;
#if defined(__EMSCRIPTEN__)
    (void)requested;(void)extensions;out.error="UNSUPPORTED_PLATFORM";return out;
#else
    std::error_code ec;
    if(requested.empty()){out.error="INVALID_PATH";return out;}
    const auto root=fs::canonical(native(requested),ec);
    if(ec||!fs::is_directory(root,ec)||ec){out.error="DIRECTORY_UNAVAILABLE";return out;}
    out.root=text(root);out.title=text(root.filename());
    if(out.title.empty())out.title=out.root;
    std::set<std::string> filters;
    std::string word;
    const auto add=[&]{if(!word.empty()){if(word.front()=='.')word.erase(0,1);filters.insert(lower(word));word.clear();}};
    for(char c:extensions) {
        if(c==','||c==';'||c==' ')add();
        else word+=c;
    }
    add();
    const bool all=filters.empty()||filters.count("*")>0;
    fs::directory_iterator it(root,ec),end;
    if(ec){out.error="PERMISSION_DENIED";return out;}
    while(it!=end) {
        const auto p=it->path();
        const auto st=it->symlink_status(ec);
        if(!ec&&fs::is_regular_file(st)&&!fs::is_symlink(st)) {
            auto ext=lower(text(p.extension()));
            if(!ext.empty())ext.erase(0,1);
            if(all||filters.count(ext)) {
                Entry e;e.name=text(p.filename());e.path=text(p);e.extension=ext;
                e.bytes=fs::file_size(p,ec);
                if(!ec){e.modified=fs::last_write_time(p,ec);if(!ec)out.entries.push_back(std::move(e));}
                if(out.entries.size()>MaxDirectoryItems){out.entries.clear();out.error="DIRECTORY_LIMIT_EXCEEDED";return out;}
            }
        }
        ec.clear();it.increment(ec);
        if(ec){out.entries.clear();out.error="DIRECTORY_CHANGED";return out;}
    }
    std::sort(out.entries.begin(),out.entries.end(),[](const Entry&a,const Entry&b){return NaturalLess(a.name,b.name);});
    return out;
#endif
}

int FindName(const Directory& dir,const std::string& exactName) {
    for(std::size_t i=0;i<dir.entries.size();++i)if(dir.entries[i].name==exactName)return int(i);
    return -1;
}

ImageBytes ReadImage(const Entry& entry,const std::string& root) {
    ImageBytes out;out.name=entry.name;
#if defined(__EMSCRIPTEN__)
    (void)root;out.error="UNSUPPORTED_PLATFORM";return out;
#else
    std::error_code ec;const auto p=native(entry.path);
    const auto st=fs::symlink_status(p,ec);
    if(ec||!fs::is_regular_file(st)||fs::is_symlink(st)){out.error="FILE_UNAVAILABLE";return out;}
    const auto actual=fs::canonical(p,ec);
    if(ec||actual.parent_path()!=native(root)){out.error="PATH_CHANGED";return out;}
    const auto size=fs::file_size(p,ec);
    if(ec||size!=entry.bytes||fs::last_write_time(p,ec)!=entry.modified||ec){out.error="FILE_CHANGED";return out;}
    if(!size||size>MaxFileBytes){out.error="IMAGE_FILE_LIMIT";return out;}
    std::ifstream stream(p,std::ios::binary);
    if(!stream){out.error="PERMISSION_DENIED";return out;}
    out.bytes.resize(std::size_t(size));
    stream.read(reinterpret_cast<char*>(out.bytes.data()),std::streamsize(size));
    if(std::uint64_t(stream.gcount())!=size){out.bytes.clear();out.error="READ_FAILED";return out;}
    if(fs::file_size(p,ec)!=entry.bytes||ec||fs::last_write_time(p,ec)!=entry.modified||ec){out.bytes.clear();out.error="FILE_CHANGED";return out;}
    if(!dimensions(out.bytes,out.extension,out.width,out.height)){out.bytes.clear();out.error="IMAGE_FORMAT_UNSUPPORTED";return out;}
    if(std::uint64_t(out.width)*std::uint64_t(out.height)>MaxImagePixels){out.bytes.clear();out.error="IMAGE_PIXEL_LIMIT";return out;}
    return out;
#endif
}

ImageBytes ReadImagePath(const std::string& fullPath) {
    ImageBytes out;
#if defined(__EMSCRIPTEN__)
    (void)fullPath;out.error="UNSUPPORTED_PLATFORM";return out;
#else
    std::error_code ec;const auto path=native(fullPath);
    if(fullPath.empty()||!path.is_absolute()){out.error="INVALID_PATH";return out;}
    const auto status=fs::symlink_status(path,ec);
    if(fullPath.empty()||ec||fs::is_symlink(status)||!fs::is_regular_file(status)) {out.error="FILE_UNAVAILABLE";return out;}
    const auto actual=fs::canonical(path,ec);
    if(ec){out.error="FILE_UNAVAILABLE";return out;}
    Entry e;e.path=text(actual);e.name=text(actual.filename());e.extension=lower(text(actual.extension()));
    e.bytes=fs::file_size(actual,ec);
    if(ec){out.error="FILE_UNAVAILABLE";return out;}
    e.modified=fs::last_write_time(actual,ec);
    if(ec){out.error="FILE_UNAVAILABLE";return out;}
    return ReadImage(e,text(actual.parent_path()));
#endif
}

ImageHeader ReadImageHeader(const Entry& entry,const std::string& root,const std::atomic<bool>* canceled) {
    ImageHeader out;
#if defined(__EMSCRIPTEN__)
    (void)entry;(void)root;(void)canceled;out.error="UNSUPPORTED_PLATFORM";return out;
#else
    const auto stopped=[&]{return canceled&&canceled->load(std::memory_order_relaxed);};
    if(stopped()){out.error="OPERATION_CANCELED";return out;}
    std::error_code ec;const auto p=native(entry.path);
    const auto st=fs::symlink_status(p,ec);
    if(ec||!fs::is_regular_file(st)||fs::is_symlink(st)){out.error="FILE_UNAVAILABLE";return out;}
    const auto actual=fs::canonical(p,ec);
    if(ec||actual.parent_path()!=native(root)){out.error="PATH_CHANGED";return out;}
    const auto size=fs::file_size(p,ec);
    if(ec||size!=entry.bytes||fs::last_write_time(p,ec)!=entry.modified||ec){out.error="FILE_CHANGED";return out;}
    if(!size||size>MaxFileBytes){out.error="IMAGE_FILE_LIMIT";return out;}
    std::ifstream stream(p,std::ios::binary);
    if(!stream){out.error="PERMISSION_DENIED";return out;}
    // JPEG APP/COM payloads can be large. Seek over them; never allocate/read
    // the compressed image just to obtain its SOF dimensions.
    std::size_t probes=0;
    const auto readAt=[&](std::uint64_t offset,unsigned char* bytes,std::size_t count) {
        if(stopped()){out.error="OPERATION_CANCELED";return false;}
        if(++probes>65536){out.error="IMAGE_HEADER_LIMIT";return false;}
        if(offset>size||count>size-offset)return false;
        stream.clear();stream.seekg(std::streamoff(offset),std::ios::beg);
        if(!stream){out.error="READ_FAILED";return false;}
        stream.read(reinterpret_cast<char*>(bytes),std::streamsize(count));
        if(std::size_t(stream.gcount())!=count){out.error="READ_FAILED";return false;}
        return true;
    };
    const auto parse=[&]() {
        unsigned char first[54]{};const auto count=std::size_t(std::min<std::uint64_t>(54,size));
        if(!readAt(0,first,count))return false;
        static const unsigned char pngSignature[]={137,80,78,71,13,10,26,10};
        if(count>=33&&std::equal(first,first+8,pngSignature)&&big32(first+8)==13&&std::equal(first+12,first+16,"IHDR")) {
            const auto w=big32(first+16),h=big32(first+20);
            if(!w||!h||w>16384||h>16384)return false;
            out.width=int(w);out.height=int(h);return true;
        }
        if(count>=54&&first[0]=='B'&&first[1]=='M'&&little32(first+14)>=40) {
            const auto w=std::int32_t(little32(first+18)),h=std::int32_t(little32(first+22));
            if(w<=0||w>16384||h==0||h>16384||h< -16384)return false;
            out.width=w;out.height=h<0?-h:h;return true;
        }
        if(count<4||first[0]!=0xff||first[1]!=0xd8)return false;
        std::uint64_t pos=2;
        while(pos+1<size) {
            unsigned char marker=0;
            if(!readAt(pos++,&marker,1)||marker!=0xff)return false;
            do {if(!readAt(pos++,&marker,1))return false;}while(marker==0xff);
            if(marker==0||marker==0xd8||marker==0xd9||marker==0xda)return false;
            if(marker==0x01||(marker>=0xd0&&marker<=0xd7))continue;
            unsigned char length[2];if(!readAt(pos,length,2))return false;
            const auto n=std::uint64_t(length[0])*256+length[1];
            if(n<2||n>size-pos)return false;
            const bool sof=marker>=0xc0&&marker<=0xcf&&marker!=0xc4&&marker!=0xc8&&marker!=0xcc;
            if(sof) {
                unsigned char fields[6];if(n<8||!readAt(pos+2,fields,6))return false;
                out.height=int(fields[1])*256+fields[2];out.width=int(fields[3])*256+fields[4];
                return out.width>0&&out.height>0&&out.width<=16384&&out.height<=16384;
            }
            pos+=n;
        }
        return false;
    };
    if(!parse()&&out.error.empty())out.error="IMAGE_FORMAT_UNSUPPORTED";
    if(out.error.empty()&&std::uint64_t(out.width)*std::uint64_t(out.height)>MaxImagePixels)out.error="IMAGE_PIXEL_LIMIT";
    if(stopped())out.error="OPERATION_CANCELED";
    else if(fs::file_size(p,ec)!=entry.bytes||ec||fs::last_write_time(p,ec)!=entry.modified||ec)out.error="FILE_CHANGED";
    if(!out.error.empty())out.width=out.height=0;
    return out;
#endif
}

struct LayoutCache::State {
    struct Plan {std::vector<PageGroup> groups;std::vector<int> owner;};
    explicit State(std::shared_ptr<const Directory> value):directory(std::move(value)){}
    std::shared_ptr<const Directory> directory;
    std::atomic<bool> canceled{false};
    std::mutex mutex;
    bool started=false,done=false;
    std::string failure;
    std::vector<ImageHeader> headers;
    Plan paired; // capacity=1 uses direct indexing into the same header cache.
    static void Run(const std::shared_ptr<State>& self) {
        try {
            std::vector<ImageHeader> headers;headers.reserve(self->directory->entries.size());
            for(const auto& entry:self->directory->entries) {
                if(self->canceled.load(std::memory_order_relaxed))return;
                ImageHeader h;
                try{h=ReadImageHeader(entry,self->directory->root,&self->canceled);}
                catch(...){h.error="READ_FAILED";}
                headers.push_back(std::move(h));
            }
            Plan plan;
            {
                plan.owner.resize(headers.size());plan.groups.reserve(headers.size());
                const auto single=[&](std::size_t i) {
                    const auto& h=headers[i];return h.error.empty()&&h.width>0&&h.height>0&&h.width<=h.height;
                };
                for(std::size_t i=0;i<headers.size();) {
                    if(self->canceled.load(std::memory_order_relaxed))return;
                    const auto& h=headers[i];PageGroup group;group.index=int(i);group.count=1;
                    group.spread=h.error.empty()&&h.width>h.height;
                    if(single(i)&&i+1<headers.size()&&single(i+1))group.count=2;
                    const auto ordinal=int(plan.groups.size());
                    for(int n=0;n<group.count;++n)plan.owner[i+std::size_t(n)]=ordinal;
                    plan.groups.push_back(group);i+=std::size_t(group.count);
                }
            }
            std::lock_guard<std::mutex> lock(self->mutex);
            if(self->canceled.load(std::memory_order_relaxed))return;
            self->headers=std::move(headers);self->paired=std::move(plan);self->done=true;
        } catch(...) {
            std::lock_guard<std::mutex> lock(self->mutex);self->failure="LAYOUT_SCAN_FAILED";self->done=true;
        }
    }
};

LayoutCache::LayoutCache(std::shared_ptr<const Directory> directory):state_(std::make_shared<State>(std::move(directory))){}
LayoutCache::~LayoutCache(){Cancel();}
void LayoutCache::Cancel(){state_->canceled.store(true,std::memory_order_relaxed);}
LayoutResult LayoutCache::Query(int index,int capacity) {
    LayoutResult out;
    const auto fail=[&](const char* code){out.state="failed";out.error=code;return out;};
    if(capacity!=1&&capacity!=2)return fail("INVALID_CAPACITY");
    const auto self=state_;
    if(!self->directory)return fail("DIRECTORY_SESSION_NOT_FOUND");
    if(index<0||std::size_t(index)>=self->directory->entries.size())return fail("INDEX_OUT_OF_RANGE");
    std::lock_guard<std::mutex> lock(self->mutex);
    if(self->canceled.load(std::memory_order_relaxed))return fail("OPERATION_CANCELED");
    if(!self->started) {
        self->started=true;
#if defined(__EMSCRIPTEN__)
        self->failure="UNSUPPORTED_PLATFORM";self->done=true;
#else
        // Only the shared snapshot/state is captured. No host, UI object or
        // LayoutCache address survives in this worker; destruction only cancels.
        try{std::thread([self]{State::Run(self);}).detach();}
        catch(...){self->failure="LAYOUT_WORKER_UNAVAILABLE";self->done=true;}
#endif
        if(!self->failure.empty())return fail(self->failure.c_str());
        return out;
    }
    if(!self->done)return out;
    if(!self->failure.empty())return fail(self->failure.c_str());
    out.state="ready";
    if(capacity==1) {
        const auto group=[&](int i) {
            PageGroup g;if(i<0||std::size_t(i)>=self->headers.size())return g;
            const auto& h=self->headers[std::size_t(i)];g.index=i;g.count=1;
            g.spread=h.error.empty()&&h.width>h.height;return g;
        };
        out.current=group(index);out.previous=group(index-1);out.next=group(index+1);
    } else {
        const auto& plan=self->paired;const auto ordinal=plan.owner[std::size_t(index)];
        out.current=plan.groups[std::size_t(ordinal)];
        if(ordinal>0)out.previous=plan.groups[std::size_t(ordinal-1)];
        if(std::size_t(ordinal+1)<plan.groups.size())out.next=plan.groups[std::size_t(ordinal+1)];
    }
    return out;
}

std::string PathKey(const std::string& canonicalRoot) {
    static const char* hex="0123456789abcdef";std::string key="p";key.reserve(1+canonicalRoot.size()*2);
    for(unsigned char c:canonicalRoot){key+=hex[c>>4];key+=hex[c&15];}return key;
}

std::string JsonQuote(const std::string& s) {
    std::string r="\"";static const char* digits="0123456789abcdef";
    for(const auto c:s) {
        const auto u=static_cast<unsigned char>(c);
        if(c=='"'||c=='\\'){r+='\\';r+=c;}
        else if(u<32){r+="\\u00";r+=digits[u>>4];r+=digits[u&15];}
        else r+=c;
    }
    return r+'"';
}
std::string EntryJson(const Entry& e,int i) {
    return "{\"index\":"+std::to_string(i)+",\"name\":"+JsonQuote(e.name)+",\"path\":"+JsonQuote(e.path)+
        ",\"extension\":"+JsonQuote(e.extension)+",\"bytes\":"+std::to_string(e.bytes)+",\"kind\":\"file\"}";
}
} }
