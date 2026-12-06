#include "uv_apng_engine.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <list>
#include <utility>

namespace BOSS { namespace UvApng {
namespace {
std::uint32_t be32(const std::uint8_t* p) {
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|
        (std::uint32_t(p[2])<<8)|p[3];
}
std::uint16_t be16(const std::uint8_t* p) {
    return std::uint16_t((unsigned(p[0])<<8)|p[1]);
}
bool fail(std::string& error,const char* code) { error=code; return false; }

// Small bounded RFC1950/RFC1951 decoder. Destination size is known from IHDR;
// no input can request arbitrary output growth or allocate a whole animation.
struct Bits {
    const std::uint8_t* data;
    std::size_t size, position=0;
    std::size_t cursor=0;
    std::uint64_t reservoir=0;
    unsigned available=0;
    bool peek(unsigned count,unsigned& value) {
        if(count>24 || position>size*8 || count>size*8-position) return false;
        while(available<count){reservoir|=std::uint64_t(data[cursor++])<<available;available+=8;}
        value=unsigned(reservoir)&((1u<<count)-1u);
        return true;
    }
    void consume(unsigned count) {reservoir>>=count;available-=count;position+=count;}
    bool read(unsigned count,unsigned& value) {
        if(!peek(count,value))return false;
        consume(count);return true;
    }
    void align() {unsigned ignored=0;read(unsigned((8-position%8)%8),ignored);}
    bool copyBytes(std::uint8_t* destination,std::size_t count) {
        if(position%8||position/8>size||count>size-position/8)return false;
        std::memcpy(destination,data+position/8,count);
        position+=count*8;cursor=position/8;reservoir=0;available=0;return true;
    }
};
struct Huffman {
    struct Node { int child[2]={-1,-1}; int symbol=-1; };
    struct Fast {std::uint16_t symbol=0;std::uint8_t length=0;};
    std::vector<Node> nodes;
    std::array<Fast,512> fast{};
    bool build(const std::vector<unsigned>& lengths, bool allow_empty=false) {
        std::array<unsigned,16> count{};
        unsigned used=0;
        for(unsigned n:lengths) { if(n>15)return false; if(n){++count[n];++used;} }
        nodes.clear();nodes.emplace_back();fast.fill(Fast());
        if(!used)return allow_empty;
        int available=1;
        for(unsigned n=1;n<=15;++n) {available=available*2-int(count[n]);if(available<0)return false;}
        std::array<unsigned,16> next{};unsigned code=0;
        for(unsigned n=1;n<=15;++n) {code=(code+count[n-1])<<1;next[n]=code;}
        for(std::size_t s=0;s<lengths.size();++s)if(lengths[s]) {
            const unsigned length=lengths[s], canonical=next[length]++;
            if(length<=9) {
                unsigned reversed=0;
                for(unsigned bit=0;bit<length;++bit)reversed|=((canonical>>(length-1-bit))&1u)<<bit;
                for(unsigned i=reversed;i<fast.size();i+=1u<<length)
                    fast[i]={std::uint16_t(s),std::uint8_t(length)};
            }
            int node=0;
            // Deflate transmits Huffman codes most-significant bit first even
            // though integer bit fields use least-significant bit first.
            for(unsigned bit=length;bit>0;--bit) {
                if(nodes[std::size_t(node)].symbol>=0)return false;
                const unsigned branch=(canonical>>(bit-1))&1u;
                int child=nodes[std::size_t(node)].child[branch];
                if(child<0) {
                    child=int(nodes.size());nodes[std::size_t(node)].child[branch]=child;
                    nodes.emplace_back();
                }
                node=child;
            }
            auto& leaf=nodes[std::size_t(node)];
            if(leaf.symbol>=0||leaf.child[0]>=0||leaf.child[1]>=0)return false;
            leaf.symbol=int(s);
        }
        return true;
    }
    bool decode(Bits& bits,unsigned& symbol) const {
        unsigned lookahead=0;
        if(bits.peek(9,lookahead)&&fast[lookahead].length) {
            const auto entry=fast[lookahead];bits.consume(entry.length);symbol=entry.symbol;return true;
        }
        int node=0;
        for(unsigned depth=0;depth<=15;++depth) {
            if(nodes[std::size_t(node)].symbol>=0){symbol=unsigned(nodes[std::size_t(node)].symbol);return true;}
            unsigned bit=0;if(depth==15||!bits.read(1,bit))return false;
            node=nodes[std::size_t(node)].child[bit];if(node<0)return false;
        }
        return false;
    }
};
bool inflate(const std::vector<std::uint8_t>& input, std::size_t expected,
    std::vector<std::uint8_t>& output,std::string& error) {
    if(input.size()<6)return fail(error,"ZLIB_TRUNCATED");
    const unsigned cmf=input[0],flg=input[1];
    if((cmf&15u)!=8u||(cmf>>4)>7u||((cmf<<8)|flg)%31u||(flg&32u))
        return fail(error,"ZLIB_HEADER_UNSUPPORTED");
    const std::size_t window=std::size_t(1)<<(8+(cmf>>4));
    Bits bits{input.data()+2,input.size()-6,0};
    output.resize(expected);std::size_t written=0;
    unsigned final=0;
    do {
        unsigned type=0;if(!bits.read(1,final)||!bits.read(2,type))return fail(error,"DEFLATE_TRUNCATED");
        if(type==0) {
            bits.align();unsigned length=0,inverse=0;
            if(!bits.read(16,length)||!bits.read(16,inverse)||((length^inverse)&65535u)!=65535u)
                return fail(error,"DEFLATE_STORED_BLOCK");
            if(length>expected-written)return fail(error,"DEFLATE_OUTPUT_LIMIT");
            if(!bits.copyBytes(output.data()+written,length))return fail(error,"DEFLATE_TRUNCATED");
            written+=length;
            continue;
        }
        if(type==3)return fail(error,"DEFLATE_RESERVED_BLOCK");
        std::vector<unsigned> literal_lengths, distance_lengths;
        if(type==1) {
            literal_lengths.resize(288,8);
            std::fill(literal_lengths.begin()+144,literal_lengths.begin()+256,9);
            std::fill(literal_lengths.begin()+256,literal_lengths.begin()+280,7);
            distance_lengths.resize(32,5);
        } else {
            unsigned nl=0,nd=0,nc=0;
            if(!bits.read(5,nl)||!bits.read(5,nd)||!bits.read(4,nc))return fail(error,"DEFLATE_TRUNCATED");
            nl+=257;nd+=1;nc+=4;if(nl>286)return fail(error,"DEFLATE_HUFFMAN_INVALID");
            static const unsigned order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            std::vector<unsigned> code_lengths(19,0);
            for(unsigned i=0;i<nc;++i)if(!bits.read(3,code_lengths[order[i]]))return fail(error,"DEFLATE_TRUNCATED");
            Huffman code_tree;if(!code_tree.build(code_lengths))return fail(error,"DEFLATE_HUFFMAN_INVALID");
            std::vector<unsigned> all;all.reserve(nl+nd);
            while(all.size()<nl+nd) {
                unsigned symbol=0;if(!code_tree.decode(bits,symbol))return fail(error,"DEFLATE_HUFFMAN_INVALID");
                if(symbol<16){all.push_back(symbol);continue;}
                unsigned extra=0,repeat=0,value=0;
                if(symbol==16){if(all.empty()||!bits.read(2,extra))return fail(error,"DEFLATE_HUFFMAN_INVALID");repeat=3+extra;value=all.back();}
                else if(symbol==17){if(!bits.read(3,extra))return fail(error,"DEFLATE_TRUNCATED");repeat=3+extra;}
                else if(symbol==18){if(!bits.read(7,extra))return fail(error,"DEFLATE_TRUNCATED");repeat=11+extra;}
                else return fail(error,"DEFLATE_HUFFMAN_INVALID");
                if(repeat>nl+nd-all.size())return fail(error,"DEFLATE_HUFFMAN_INVALID");
                all.insert(all.end(),repeat,value);
            }
            literal_lengths.assign(all.begin(),all.begin()+nl);
            distance_lengths.assign(all.begin()+nl,all.end());
            if(!literal_lengths[256])return fail(error,"DEFLATE_END_CODE_MISSING");
        }
        Huffman literals,distances;
        if(!literals.build(literal_lengths)||!distances.build(distance_lengths,true))
            return fail(error,"DEFLATE_HUFFMAN_INVALID");
        static const unsigned length_base[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
        static const unsigned length_extra[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
        static const unsigned distance_base[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
        static const unsigned distance_extra[]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
        for(;;) {
            unsigned symbol=0;if(!literals.decode(bits,symbol))return fail(error,"DEFLATE_LITERAL_INVALID");
            if(symbol<256){if(written==expected)return fail(error,"DEFLATE_OUTPUT_LIMIT");output[written++]=std::uint8_t(symbol);continue;}
            if(symbol==256)break;
            if(symbol>285)return fail(error,"DEFLATE_LENGTH_INVALID");
            unsigned extra=0;if(!bits.read(length_extra[symbol-257],extra))return fail(error,"DEFLATE_TRUNCATED");
            const unsigned length=length_base[symbol-257]+extra;
            unsigned distance_code=0;if(!distances.decode(bits,distance_code)||distance_code>=30)return fail(error,"DEFLATE_DISTANCE_INVALID");
            if(!bits.read(distance_extra[distance_code],extra))return fail(error,"DEFLATE_TRUNCATED");
            const std::size_t distance=distance_base[distance_code]+extra;
            if(distance>written||distance>window)return fail(error,"DEFLATE_DISTANCE_INVALID");
            if(length>expected-written)return fail(error,"DEFLATE_OUTPUT_LIMIT");
            auto* destination=output.data()+written;
            if(distance==1)std::memset(destination,destination[-1],length);
            else if(distance>=length)std::memcpy(destination,destination-distance,length);
            else {
                // Seed one period, then double only disjoint initialized spans.
                // This preserves overlapping LZ semantics without byte push_back.
                std::memcpy(destination,destination-distance,distance);
                std::size_t copied=distance;
                while(copied<length){const auto n=std::min(copied,std::size_t(length)-copied);std::memcpy(destination+copied,destination,n);copied+=n;}
            }
            written+=length;
        }
    } while(!final);
    if(written!=expected)return fail(error,"DEFLATE_OUTPUT_SIZE");
    if((bits.position+7)/8!=bits.size)return fail(error,"DEFLATE_TRAILING_DATA");
    std::uint32_t a=1,b=0;
    // RFC1950 Adler32 NMAX=5552 keeps both sums within uint32 before modulo.
    for(std::size_t begin=0;begin<output.size();begin+=5552) {
        const auto end=std::min(output.size(),begin+5552);
        for(auto i=begin;i<end;++i){a+=output[i];b+=a;}
        a%=65521u;b%=65521u;
    }
    if(((b<<16)|a)!=be32(input.data()+input.size()-4))return fail(error,"ZLIB_ADLER_MISMATCH");
    return true;
}
int paeth(int a,int b,int c) {
    const int p=a+b-c,da=std::abs(p-a),db=std::abs(p-b),dc=std::abs(p-c);
    return da<=db&&da<=dc?a:db<=dc?b:c;
}
bool unfilter(const std::vector<std::uint8_t>& filtered,Frame& frame,std::string& error) {
    const auto stride=std::size_t(frame.width)*4;
    frame.rgba.resize(stride*frame.height);
    for(std::uint32_t y=0;y<frame.height;++y) {
        const auto* src=filtered.data()+std::size_t(y)*(stride+1);
        const unsigned filter=*src++;if(filter>4)return fail(error,"PNG_FILTER_INVALID");
        auto* dst=frame.rgba.data()+std::size_t(y)*stride;
        const auto* prior=y?dst-stride:nullptr;
        if(filter==0||(filter==2&&!prior)){std::memcpy(dst,src,stride);continue;}
        if(filter==1||(filter==4&&!prior)) {
            std::uint8_t r=0,g=0,b=0,a=0;
            for(std::size_t x=0;x<stride;x+=4) {
                r=std::uint8_t(r+src[x]);g=std::uint8_t(g+src[x+1]);b=std::uint8_t(b+src[x+2]);a=std::uint8_t(a+src[x+3]);
                dst[x]=r;dst[x+1]=g;dst[x+2]=b;dst[x+3]=a;
            }
        } else if(filter==2) {
            for(std::size_t x=0;x<stride;++x)dst[x]=std::uint8_t(src[x]+prior[x]);
        } else if(filter==3) {
            for(std::size_t x=0;x<4;++x)dst[x]=std::uint8_t(src[x]+(prior?prior[x]:0)/2);
            for(std::size_t x=4;x<stride;++x)dst[x]=std::uint8_t(src[x]+(int(dst[x-4])+(prior?prior[x]:0))/2);
        } else {
            for(std::size_t x=0;x<4;++x)dst[x]=std::uint8_t(src[x]+prior[x]);
            for(std::size_t x=4;x<stride;++x)dst[x]=std::uint8_t(src[x]+paeth(dst[x-4],prior[x],prior[x-4]));
        }
    }
    return true;
}
}

std::uint32_t Crc32(const std::uint8_t* bytes,std::size_t count) {
    static const auto table=[] {
        std::array<std::uint32_t,256> result{};
        for(std::uint32_t i=0;i<256;++i){auto c=i;for(unsigned k=0;k<8;++k)c=(c&1)?0xedb88320u^(c>>1):c>>1;result[i]=c;}
        return result;
    }();
    std::uint32_t crc=0xffffffffu;
    for(std::size_t i=0;i<count;++i)crc=table[(crc^bytes[i])&255u]^(crc>>8);
    return crc^0xffffffffu;
}

struct Decoder::State {
    struct Piece {std::size_t offset,size;};
    struct Encoded {std::vector<Piece> pieces;std::size_t bytes=0;double start=0,duration=0;};
    struct Cached {std::size_t index;std::shared_ptr<Frame> frame;};
    Limits limits;Info info;std::vector<std::uint8_t> bytes;
    std::vector<Encoded> frames;std::list<Cached> cache;std::uint64_t decodes=0;
    explicit State(Limits l):limits(l){limits.cached_frames=std::max(std::size_t(1),std::min(std::size_t(2),limits.cached_frames));}
};
Decoder::Decoder(Limits limits):state_(new State(limits)){}
Decoder::~Decoder()=default;
Decoder::Decoder(Decoder&&) noexcept=default;
Decoder& Decoder::operator=(Decoder&&) noexcept=default;
void Decoder::Clear(){const auto limits=state_->limits;state_.reset(new State(limits));}
const Info& Decoder::GetInfo()const{return state_->info;}
std::size_t Decoder::InputBytes()const{return state_->bytes.size();}
std::uint64_t Decoder::DecodeCount()const{return state_->decodes;}
std::size_t Decoder::CachedBytes()const{std::size_t n=0;for(const auto& c:state_->cache)n+=c.frame->rgba.size();return n;}

bool Decoder::Open(std::vector<std::uint8_t> bytes,std::string& error) {
    error.clear();Clear();auto& s=*state_;
    static const std::uint8_t signature[]={137,80,78,71,13,10,26,10};
    if(bytes.size()<8||std::memcmp(bytes.data(),signature,8))return fail(error,"PNG_SIGNATURE_INVALID");
    if(bytes.size()>s.limits.max_input_bytes)return fail(error,"APNG_INPUT_LIMIT");
    bool ihdr=false,actl=false,idat=false,ended=false,idat_closed=false;
    std::uint32_t declared=0,sequence=0;std::size_t offset=8;
    std::vector<State::Encoded> frames;Info info;
    while(offset<bytes.size()) {
        if(bytes.size()-offset<12)return fail(error,"PNG_CHUNK_TRUNCATED");
        const auto length=be32(bytes.data()+offset);
        if(std::size_t(length)>bytes.size()-offset-12)return fail(error,"PNG_CHUNK_TRUNCATED");
        const auto* type=bytes.data()+offset+4;const auto* p=type+4;
        for(unsigned i=0;i<4;++i)if(!((type[i]>='A'&&type[i]<='Z')||(type[i]>='a'&&type[i]<='z')))
            return fail(error,"PNG_CHUNK_TYPE_INVALID");
        if((type[2]&32u)!=0)return fail(error,"PNG_CHUNK_TYPE_INVALID");
        if(Crc32(type,std::size_t(length)+4)!=be32(p+length))return fail(error,"PNG_CRC_MISMATCH");
        const std::string name(reinterpret_cast<const char*>(type),4);
        if(!ihdr&&name!="IHDR")return fail(error,"PNG_IHDR_ORDER");
        if(name=="IHDR") {
            if(ihdr||length!=13||offset!=8)return fail(error,"PNG_IHDR_INVALID");
            info.width=be32(p);info.height=be32(p+4);
            if(!info.width||!info.height||info.width>s.limits.max_dimension||info.height>s.limits.max_dimension||
                std::uint64_t(info.width)*info.height>s.limits.max_frame_pixels)return fail(error,"APNG_DIMENSION_LIMIT");
            if(p[8]!=8||p[9]!=6||p[10]!=0||p[11]!=0||p[12]!=0)return fail(error,"PNG_RAW_RGBA8_REQUIRED");
            ihdr=true;
        } else if(name=="acTL") {
            if(actl||idat||length!=8)return fail(error,"APNG_ACTL_INVALID");
            declared=be32(p);if(!declared||declared>s.limits.max_frames)return fail(error,"APNG_FRAME_LIMIT");
            actl=true;
        } else if(name=="fcTL") {
            if(!actl||length!=26||be32(p)!=sequence++)return fail(error,"APNG_SEQUENCE_INVALID");
            if(!frames.empty()&&frames.back().pieces.empty())return fail(error,"APNG_EMPTY_FRAME");
            if(frames.size()>=declared)return fail(error,"APNG_FRAME_COUNT");
            if(be32(p+4)!=info.width||be32(p+8)!=info.height||be32(p+12)||be32(p+16)||p[24]!=0||p[25]!=0)
                return fail(error,"APNG_FULL_SOURCE_NONE_REQUIRED");
            const auto numerator=be16(p+20),denominator=be16(p+22);
            const double duration=double(numerator)/double(denominator?denominator:100);
            if(duration<=0||duration>60||info.duration+duration>3600)return fail(error,"APNG_DELAY_INVALID");
            State::Encoded frame;frame.start=info.duration;frame.duration=duration;
            info.last_frame_start=frame.start;info.duration+=duration;frames.push_back(std::move(frame));
            if(idat)idat_closed=true;
        } else if(name=="IDAT") {
            if(!actl||frames.size()!=1||idat_closed||!length)return fail(error,"APNG_IDAT_ORDER");
            idat=true;frames.back().pieces.push_back({offset+8,length});frames.back().bytes+=length;
        } else if(name=="fdAT") {
            if(!idat||frames.size()<2||length<5||be32(p)!=sequence++)return fail(error,"APNG_FDAT_ORDER");
            idat_closed=true;frames.back().pieces.push_back({offset+12,length-4});frames.back().bytes+=length-4;
        } else if(name=="IEND") {
            if(length||!actl||!idat||frames.size()!=declared||frames.back().pieces.empty())return fail(error,"APNG_FRAME_COUNT");
            ended=true;offset+=12;break;
        } else {
            if(name=="gAMA"||name=="cHRM"||name=="iCCP"||name=="sRGB"||name=="cICP")return fail(error,"APNG_COLOR_METADATA_FORBIDDEN");
            if(name=="tRNS")return fail(error,"PNG_RGBA_TRNS_INVALID");
            if((type[0]&32u)==0)return fail(error,"PNG_CRITICAL_CHUNK_UNSUPPORTED");
            if(idat&&frames.size()==1)idat_closed=true;
        }
        offset+=std::size_t(length)+12;
    }
    if(!ended||offset!=bytes.size())return fail(error,"PNG_IEND_OR_TRAILING_DATA");
    info.frames=declared;s.info=info;s.frames=std::move(frames);s.bytes=std::move(bytes);return true;
}

std::size_t Decoder::FrameAt(double seconds)const {
    const auto& frames=state_->frames;if(frames.empty()||!std::isfinite(seconds)||seconds<=0)return 0;
    auto it=std::upper_bound(frames.begin(),frames.end(),seconds,
        [](double t,const State::Encoded& f){return t+1e-9<f.start;});
    return it==frames.begin()?0:std::size_t(it-frames.begin()-1);
}
std::shared_ptr<const Frame> Decoder::Decode(std::size_t index,std::string& error) {
    error.clear();auto& s=*state_;
    if(index>=s.frames.size()){error="APNG_FRAME_INDEX";return {};}
    for(auto it=s.cache.begin();it!=s.cache.end();++it)if(it->index==index){auto value=it->frame;s.cache.splice(s.cache.begin(),s.cache,it);return value;}
    // Evict before allocating the next raw frame, not after it is decoded.
    while(s.cache.size()>=s.limits.cached_frames)s.cache.pop_back();
    const auto& encoded=s.frames[index];std::vector<std::uint8_t> compressed;compressed.reserve(encoded.bytes);
    for(const auto& piece:encoded.pieces)compressed.insert(compressed.end(),s.bytes.begin()+std::ptrdiff_t(piece.offset),s.bytes.begin()+std::ptrdiff_t(piece.offset+piece.size));
    auto frame=std::make_shared<Frame>();frame->width=s.info.width;frame->height=s.info.height;
    std::vector<std::uint8_t> filtered;
    if(!inflate(compressed,(std::size_t(frame->width)*4+1)*frame->height,filtered,error)||!unfilter(filtered,*frame,error))return {};
    s.cache.push_front({index,frame});++s.decodes;
    while(s.cache.size()>s.limits.cached_frames)s.cache.pop_back();
    return frame;
}

namespace {
bool valid(const TextureView& t) {
    const std::size_t channels=t.channels==Channels::RGB||t.channels==Channels::BGR?3:4;
    return t.pixels&&t.width&&t.height&&t.width<=16384&&t.height<=16384&&t.stride>=std::size_t(t.width)*channels;
}
void pixel(const TextureView& t,std::uint32_t x,std::uint32_t y,std::uint8_t* out) {
    if(t.bottom_up)y=t.height-1-y;
    const bool three=t.channels==Channels::RGB||t.channels==Channels::BGR;
    const auto* p=t.pixels+std::size_t(y)*t.stride+std::size_t(x)*(three?3:4);
    const bool reverse=t.channels==Channels::BGRA||t.channels==Channels::BGR;
    out[0]=p[reverse?2:0];out[1]=p[1];out[2]=p[reverse?0:2];out[3]=three?255:p[3];
}
void sample(const TextureView& t,unsigned u,unsigned v,Sampling sampling,double aspect,std::uint8_t* out) {
    double uu=double(u)/4095.0,vv=double(v)/4095.0;
    if(t.region!=SourceRegion::Full) {
        // Contain the complete scan in a two-leaf virtual spread, then select
        // its physical half. Keep the center continuous even for odd widths.
        uu=(uu+(t.region==SourceRegion::SpreadRight?1.0:0.0))*0.5;
        aspect*=2;
    }
    if(aspect>0) {
        const double original=double(t.width)/t.height;
        if(original>aspect){const double fraction=aspect/original;vv=(vv-(1-fraction)/2)/fraction;}
        else {const double fraction=original/aspect;uu=(uu-(1-fraction)/2)/fraction;}
        if(uu<0||uu>1||vv<0||vv>1){std::fill(out,out+4,std::uint8_t(255));return;}
    }
    const double x=std::max(0.0,std::min(double(t.width-1),uu*t.width-0.5));
    const double y=std::max(0.0,std::min(double(t.height-1),vv*t.height-0.5));
    if(sampling==Sampling::Nearest){pixel(t,std::uint32_t(x+0.5),std::uint32_t(y+0.5),out);return;}
    const auto x0=std::uint32_t(x),y0=std::uint32_t(y);
    const auto x1=std::min(t.width-1,x0+1),y1=std::min(t.height-1,y0+1);
    const double fx=x-x0,fy=y-y0;
    std::uint8_t p[4][4];pixel(t,x0,y0,p[0]);pixel(t,x1,y0,p[1]);pixel(t,x0,y1,p[2]);pixel(t,x1,y1,p[3]);
    const double weight[]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy};
    for(unsigned c=0;c<4;++c){double value=0;for(unsigned i=0;i<4;++i)value+=weight[i]*p[i][c];out[c]=std::uint8_t(std::min(255.0,value+0.5));}
}
}
bool Compose(const Frame& map,const TextureView& a,const TextureView& b,Sampling sampling,Frame& display,std::string& error,double source_aspect) {
    error.clear();
    if(!std::isfinite(source_aspect)||source_aspect<0||source_aspect>16)return fail(error,"UV_SOURCE_ASPECT_INVALID");
    if(!map.width||!map.height||std::uint64_t(map.width)*map.height>4u*1024u*1024u||map.rgba.size()!=std::size_t(map.width)*map.height*4)
        return fail(error,"UV_MAP_INVALID");
    display.width=map.width;display.height=map.height;display.rgba.resize(map.rgba.size());
    for(std::size_t i=0;i<map.rgba.size();i+=4) {
        const auto* p=map.rgba.data()+i;auto* out=display.rgba.data()+i;
        if(p[3]==100||p[3]==200) {
            const auto& texture=p[3]==100?a:b;
            if(!valid(texture))return fail(error,p[3]==100?"UV_TEXTURE_A_UNAVAILABLE":"UV_TEXTURE_B_UNAVAILABLE");
            if(texture.region!=SourceRegion::Full&&texture.region!=SourceRegion::SpreadLeft&&texture.region!=SourceRegion::SpreadRight)
                return fail(error,"UV_SOURCE_REGION_INVALID");
            const unsigned packed=(unsigned(p[0])<<16)|(unsigned(p[1])<<8)|p[2];
            sample(texture,packed>>12,packed&4095u,sampling,source_aspect,out);
        } else std::memcpy(out,p,4);
    }
    return true;
}
} }
