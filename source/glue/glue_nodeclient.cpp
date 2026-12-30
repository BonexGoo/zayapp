#include <boss.hpp>
#include "glue_nodeclient.hpp"
#include <platform/boss_platform.hpp>
#include <service/boss_zaywidget.hpp>
#include <memory>
#include <chrono>
#include <string>
#include <vector>
#include <algorithm>
#include "glue_node_snapshot.hpp" // bx261217
#include "glue_node_refresh.hpp"

ZAY_DECLARE_GLUE_CLASS("nodeclient", GlueNodeClient)

namespace
{
    using Millis = std::chrono::milliseconds;
    using Time = std::chrono::steady_clock::time_point;

    std::string Text(const String& value)
    {
        return std::string((chars) value, value.Length());
    }

    // DOM keys and gate names must be identifiers, never expressions.
    bool ValidName(const std::string& name, bool dotted)
    {
        bool first = true;
        for(unsigned char c : name)
        {
            if(dotted && c == '.' && !first) { first = true; continue; }
            const bool letter = ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || c == '_';
            if(!letter && (first || c < '0' || '9' < c)) return false;
            first = false;
        }
        return !first && name.size() <= 200;
    }

    std::string JsonString(const std::string& text)
    {
        static const char* Hex = "0123456789abcdef";
        std::string result = "\"";
        for(unsigned char c : text)
        {
            if(c == '\\' || c == '"') { result += '\\'; result += char(c); }
            else if(c < 32)
            {
                result += "\\u00";
                result += Hex[c >> 4]; result += Hex[c & 15];
            }
            else result += char(c);
        }
        return result + '"';
    }

    // The full endpoint (scheme, host/IP, port, optional path) comes from ZAY.
    // A base URL selects the default Socket.IO endpoint. No host fallback is embedded here.
    bool NormalizeURL(std::string input, std::string& output)
    {
        output.clear();
        if(input.size() > 2048 || input.empty()) return false;
        for(unsigned char c : input)
            if(c <= 32 || c == 127 || c == '\\') return false;
        if(input.compare(0, 8, "https://") == 0) input.replace(0, 8, "wss://");
        else if(input.compare(0, 7, "http://") == 0) input.replace(0, 7, "ws://");
        const auto fragment = input.find('#');
        if(fragment != std::string::npos) input.erase(fragment);
        const size_t head = input.compare(0, 6, "wss://") == 0 ? 6 :
            (input.compare(0, 5, "ws://") == 0 ? 5 : 0);
        if(!head) return false;
        const auto split = input.find_first_of("/?", head);
        const std::string authority = input.substr(head, split == std::string::npos ? split : split - head);
        if(authority.empty()) return false;
        const auto query = input.find('?', head);
        const std::string origin = input.substr(0, split);
        std::string path;
        if(split != std::string::npos && input[split] == '/')
            path = input.substr(split, query == std::string::npos ? query : query - split);
        if(path.empty() || path == "/") path = "/socket.io/";
        output = origin + path + "?EIO=3&transport=websocket";
        if(query != std::string::npos)
        {
            for(size_t start = query + 1; start < input.size(); )
            {
                const auto end = input.find('&', start);
                const auto field = input.substr(start, end - start);
                if(!field.empty() && field.compare(0, 4, "EIO=") && field.compare(0, 10, "transport="))
                    output += "&" + field;
                if(end == std::string::npos) break;
                start = end + 1;
            }
        }
        return true;
    }

    sint32 ReadMillis(chars value)
    {
        if(!value || !*value) return 0;
        sint32 result = 0;
        for(; *value; ++value)
        {
            if(*value < '0' || '9' < *value || result > 30000) return 0;
            result = result * 10 + *value - '0';
        }
        return result;
    }

    // Solver string literal. Keep untrusted text out of expressions.
    String Literal(const std::string& text)
    {
        String result(text.c_str());
        result.Replace("\\", "\\\\");
        result.Replace("'", "\\'");
        result.Replace("\r", "\\r");
        result.Replace("\n", "\\n");
        result.Replace("\t", "\\t");
        return '\'' + result + '\'';
    }

