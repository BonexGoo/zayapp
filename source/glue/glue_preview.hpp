#pragma once
#include "glue_appsite.hpp"

// One native AppSite preview per session. Only a validated public snapshot
// is served. No request parameter is ever used for disk access.
namespace AppPreview {
using namespace BOSS;

class Session {
    using Server = Platform::Server;
    using Utility = Platform::Utility;
    struct AssetData { String name, data; };
    struct Peer { sint32 id; uint64 until; String header; bool answered; };
    std::vector<AssetData> files;
    std::vector<Peer> peers;
    id_server server = nullptr;
    String host, route;
    uint64 expires = 0;

    void close() {
        if(server) Server::Release(server);
        server = nullptr;
        files.clear();
        peers.clear();
    }
    bool load(const String& root, const String& id) {
        std::vector<String> names;
        if(!AppSite::detail::validId(id) || !AppSite::detail::inventory(root,names,false)) return false;
        names.emplace_back("zayapp_index.json");
        names.emplace_back("zayapp_deck.json");
        uint64 left = 128 * 1024 * 1024;
        for(const auto& name : names) {
            const auto path = LocalFiles::join(root,name,false);
            uint64 size = 0;
            if(!path || Platform::File::GetAttributes(WString::FromChars(path),&size)<0 || size>left)
                return false;
            files.push_back({name,LocalFiles::read(path)});
            if((uint64)files.back().data.Length()!=size) return false;
            left -= size;
        }
        const Context deck(ST_Json,SO_NeedCopy,files.back().data);
        return deck("list")[0]("dom").GetText()==id;
    }
    const AssetData* lookup(const String& request, bool& head) const {
        head = request.Left(5)=="HEAD ";
        if(!head && request.Left(4)!="GET ") return nullptr;
        const sint32 begin = head ? 5 : 4;
        const auto end = request.Find(begin," "), first = request.Find(begin,"\r\n");
        if(end<begin || first!=end+9 || request.Middle(begin,route.Length())!=route) return nullptr;
        const auto version = request.Middle(end+1,8);
        if(version!="HTTP/1.1" && version!="HTTP/1.0") return nullptr;
        bool seen = false;
        for(sint32 i=first+2; i<request.Length()-2;) {
            const auto next = request.Find(i,"\r\n"), colon = request.Find(i,":");
            if(colon<=i || colon>=next) return nullptr;
            const auto key = request.Middle(i,colon-i).Trim().Lower();
            const auto value = request.Middle(colon+1,next-colon-1).Trim();
            if(key=="host") {
                if(seen || value!=host) return nullptr;
                seen = true;
            }
            if(key=="origin" || key=="transfer-encoding" || (key=="content-length" && value!="0"))
                return nullptr;
            i = next+2;
        }
        if(!seen && version=="HTTP/1.1") return nullptr;
        const auto pos = begin+route.Length();
        if(pos>=end) return nullptr;
        auto raw = request.Middle(pos,end-pos);
        const auto query = raw.Find(0,"?");
        if(query>=0) raw = raw.Left(query);
        for(sint32 i=0; i<raw.Length(); ++i) if(raw[i]=='%') {
            if(i+2>=raw.Length()) return nullptr;
            for(sint32 k=0; k<2; ++k) {
                const char c = raw[++i];
                if(!(('0'<=c && c<='9') || ('a'<=c && c<='f') || ('A'<=c && c<='F'))) return nullptr;
            }
        }
        raw.Replace("+","%2B");
        const auto name = String::FromUrlString(raw);
        for(sint32 i=0; i<name.Length(); ++i) if((uint08)name[i]<32) return nullptr;
        for(const auto& f : files) if(f.name==name) return &f;
        return nullptr;
    }
    void receive(Peer& p, uint64 now) {
        sint32 size = 0;
        const auto bytesIn = Server::GetPacketBuffer(server,&size);
        if(p.answered || !bytesIn || size<=0 || size>16384-p.header.Length()) { p.until=0; return; }
        for(sint32 i=0; i<size; ++i) if(!bytesIn[i]) { p.until=0; return; }
        p.header += String((chars)bytesIn,size);
        const auto end = p.header.Find(0,"\r\n\r\n");
        if(end<0) return;
        bool head = false;
        const auto* item = end+4==p.header.Length() ? lookup(p.header,head) : nullptr;
        String response = item ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 404 Not Found\r\n";
        response += "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nContent-Type: ";
        response += (item && item->name.Right(5)==".json") ? "application/json" : "application/octet-stream";
        response += "\r\nContent-Length: "+String::FromInteger(item ? item->data.Length() : 0)+"\r\n\r\n";
        const bool sent = Server::SendToPeer(server,p.id,(chars)response,response.Length())
            && (!item || head || !item->data.Length() ||
                Server::SendToPeer(server,p.id,(chars)item->data,item->data.Length()));
        // Writes may be queued. Allow the reader to finish before expiring it.
        p.answered = true;
        p.until = sent ? now+15000 : 0;
        if(sent && item) expires = now+600000;
    }
public:
    Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    ~Session() { close(); }
    void stop() { close(); }

    bool open(const String& absoluteSiteRoot, const String& appId) {
        close();
        const auto exe = Utility::GetProgramPath(false);
        if(!exe || !load(absoluteSiteRoot,appId)) { close(); return false; }
        server = Server::CreateTCP(false);
        for(sint32 n=0; server && n<16; ++n) {
            const uint16 port = (uint16)(49152+Utility::Random()%16384);
            if(!Server::Listen(server,port)) continue;
            host = "127.0.0.1:"+String::FromInteger(port);
            route = String::Format("/%08x%08x%08x%08x/",Utility::Random(),Utility::Random(),
                                   Utility::Random(),Utility::Random());
            expires = Utility::CurrentTimeMsec()+600000;
            Platform::Popup::OpenProgramDialog(exe,"-app "+appId+" -url http://"+host+route+" -preview 1");
            return true;
        }
        close();
        return false;
    }
    bool tick() {
        if(!server) return false;
        const auto now = Utility::CurrentTimeMsec();
        if(now>=expires) { close(); return false; }
        for(sint32 n=0; n<128 && Server::TryNextPacket(server); ++n) {
            const auto id = Server::GetPacketPeerID(server);
            const auto type = Server::GetPacketType(server);
            if(type==packettype_entrance) {
                // Listen only takes a port. Authorize the peer before any reply.
                ip4address addr{};
                if(peers.size()>=32 || !Server::GetPeerInfo(server,id,&addr) ||
                    addr.ip[0]!=127 || addr.ip[1]!=0 || addr.ip[2]!=0 || addr.ip[3]!=1)
                    Server::KickPeer(server,id);
                else peers.push_back({id,now+5000,String(),false});
            } else for(auto& p : peers) if(p.id==id) {
                if(type!=packettype_message) p.until=0;
                else if(p.until>now) receive(p,now);
                break;
            }
        }
        for(auto it=peers.begin(); it!=peers.end();) {
            if(it->until>now) { ++it; continue; }
            Server::KickPeer(server,it->id);
            it = peers.erase(it);
        }
        return true;
    }
};
} // namespace AppPreview
