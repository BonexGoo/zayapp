#pragma once
#include <string>
#include <string_view>

// bx261219  Per-view edit buffer. Neither the password nor a copy of it is
// a widget variable, editor comment, GLUE argument, debug log or render string.
namespace SiteDeploy {
class SecretEntry {
    static constexpr size_t limit=1024;
    std::string value;
    size_t caret=0;
    bool rejected=false;

    static bool tail(unsigned char c) {return (c&0xc0)==0x80;}
    size_t before(size_t i) const {
        if(i) --i;
        while(i && tail(value[i]))--i;
        return i;
    }
    size_t after(size_t i) const {
        if(i<value.size())++i;
        while(i<value.size() && tail(value[i]))++i;
        return i;
    }
    void wipe(size_t begin) {
        volatile char* p=value.data();
        for(auto i=begin;i<value.size();++i)p[i]=0;
    }
    void remove(size_t begin,size_t end) {
        if(begin>=end)return;
        const auto n=value.size()-(end-begin);
        for(size_t i=begin,j=end;j<value.size();++i,++j)value[i]=value[j];
        wipe(n);
        value.resize(n);caret=begin;
    }
public:
    SecretEntry(){value.reserve(limit);}
    SecretEntry(const SecretEntry&)=delete;
    SecretEntry& operator=(const SecretEntry&)=delete;
    ~SecretEntry(){clear();}
    void clear() {
        wipe(0);value.clear();caret=0;rejected=false;
    }
    const std::string& bytes() const {return value;}
    bool invalid() const {return rejected;}
    bool empty() const {return value.empty();}
    void insert(std::string_view text) {
        if(rejected || text.empty())return;
        // Reject a paste as a whole. Never silently save a truncated secret
        // or reuse a saved password when the user supplied an invalid value.
        if(text.size()>limit-value.size()){rejected=true;return;}
        for(unsigned char ch:text)if(ch<32 || ch==127){rejected=true;return;}
        value.insert(caret,text.data(),text.size());
        caret+=text.size();
    }
    void key(int code,int ch) {
        if((code==37 && !ch)||code==16777234)caret=before(caret);
        else if((code==39 && !ch)||code==16777236)caret=after(caret);
        else if((code==36 && !ch)||code==16777232)caret=0;
        else if((code==35 && !ch)||code==16777233)caret=value.size();
        else if(ch==8 || code==16777219 || code==8) {
            remove(before(caret),caret);
        } else if(ch==127 || code==16777223 || (code==46 && !ch)) {
            remove(caret,after(caret));
        } else if(ch>=32 && ch<127) {
            const char c=static_cast<char>(ch);
            insert(std::string_view(&c,1));
        } else if(ch<0 || ch>127)rejected=true; // BOSS key events contain only byte 0. Use paste for UTF-8.
    }
    std::string mask(bool focus) const {
        std::string visible;
        for(size_t i=0;i<value.size();i=after(i)) {
            if(focus && i==caret)visible+='|';
            visible+=u8"\u2022";
        }
        if(focus && caret==value.size())visible+='|';
        return visible;
    }
};
} // namespace SiteDeploy