    // bx261217. Write only approved keys. Count and scalar values use the
    // same paths as restpostform / restpostbody, including an explicit [].
    void WriteSnapshot(const ZayNodeSnapshot::Json& json, const std::set<std::string>& fields,
        const std::string& path)
    {
        using ZayNodeSnapshot::Json;
        if(json.kind == Json::Array)
        {
            ZayWidgetDOM::SetValue((path + ".count").c_str(), String::FromInteger((sint64) json.children.size()));
            size_t index = 0;
            for(const auto& child : json.children)
                WriteSnapshot(child, fields, path + '.' + std::to_string(index++));
        }
        else if(json.kind == Json::Object)
        {
            for(const auto& child : json.children)
                if(fields.count(child.key)) WriteSnapshot(child, fields, path + '.' + child.key);
        }
        else if(json.kind != Json::Null)
        {
            // Only canonical decimals can be solver numbers. Preserve codes
            // with leading zeros and quote every other wire value as text.
            const auto& text = json.value;
            const size_t start = !text.empty() && text[0] == '-' ? 1 : 0;
            const size_t point = text.find('.');
            const size_t end = point == std::string::npos ? text.size() : point;
            const bool numeric = text.size() <= 18 && end > start &&
                (end == start + 1 || text[start] != '0') &&
                ZayNodeSnapshot::Digits(text.substr(start, end - start)) &&
                (point == std::string::npos || ZayNodeSnapshot::Digits(text.substr(point + 1)));
            const String literal = numeric ? String(text.c_str()) : Literal(text);
            ZayWidgetDOM::SetValue(path.c_str(), literal);
        }
    }

    std::string ClockText()
    {
        if(id_clock clock = Platform::Clock::CreateAsCurrent())
        {
            sint32 hour = 0, minute = 0, second = 0;
            Platform::Clock::GetDetail(clock, nullptr, &second, &minute, &hour);
            Platform::Clock::Release(clock);
            return Text(String::Format("%02d:%02d:%02d", hour, minute, second));
        }
        return "";
    }

    // 각 위젯의 GLUE가 세션을 소유하고, 수신 Gate도 그 위젯으로 전달한다.
    // 통신/DOM/Gate는 모두 UI 스레드에서 실행한다.
    class NodeSession
    {
    public:
        NodeSession(ZaySon& zayson, const ZayGlue::Bindings& b)
            : mHost(b.host), mZayson(&zayson), mViewName(Text(b.viewname)) {}
        ~NodeSession() { CloseTransport(); }

        bool Active() const { return mEnabled; }

        void Detach()
        {
            ++mGeneration;
            mEnabled = false;
            ++mRefreshSerial; mJoin = {}; mFrame = nullptr;
            mZayson = nullptr;
            CloseTransport();
        }

        void ScheduleFailed()
        {
            Stop();
            if(mHost.IsAlive() && mZayson && !mPrefix.empty())
                State(-1, "PROCEDURE_CREATE_FAILED");
        }

        bool Start(const std::string& dom, const std::string& primary,
            const std::string& backup, const std::string& gate, const ZayNodeSnapshot::Join& join)
        {
            Stop();
            if(!mHost.IsAlive() || !mZayson) return false;
            const std::string owner = "d." + mViewName + ".";
            if(dom.compare(0, owner.size(), owner) != 0 || !ValidName(dom, true)) return false;
            mDom = dom;
            mPrefix = dom.substr(2) + ".";
            mGate = gate;
            mJoin = join;
            mRevision.clear(); mApplied = 0;
            mPrimary.clear(); mBackup.clear();
            mUseBackup = false;
            mRx = mConnections = mRetries = mFailStreak = 0;
            mFlash = false;
            ZayWidgetDOM::RemoveVariables(mPrefix.c_str());
            Number("rx_count", 0); Number("connection_count", 0); Number("retry_count", 0);
            Number("flash", 0); Number("last_rx_msec", 0);
            Number("detail_active", 0); Number("detail_count", 0);
            Number("detail_flash", 0); Value("detail_revision", "");
            Number("refresh_status", 0); Value("refresh_revision", "");
            Value("event", ""); Value("last_time", ""); Value("ack_id", ""); Value("url", "");
            Comment("raw", ""); Comment("event_json", "");
            if(!ValidName(gate, false)) { State(-1, "INVALID_GATE"); return false; }
            if(!primary.empty() && primary != "null" && !NormalizeURL(primary, mPrimary))
            { State(-1, "INVALID_URL"); return false; }
            if(!backup.empty() && backup != "null" && !NormalizeURL(backup, mBackup))
            { State(-1, "INVALID_BACKUP_URL"); return false; }
            if(mPrimary.empty()) { mPrimary.swap(mBackup); }
            if(mPrimary.empty()) { State(-1, "NO_NODE_URL"); return false; }
            if(mBackup == mPrimary) mBackup.clear();
            mEnabled = true;
            mRetryAt = std::chrono::steady_clock::now();
            State(1, "");
            return true;
        }

