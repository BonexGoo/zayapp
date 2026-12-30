#pragma once
// bx261217. Socket.IO order snapshot v1. No BOSS or platform dependencies.
// Keep wire types: missing, null, {}, [] and "1" have distinct meanings here.
#include <ctime>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ZayNodeSnapshot
{
    inline bool Digits(const std::string& s, size_t limit = 20)
    { return !s.empty() && s.size() <= limit && s.find_first_not_of("0123456789") == std::string::npos; }

    inline long long Expiry(const std::string& ticket, const std::string& scope)
    {
        if(scope != "CT" && scope != "MN") return 0;
        const size_t start = scope == "MN" ? 4 : 0;
        if(start && ticket.compare(0, start, "mn1.") != 0) return 0;
        const auto dot = ticket.find('.', start);
        if(dot == std::string::npos || ticket.size() - dot != 65 ||
            !Digits(ticket.substr(start, dot - start), 12) ||
            ticket.find_first_not_of("0123456789abcdef", dot + 1) != std::string::npos) return 0;
        long long expiry = 0;
        for(size_t i = start; i < dot; ++i) expiry = expiry * 10 + ticket[i] - '0';
        return expiry; // Only the server can verify the signature.
    }

    inline bool Live(long long expiry, long long now = std::time(nullptr))
    { return 0 < now && now < expiry; }

    struct Subscription
    {
        std::string room, table;
        long long expires = 0;
        void Configure(const std::string& ticket, const std::string& device)
        {
            expires = 0;
            if(!Digits(room)) return;
            if(ticket.compare(0, 4, "mn1.") == 0)
            {
                if(!Digits(table) || table[0] == '0' || device.empty() || device.size() > 128) return;
                for(unsigned char c : device) if(c < 32 || c == 127) return;
                expires = Expiry(ticket, "MN");
            }
            else if(table.empty()) expires = Expiry(ticket, "CT");
        }
        const char* List() const { return table.empty() ? "menuorder" : "menutableorder"; }
    };

    // Context's API cannot reliably distinguish a missing/empty array from {}.
    // This bounded reader validates before touching any target DOM and rejects
    // duplicate keys, embedded NULs, unsupported depth and trailing garbage.
    struct Json
    {
        enum Kind { Missing, Object, Array, Quoted, Number, Boolean, Null } kind = Missing;
        std::string key, value;
        std::vector<Json> children;
        const Json& Field(const char* name) const
        {
            static const Json missing;
            if(kind == Object)
                for(const auto& child : children) if(child.key == name) return child;
            return missing;
        }
        bool Is(const char* text) const { return kind == Quoted && value == text; }
        bool Scalar() const { return (kind == Quoted || kind == Number) && !value.empty(); }
        bool Id() const { return Scalar() && Digits(value); }
    };

    class Reader
    {
        const std::string& s;
        size_t i = 0, nodes = 0;
        char Peek() const { return i < s.size() ? s[i] : 0; }
        bool Take(char c) { if(Peek() != c) return false; ++i; return true; }
        void Space() { while(Peek() == ' ' || Peek() == '\n' || Peek() == '\r' || Peek() == '\t') ++i; }
        bool ReadDigits()
        {
            const size_t start = i;
            while('0' <= Peek() && Peek() <= '9') ++i;
            return start < i;
        }
        bool Hex4(unsigned& cp)
        {
            cp = 0;
            for(int j = 0; j < 4; ++j)
            {
                const char c = Peek();
                cp <<= 4;
                if('0' <= c && c <= '9') cp += c - '0';
                else if('a' <= c && c <= 'f') cp += c - 'a' + 10;
                else if('A' <= c && c <= 'F') cp += c - 'A' + 10;
                else return false;
                ++i;
            }
            return true;
        }
        bool Unicode(std::string& out)
        {
            unsigned cp;
            if(!Hex4(cp) || !cp) return false;
            if(0xd800 <= cp && cp <= 0xdfff)
            {
                unsigned low;
                if(cp >= 0xdc00 || !Take('\\') || !Take('u') || !Hex4(low) || low < 0xdc00 || low > 0xdfff)
                    return false;
                cp = 0x10000 + (cp - 0xd800) * 1024 + low - 0xdc00;
            }
            if(cp < 128) out += char(cp);
            else
            {
                if(cp < 2048) out += char(0xc0 | (cp >> 6));
                else
                {
                    if(cp < 65536) out += char(0xe0 | (cp >> 12));
                    else
                    {
                        out += char(0xf0 | (cp >> 18));
                        out += char(0x80 | ((cp >> 12) & 63));
                    }
                    out += char(0x80 | ((cp >> 6) & 63));
                }
                out += char(0x80 | (cp & 63));
            }
            return true;
        }
        bool Quoted(std::string& out)
        {
            if(!Take('"')) return false;
            while(!Take('"'))
            {
                if((unsigned char) Peek() < 32) return false;
                if(!Take('\\')) { out += s[i++]; continue; } // UTF-8 WebSocket text
                if(i >= s.size()) return false;
                switch(s[i++])
                {
                    case 'u': if(!Unicode(out)) return false; break;
                    case '"': case '/': case '\\': out += s[i - 1]; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    default: return false;
                }
            }
            return true;
        }
        bool Read(Json& dst, int depth)
        {
            if(depth > 14 || ++nodes > 200000) return false;
            Space();
            const size_t start = i;
            if(Peek() == '"') { dst.kind = Json::Quoted; return Quoted(dst.value); }
            if(Peek() == '{' || Peek() == '[')
            {
                const bool object = s[i++] == '{';
                dst.kind = object ? Json::Object : Json::Array;
                const char end = object ? '}' : ']';
                Space();
                if(Take(end)) return true;
                std::set<std::string> seen;
                do
                {
                    Json child;
                    if(object)
                    {
                        Space();
                        if(!Quoted(child.key) || child.key.size() > 256 || !seen.insert(child.key).second) return false;
                        Space();
                        if(!Take(':')) return false;
                    }
                    if(!Read(child, depth + 1)) return false;
                    dst.children.push_back(std::move(child));
                    Space();
                } while(Take(','));
                return Take(end);
            }
            if(s.compare(i, 4, "null") == 0) { dst.kind = Json::Null; i += 4; }
            else if(s.compare(i, 4, "true") == 0) { dst.kind = Json::Boolean; i += 4; }
            else if(s.compare(i, 5, "false") == 0) { dst.kind = Json::Boolean; i += 5; }
            else
            {
                dst.kind = Json::Number;
                Take('-');
                if(!Take('0') && !ReadDigits()) return false;
                if(Take('.') && !ReadDigits()) return false;
                if(Take('e') || Take('E'))
                {
                    if(!Take('+')) Take('-');
                    if(!ReadDigits()) return false;
                }
            }
            dst.value = s.substr(start, i - start);
            return true;
        }
    public:
        explicit Reader(const std::string& source) : s(source) {}
        bool Parse(Json& dst)
        {
            if(s.size() > 4 * 1024 * 1024 || !Read(dst, 0)) return false;
            Space();
            return i == s.size();
        }
    };

    inline bool ValidRow(const Json& row, const Subscription& sub)
    {
        const auto& id = row.Field("order_no");
        const auto& status = row.Field("order_status");
        const auto& options = row.Field("option_info");
        const auto& roomField = row.Field("branch_no");
        const auto& table = row.Field("table_no");
        if(row.kind != Json::Object || !id.Id() || id.value[0] == '0' ||
            !row.Field("item_status").Scalar() || options.kind != Json::Array ||
            (roomField.kind != Json::Missing && roomField.value != sub.room)) return false;
        if(sub.table.empty())
        {
            if(!table.Id() || !row.Field("order_sum").Scalar() ||
                !(status.Scalar() || row.Field("status").Scalar())) return false;
        }
        else if((table.kind != Json::Missing && table.value != sub.table) ||
            !(status.Is("O") || status.Is("C") || status.Is("D") || status.Is("T")) ||
            !row.Field("order_time").Scalar()) return false;
        for(const auto& option : options.children)
        {
            const auto& optId = option.Field("order_no");
            const auto& optBranch = option.Field("branch_no");
            if(option.kind != Json::Object ||
                (optId.kind != Json::Missing && optId.value != id.value) ||
                (optBranch.kind != Json::Missing && optBranch.value != sub.room) ||
                (!option.Field("menu_order_item_cal_seq").Id() && !option.Field("menu_order_item_seq").Id()))
                return false;
        }
        return true;
    }

    enum Result { Stale = -2, Ignore = -1, Fetch = 0, Apply = 1 };

    // Compare decimal strings, preserving all 19 revision digits even on WASM.
    // data.table is the origin of an edit and can differ from MN's bound table.
    inline Result Inspect(const Json& event, const Subscription& sub,
        const std::string& last, long long now, const Json*& rows, std::string& revision)
    {
        rows = nullptr;
        if(event.kind != Json::Array || event.children.empty() || !event.children[0].Is("system"))
            return Ignore;
        if(event.children.size() != 2) return Fetch;
        const auto& msg = event.children[1];
        const auto& data = msg.Field("data");
        const auto& cmd = data.Field("cmd");
        if((msg.Field("type").kind == Json::Quoted && !msg.Field("type").Is("received")) ||
            (cmd.kind == Json::Quoted && !cmd.Is("order") && !cmd.Is("q1"))) return Ignore;
        const auto& room = data.Field("roomname");
        const auto& roomField = data.Field("branch");
        if((room.Id() && room.value != sub.room) || (roomField.Id() && roomField.value != sub.room)) return Ignore;
        // The old standalone PHP emitter mapped an order to q1.
        // Only a fully typed "order" event is permitted to carry a snapshot.
        if(!cmd.Is("order") || !msg.Field("type").Is("received") ||
            !Live(sub.expires, now) || !room.Id() ||
            (roomField.kind != Json::Missing && roomField.kind != Json::Null && !roomField.Id())) return Fetch;
        const auto& detail = msg.Field("detail");
        const auto& v = detail.Field("v");
        const auto& owner = detail.Field("branch_no");
        const auto& scope = detail.Field("scope");
        const auto& table = detail.Field("table_no");
        const auto& rev = detail.Field("revision");
        if(owner.Id() && owner.value != sub.room) return Ignore;
        if(v.kind != Json::Number || v.value != "1" || owner.kind != Json::Quoted || owner.value != sub.room ||
            rev.kind != Json::Quoted || !Digits(rev.value, 19) || rev.value[0] == '0') return Fetch;
        if(sub.table.empty())
        {
            if((scope.kind != Json::Missing && !scope.Is("CT")) || table.kind != Json::Missing) return Fetch;
        }
        else if(!scope.Is("MN") || !table.Id() || table.value != sub.table) return Fetch;
        if(rev.value.size() < last.size() || (rev.value.size() == last.size() && rev.value <= last)) return Stale;
        const Json& list = detail.Field("response").Field(sub.List());
        if(list.kind != Json::Array || list.children.size() > 20000) return Fetch;
        for(const auto& row : list.children) if(!ValidRow(row, sub)) return Fetch;
        rows = &list;
        revision = rev.value;
        return Apply;
    }

    struct Join
    {
        Subscription sub;
        std::string normal, requested;

        // Default joining still stringifies every field. Only this explicit
        // subscription uses JSON true. Check ticket expiry on every connection.
        template<class Quote>
        void Build(const std::string& event,
            const std::vector<std::pair<std::string, std::string>>& fields, Quote quote)
        {
            if(event.empty()) return;
            std::string ticket, want, device;
            if(event == "join-user")
                for(const auto& entry : fields)
                {
                    if(entry.first == "roomname") sub.room = entry.second;
                    if(entry.first == "table_no") sub.table = entry.second;
                    if(entry.first == "device_id") device = entry.second;
                    if(entry.first == "want_detail") want = entry.second;
                    if(entry.first == "detail_ticket") ticket = entry.second;
                }
            const bool optIn = (want == "1" || want == "true") && !ticket.empty();
            if(optIn) sub.Configure(ticket, device);
            std::string body = "42[" + quote(event) + ",{";
            bool comma = false;
            for(const auto& entry : fields)
            {
                if(optIn && (entry.first == "detail_ticket" || entry.first == "want_detail" ||
                    entry.first == "table_no")) continue;
                if(comma) body += ',';
                body += quote(entry.first) + ':' + quote(entry.second);
                comma = true;
            }
            normal = body + "}]";
            if(!sub.expires) return;
            if(!sub.table.empty()) body += ",\"table_no\":" + quote(sub.table);
            requested = body + ",\"want_detail\":true,\"detail_ticket\":" + quote(ticket) + "}]";
        }

        bool CanRequest(const std::string& url, long long now) const
        { return !requested.empty() && (url.compare(0, 6, "wss://") == 0 || url.compare(0, 5, "ws://") == 0) && Live(sub.expires, now); }
    };

    inline std::string Redacted(const Json& frame)
    {
        if(frame.children.size() == 2 && frame.children[0].Is("system"))
        {
            const auto& msg = frame.children[1];
            if(msg.Field("type").Is("received") && msg.Field("data").Field("cmd").Is("order"))
            {
                const auto& rev = msg.Field("detail").Field("revision");
                std::string body = "[\"system\",{\"type\":\"received\",\"data\":{\"cmd\":\"order\"}";
                if(rev.kind == Json::Quoted && Digits(rev.value, 19))
                    body += ",\"detail\":{\"revision\":\"" + rev.value + "\",\"redacted\":true}";
                return body + "}]";
            }
        }
        return "[\"system\",{\"redacted\":true}]";
    }
}