        void Stop()
        {
            ++mGeneration;
            mEnabled = false;
            CloseTransport();
            mFlash = false;
            ++mRefreshSerial; mJoin = {}; mFrame = nullptr; mInGate = false;
            if(mHost.IsAlive() && mZayson && !mPrefix.empty())
            {
                Number("flash", 0);
                State(0, "");
            }
        }

        // bx261217. Called synchronously from this widget's receive Gate.
        // No frame is exposed outside the callback or across a session restart.
        sint32 Detail(const std::string& dest, const std::string& csv)
        {
            using namespace ZayNodeSnapshot;
            if(!mEnabled || !mInGate || !mHost.IsAlive() || !mZayson) return Ignore;
            const sint32 result = ApplySnapshot(dest, csv);
            // A duplicate can arrive in the same poll as the applied packet.
            // Preserve its purple flash, but cancel it for a real REST fallback.
            if(result == Fetch && mDetailFlash)
            {
                mDetailFlash = false;
                Number("detail_flash", 0);
            }
            return result;
        }

    private:
        sint32 ApplySnapshot(const std::string& dest, const std::string& csv)
        {
            using namespace ZayNodeSnapshot;
            if(!mFrame) return Fetch;
            const Json* rows = nullptr;
            std::string revision;
            const auto result = Inspect(*mFrame, mJoin.sub, mRevision, std::time(nullptr), rows, revision);
            if(result != Apply) return result;
            std::set<std::string> fields;
            if(!mSubscribed || !Destination(dest, csv, fields)) return Fetch;
            Publish(*rows, fields, dest);
            mRevision = revision;
            Value("detail_revision", mRevision);
            Number("detail_count", ++mApplied);
            mDetailFlash = true;
            mDetailUntil = std::chrono::steady_clock::now() + Millis(650);
            Number("detail_flash", 1);
            return Apply;
        }

        bool Destination(const std::string& dest, const std::string& csv,
            std::set<std::string>& fields) const
        {
            const std::string owner = "d." + mViewName + ".";
            if(dest.compare(0, owner.size(), owner) != 0 || !ValidName(dest, true) ||
                (dest + ".").find(mDom + ".") == 0 || (mDom + ".").find(dest + ".") == 0)
                return false;
            size_t first = 0;
            while(first < csv.size())
            {
                const auto comma = csv.find(',', first);
                const auto key = csv.substr(first, comma - first);
                if(!ValidName(key, false) || key == "count") return false;
                fields.insert(key);
                if(comma == std::string::npos) break;
                first = comma + 1;
            }
            if(!fields.count(mJoin.sub.List()) || !fields.count("order_no")) return false;

            return true;
        }

        void Publish(const ZayNodeSnapshot::Json& rows, const std::set<std::string>& fields,
            const std::string& dest)
        {
            // Clearing ticket before publishing prevents a pending REST request
            // from overwriting this snapshot (ZayPostDetail::IsCurrent).
            const auto prefix = dest.substr(2) + '.';
            ZayWidgetDOM::RemoveVariables(prefix.c_str());
            ZayWidgetDOM::SetValue((prefix + "ticket").c_str(), "0");
            WriteSnapshot(rows, fields, prefix + "data." + mJoin.sub.List());
            ZayWidgetDOM::SetValue((prefix + "http").c_str(), "200");
            ZayWidgetDOM::SetValue((prefix + "error").c_str(), "''");
            ZayWidgetDOM::SetValue((prefix + "schema").c_str(), "1");
            ZayWidgetDOM::SetValue((prefix + "status").c_str(), "1");
        }

        // All CT reads share the push ordering fence. A response without a
        // revision can only complete an unchanged request from this session.
        int FinishRefresh(const std::string& dest, const std::set<std::string>& fields,
            const std::string& startedAt, int http, const std::string& body, const std::string& revision)
        {
            using namespace ZayNodeSnapshot;
            if(revision.empty() && startedAt != mRevision) return Stale;
            if(http != 200 || body.empty()) return -1;
            if(!revision.empty())
            {
                if(!Digits(revision, 19) || revision[0] == '0') return -1;
                if(revision.size() < mRevision.size() ||
                    (revision.size() == mRevision.size() && revision <= mRevision)) return Stale;
            }
            Json response;
            if(!Reader(body).Parse(response)) return -1;
            const Json& rows = response.Field(mJoin.sub.List());
            if(rows.kind != Json::Array || rows.children.size() > 20000) return -1;
            for(const auto& row : rows.children) if(!ValidRow(row, mJoin.sub)) return -1;
            // The call cannot yield between validation, publication and the UI callback.
            Publish(rows, fields, dest);
            if(!revision.empty()) mRevision = revision;
            Value("refresh_revision", revision);
            return Apply;
        }

    public:
        bool Refresh(const std::shared_ptr<NodeSession>& self, const std::string& dest,
            const std::string& url, const std::string& form, const std::string& proof,
            const std::string& csv, const std::string& gate)
        {
            using namespace ZayNodeSnapshot;
            std::set<std::string> fields;
            if(!mEnabled || !mHost.IsAlive() || !mZayson || !mJoin.sub.table.empty() ||
                !Live(Expiry(proof, "CT")) || mJoin.requested.find(JsonString(proof)) == std::string::npos ||
                !ValidName(gate, false) || !Destination(dest, csv, fields)) return false;
            const auto serial = ++mRefreshSerial;
            const auto startedAt = mRevision;
            std::weak_ptr<NodeSession> weak(self);
            Number("refresh_status", 0);
            return PostRevision(url, form, proof,
                [weak, serial, startedAt, dest, fields, gate](int http, const std::string& body, const std::string& revision)
                {
                    auto owner = weak.lock();
                    if(!owner || !owner->mEnabled || !owner->mHost.IsAlive() || !owner->mZayson ||
                        owner->mRefreshSerial != serial) return;
                    const auto result = owner->FinishRefresh(dest, fields, startedAt, http, body, revision);
                    owner->Number("refresh_http", http);
                    owner->Number("refresh_status", result);
                    owner->mZayson->JumpCallDirectly(gate.c_str(), owner->mDom.c_str(), nullptr);
                    Platform::UpdateAllViews();
                });
        }
    public:
        void Tick(Time now)
        {
            if(!mEnabled) return;
            if(!mHost.IsAlive() || !mZayson)
            { Detach(); return; }
            if(mSubscribed && !ZayNodeSnapshot::Live(mJoin.sub.expires))
            {
                mSubscribed = false; mJoin.requested.clear();
                Number("detail_active", 0); Platform::UpdateAllViews();
            }
            if(mFlash && now >= mFlashUntil)
            {
                mFlash = false; Number("flash", 0);
                Platform::UpdateAllViews();
            }
            if(mDetailFlash && now >= mDetailUntil)
            {
                mDetailFlash = false; Number("detail_flash", 0);
                Platform::UpdateAllViews();
            }
            if(!mSocket)
            {
                if(now < mRetryAt) return;
                const auto& url = mUseBackup ? mBackup : mPrimary;
                Value("url", url);
                mSocket = Platform::Socket::OpenForWS(url.compare(0, 6, "wss://") == 0, true);
                if(!mSocket)
                {
                    // Unsupported platform or invalid URL: no endless retry of an unavailable API.
                    mEnabled = false; State(-1, "WS_OPEN_FAILED_OR_UNSUPPORTED"); return;
                }
                Platform::Socket::ConnectAsync(mSocket, url.c_str(), 0);
                mPhase = WaitingOpen; mSeenTransport = false;
                mDeadline = now + Millis(10000);
                State(1, "");
                return;
            }
            if(Platform::Socket::IsConnected(mSocket)) mSeenTransport = true;
            // Drain complete messages individually, including queued messages at disconnect.
            // Bound the UI-thread workload to 32 events per 100 ms procedure.
            for(int i = 0; i < 32; ++i)
            {
                const sint32 available = Platform::Socket::RecvAvailable(mSocket);
                if(available < 0)
                {
                    // A platform may still be opening asynchronously on the first tick.
                    if(available == -2) Retry(now, "WS_QUEUE_OVERFLOW");
                    else if(mSeenTransport || now >= mDeadline) Retry(now, "WS_DISCONNECTED");
                    break;
                }
                if(available == 0) break;
                if(4 * 1024 * 1024 < available)
                { Retry(now, "WS_MESSAGE_TOO_LARGE"); return; }
                uint08s data; bool utf8 = false;
                const sint32 received = Platform::Socket::Recv(mSocket,
                    data.AtDumpingAdded(available), available, 0, nullptr, nullptr, &utf8);
                if(received != available)
                { Retry(now, received == -2? "WS_QUEUE_OVERFLOW" : "WS_RECV_FAILED"); return; }
                if(!utf8)
                { Retry(now, "UNSUPPORTED_ENGINE_PACKET"); return; }
                const std::string packet(reinterpret_cast<const char*>(&data[0]), received);
                if(packet.find('\0') != std::string::npos)
                { Retry(now, "INVALID_ENGINE_PACKET"); return; }
                const auto generation = mGeneration;
                Handle(packet, now);
                // The receive Gate is allowed to stop or restart this session.
                if(generation != mGeneration || !mEnabled || !mSocket) return;
                if(!mHost.IsAlive() || !mZayson)
                { Detach(); return; }
            }
            if(!mSocket) return;
            if(mPhase != Ready && now >= mDeadline)
            { Retry(now, "HANDSHAKE_TIMEOUT"); return; }
            if(mPhase == WaitingOpen) return;
            if(mWaitingPong && now >= mPongDeadline)
            { Retry(now, "PONG_TIMEOUT"); return; }
            if(!mWaitingPong && now >= mNextPing)
            {
                // Engine.IO 3: the client sends ping and the server returns pong.
                if(!Send("2")) { Retry(now, "PING_SEND_FAILED"); return; }
                mWaitingPong = true;
                mPongDeadline = now + Millis(mPingTimeout);
            }
            if(mPhase == Ready && now >= mStableAt) mFailStreak = 0;
        }

    private:
        enum Phase { WaitingOpen, WaitingNamespace, Ready };
        void CloseTransport()
        {
            if(mSocket) { Platform::Socket::Close(mSocket, 0); mSocket = nullptr; }
            mPhase = WaitingOpen;
            mSeenTransport = false;
            mWaitingPong = false;
        }
        String Key(const char* key) const { return String((mPrefix + key).c_str()); }
        void Number(const char* key, sint64 value)
        { ZayWidgetDOM::SetValue(Key(key), String::FromInteger(value)); }
        void Value(const char* key, const std::string& value)
        { ZayWidgetDOM::SetValue(Key(key), Literal(value)); }
        void Comment(const char* key, const std::string& value)
        { ZayWidgetDOM::SetComment(Key(key), String(value.c_str())); }
        void State(sint32 status, const char* error)
        {
            if(status != 2)
            {
                mSubscribed = false; mDetailFlash = false;
                Number("detail_flash", 0);
            }
            Number("detail_active", mSubscribed ? 1 : 0);
            Number("status", status); Number("connected", status == 2 ? 1 : 0);
            Value("error", error); Platform::UpdateAllViews();
        }
        bool Send(const std::string& text)
        {
            return mSocket && Platform::Socket::IsConnected(mSocket) &&
                Platform::Socket::Send(mSocket, reinterpret_cast<bytes>(text.data()),
                    (sint32) text.size(), 0, true) == (sint32) text.size();
        }
        void Retry(Time now, const char* error)
        {
            ++mGeneration;
            CloseTransport();
            mFlash = false; Number("flash", 0);
            ++mRetries; Number("retry_count", mRetries);
            if(!mBackup.empty()) mUseBackup = !mUseBackup;
            const sint32 shift = std::min(mFailStreak, 4);
            mFailStreak = std::min(mFailStreak + 1, 5);
            mRetryAt = now + Millis(std::min(30000, 2000 << shift));
            State(3, error);
        }
        void Handle(const std::string& packet, Time now)
        {
            if(packet[0] == '0')
            {
                if(mPhase != WaitingOpen || packet.size() < 3 || packet[1] != '{' || packet.back() != '}')
                { Retry(now, "INVALID_OPEN"); return; }
                const String text(packet.c_str() + 1);
                const Context json(ST_Json, SO_NeedCopy, text);
                const String sid = json("sid").GetText();
                mPingInterval = ReadMillis(json("pingInterval").GetText());
                mPingTimeout = ReadMillis(json("pingTimeout").GetText());
                if(!sid.Length() || mPingInterval < 100 || mPingInterval > 300000 ||
                    mPingTimeout < 100 || mPingTimeout > 300000)
                { Retry(now, "INVALID_HEARTBEAT"); return; }
                mSeenTransport = true;
                mPhase = WaitingNamespace;
                mDeadline = now + Millis(10000);
                mNextPing = now + Millis(mPingInterval);
                return;
            }
            if(packet[0] == '1') { Retry(now, "ENGINE_CLOSE"); return; }
            if(packet[0] == '2')
            {
                // Also answer a server ping; it is not an application notification.
                if(!Send("3" + packet.substr(1))) Retry(now, "PONG_SEND_FAILED");
                return;
            }
            if(packet[0] == '3')
            {
                if(mWaitingPong && packet == "3")
                { mWaitingPong = false; mNextPing = now + Millis(mPingInterval); }
                return;
            }
            if(packet[0] != '4' || packet.size() < 2) return;
            if(packet == "40" || (packet.size() > 2 && packet.compare(0, 3, "40{") == 0))
            {
                if(mPhase == WaitingNamespace)
                {
                    // Re-check expiry and transport on every connection, including failover.
                    mSubscribed = mJoin.CanRequest(mUseBackup ? mBackup : mPrimary, std::time(nullptr));
                    const auto& join = mSubscribed ? mJoin.requested : mJoin.normal;
                    if(!join.empty() && !Send(join)) { Retry(now, "JOIN_SEND_FAILED"); return; }
                    mPhase = Ready;
                    ++mConnections; Number("connection_count", mConnections);
                    mStableAt = now + Millis(30000);
                    // Ready means root namespace connected and join packet sent, not a room ACK.
                    State(2, "");
                }
                return;
            }
            if(packet == "41" || packet.compare(0, 2, "44") == 0)
            { Retry(now, "NAMESPACE_CLOSED_OR_REJECTED"); return; }
            if(packet.compare(0, 2, "45") == 0 || packet.compare(0, 2, "46") == 0)
            { Retry(now, "BINARY_EVENT_UNSUPPORTED"); return; }
            if(mPhase != Ready || packet.compare(0, 2, "42") != 0) return;
            // Default namespace. An optional Socket.IO ACK id is exposed, never ACKed automatically.
            size_t pos = 2;
            if(pos < packet.size() && packet[pos] == '/') return;
            while(pos < packet.size() && '0' <= packet[pos] && packet[pos] <= '9') ++pos;
            if(pos >= packet.size() || packet[pos] != '[' || packet.back() != ']')
            { Retry(now, "INVALID_EVENT"); return; }
            const std::string eventJSON = packet.substr(pos);
            const auto first = eventJSON.find_first_not_of(" \t\r\n", 1);
            if(first == std::string::npos || eventJSON[first] != '"')
            { Retry(now, "INVALID_EVENT_NAME"); return; }
            std::string event;
            ZayNodeSnapshot::Json frame;
            bool parsed = false, redact = false;
            if(!mJoin.sub.room.empty())
            {
                parsed = ZayNodeSnapshot::Reader(eventJSON).Parse(frame) &&
                    frame.kind == ZayNodeSnapshot::Json::Array && !frame.children.empty() &&
                    frame.children[0].kind == ZayNodeSnapshot::Json::Quoted;
                if(parsed) event = frame.children[0].value;
                else if(eventJSON.compare(first, 8, "\"system\"") == 0) event = "system";
                else { Retry(now, "INVALID_EVENT_JSON"); return; }
                // Stress export reads these comments. Never put order rows or
                // credentials there, including on an invalid snapshot.
                if(!parsed || frame.children.size() != 2) redact = true;
                else
                {
                    const auto& msg = frame.children[1];
                    redact = msg.Field("detail").kind != ZayNodeSnapshot::Json::Missing ||
                        msg.Field("detail_ticket").kind != ZayNodeSnapshot::Json::Missing ||
                        msg.Field("data").Field("detail").kind != ZayNodeSnapshot::Json::Missing ||
                        msg.Field("data").Field("token").kind != ZayNodeSnapshot::Json::Missing;
                }
            }
            else
            {
                const String text(eventJSON.c_str());
                const Context json(ST_Json, SO_NeedCopy, text);
                if(json.LengthOfIndexable() == 0)
                { Retry(now, "INVALID_EVENT_JSON"); return; }
                event = Text(json[0].GetText());
            }
            if(event.empty() || event.size() > 256) { Retry(now, "INVALID_EVENT_NAME"); return; }
            ++mRx;
            Number("rx_count", mRx);
            Number("last_rx_msec", (sint64) Platform::Utility::CurrentTimeMsec());
            Value("last_time", ClockText()); Value("event", event);
            Value("ack_id", packet.substr(2, pos - 2));
            if(redact)
            {
                const auto body = ZayNodeSnapshot::Redacted(frame);
                Comment("raw", packet.substr(0, pos) + body); Comment("event_json", body);
            }
            else { Comment("raw", packet); Comment("event_json", eventJSON); }
            if(mSubscribed && event == "join-denied")
            {
                mSubscribed = false; mDetailFlash = false;
                Number("detail_active", 0); Number("detail_flash", 0);
                Value("error", "JOIN_DENIED");
            }
            mFlash = true; mFlashUntil = now + Millis(650); Number("flash", 1);
            // Preserve duplicates and arrival order: the caller diagnoses, never auto-applies orders.
            const auto generation = mGeneration;
            mFrame = parsed ? &frame : nullptr;
            mInGate = true;
            const bool delivered = mZayson->JumpCallDirectly(mGate.c_str(), mDom.c_str(), nullptr);
            mInGate = false;
            mFrame = nullptr;
            if(generation == mGeneration && mEnabled && mHost.IsAlive() && mZayson && !delivered)
                Value("error", "RECEIVE_GATE_NOT_FOUND");
            Platform::UpdateAllViews();
        }

        ZayGlue::Host mHost;
        ZaySon* mZayson;
        std::string mViewName, mDom, mPrefix, mGate, mPrimary, mBackup;
        ZayNodeSnapshot::Join mJoin;
        std::string mRevision;
        uint64 mRefreshSerial = 0;
        const ZayNodeSnapshot::Json* mFrame = nullptr;
        sint64 mApplied = 0;
        bool mSubscribed = false, mInGate = false, mDetailFlash = false;
        Time mDetailUntil{};
        id_socket mSocket = nullptr;
        bool mEnabled = false, mUseBackup = false, mSeenTransport = false, mWaitingPong = false, mFlash = false;
        Phase mPhase = WaitingOpen;
        uint64 mGeneration = 0;
        sint64 mRx = 0, mConnections = 0, mRetries = 0;
        sint32 mFailStreak = 0, mPingInterval = 0, mPingTimeout = 0;
        Time mRetryAt{}, mDeadline{}, mNextPing{}, mPongDeadline{}, mFlashUntil{}, mStableAt{};
    };

    // GLUE 콜백만 이 객체를 소유한다. 폴링 중 위젯이 소멸해도
    // 세션은 살아 있을 수 있으므로, 콜백 소유권 소멸 시 즉시 연결을 해제한다.
    struct NodeBinding
    {
        NodeBinding(ZaySon& zayson, const ZayGlue::Bindings& bindings)
            : session(std::make_shared<NodeSession>(zayson, bindings)) {}
        ~NodeBinding() { session->Detach(); }
        std::shared_ptr<NodeSession> session;
    };

    // SubProcedure는 삭제를 예약하므로 파괴된 객체의 주소를 payload로 넘기지 않는다.
    // 연결 중인 세션만 약한 참조로 유지하고 마지막 세션이 끝나면 Procedure를 제거한다.
    std::vector<std::weak_ptr<NodeSession>>& Sessions()
    {
        static std::vector<std::weak_ptr<NodeSession>> sessions;
        return sessions;
    }

    sint32& ProcedureID()
    {
        static sint32 id = -1;
        return id;
    }

    void PruneSessions()
    {
        auto& sessions = Sessions();
        sessions.erase(std::remove_if(sessions.begin(), sessions.end(),
            [](const std::weak_ptr<NodeSession>& weak)
            {
                const auto session = weak.lock();
                return !session || !session->Active();
            }), sessions.end());
    }

    void PollSessions(payload)
    {
        static bool polling = false;
        if(polling) return;
        struct Guard { bool& flag; ~Guard() { flag = false; } } guard{polling};
        polling = true;
        PruneSessions();
        const auto snapshot = Sessions();
        const auto now = std::chrono::steady_clock::now();
        for(const auto& weak : snapshot)
            if(auto session = weak.lock()) session->Tick(now);
        PruneSessions();
        if(Sessions().empty() && ProcedureID() != -1)
        {
            Platform::SubProcedure(ProcedureID());
            ProcedureID() = -1;
        }
    }

    bool Schedule(const std::shared_ptr<NodeSession>& session)
    {
        PruneSessions();
        auto& sessions = Sessions();
        const auto found = std::find_if(sessions.begin(), sessions.end(),
            [&session](const std::weak_ptr<NodeSession>& weak) { return weak.lock() == session; });
        if(found == sessions.end()) sessions.emplace_back(session);
        if(ProcedureID() == -1)
            ProcedureID() = Platform::AddProcedure(PE_100MSEC, PollSessions);
        if(ProcedureID() != -1) return true;
        session->ScheduleFailed();
        PruneSessions();
        return false;
    }
}

bool GlueNodeClient::Register(ZaySon& NewZayson, const ZayGlue::Bindings& bindings)
{
    if(!bindings.host.IsAlive()) return false;
    const auto binding = std::make_shared<NodeBinding>(NewZayson, bindings);

    // nodeclientstart(dom, primaryUrl, backupUrl, receiveGate, joinEvent, key, value, ...)
    NewZayson.AddGlue("nodeclientstart", ZAY_DECLARE_GLUE(params, binding)
    {
        const sint32 count = params.ParamCount();
        bool accepted = false;
        if(5 <= count && count <= 37 && (count - 5) % 2 == 0)
        {
            const auto dom = Text(params.Param(0).ToText());
            const auto primary = Text(params.Param(1).ToText());
            const auto backup = Text(params.Param(2).ToText());
            const auto gate = Text(params.Param(3).ToText());
            const auto joinEvent = Text(params.Param(4).ToText());
            ZayNodeSnapshot::Join join;
            bool valid = joinEvent.size() <= 128 && (!joinEvent.empty() || count == 5);
            if(!joinEvent.empty())
            {
                std::vector<std::pair<std::string, std::string>> fields;
                std::vector<std::string> keys;
                for(sint32 i = 5; valid && i < count; i += 2)
                {
                    const auto key = Text(params.Param(i).ToText());
                    const auto value = Text(params.Param(i + 1).ToText());
                    if(!ValidName(key, false) || value.size() > 4096 ||
                        std::find(keys.begin(), keys.end(), key) != keys.end()) { valid = false; break; }
                    keys.push_back(key);
                    fields.emplace_back(key, value);
                }
                if(valid) join.Build(joinEvent, fields, JsonString);
            }
            if(valid && binding->session->Start(dom, primary, backup, gate, join))
                accepted = Schedule(binding->session);
        }
        if(params.CanReturn()) params.Return(accepted ? "1" : "0");
    }, "[DomNameD:'d.app.node'][PrimaryUrl:'https://host:3002'][BackupUrl:''][ReceiveGate:'node_received'][JoinEvent:'join-user']#[Key:'roomname'][Value:'1']",
        "Socket.IO EIO3 지속 연결 및 수신 Gate 지정. 주소/포트/가입 인자는 ZAY에서 설정");

    // bx261217. Only an unexpired, structurally valid ticket can be offered.
    NewZayson.AddGlue("nodeticketvalid", ZAY_DECLARE_GLUE(params)
    {
        if(!params.CanReturn()) return;
        const bool valid = params.ParamCount() == 2 && ZayNodeSnapshot::Live(
            ZayNodeSnapshot::Expiry(Text(params.Param(0).ToText()), Text(params.Param(1).ToText())));
        params.Return(valid ? "1" : "0");
    }, "[Ticket][Scope:'CT']", "Check syntax and expiry of a CT or MN ticket");

    NewZayson.AddGlue("nodeclientdetail", ZAY_DECLARE_GLUE(params, binding)
    {
        if(!params.CanReturn()) return;
        const sint32 result = params.ParamCount() == 2 ? binding->session->Detail(
            Text(params.Param(0).ToText()), Text(params.Param(1).ToText())) : 0;
        params.Return(String::FromInteger(result));
    }, "[DomNameD:'d.app.orders'][ResponseFields:'menuorder,order_no']",
        "Receive Gate only. 1 applied, 0 query, -1 unrelated, -2 stale");

    // bx261217. CT login, manual refresh, fallback and rejoin only.
    NewZayson.AddGlue("nodeclientrefresh", ZAY_DECLARE_GLUE(params, binding)
    {
        if(!params.CanReturn()) return;
        const auto owner = binding->session;
        const bool accepted = params.ParamCount() == 6 && owner->Refresh(owner,
            Text(params.Param(0).ToText()), Text(params.Param(1).ToText()),
            Text(params.Param(2).ToText()), Text(params.Param(3).ToText()),
            Text(params.Param(4).ToText()), Text(params.Param(5).ToText()));
        params.Return(accepted ? "1" : "0");
    }, "[DomNameD][Url][Form][Ticket][ResponseFields][Callback]",
        "Read the CT revision header. Only a newer snapshot can supersede a push.");

    NewZayson.AddGlue("nodeclientstop", ZAY_DECLARE_GLUE(params, binding)
    {
        if(params.ParamCount() == 0) binding->session->Stop();
    }, nullptr, "Node 연결 종료 및 재접속 중단");
    return true;
}
