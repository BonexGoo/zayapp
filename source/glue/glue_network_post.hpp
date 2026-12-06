#pragma once
// Generic asynchronous form POST GLUE. Native transport uses Boss2D Platform;
// the WASM path uses browser fetch with the same credential/redirect isolation.
#include <platform/boss_platform.hpp>
#include <memory>
#if BOSS_WASM
    #include <emscripten.h>
    #include <cstdlib>
    #include <map>
#endif

namespace ZayPostDetail
{
    inline bool Letter(char c)
    {
        return ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || c == '_';
    }

    inline bool ValidName(const String& name, bool dotted = false)
    {
        const chars text = name;
        if(name.Length() == 0 || !Letter(text[0])) return false;
        for(sint32 i = 1; i < name.Length(); ++i)
        {
            const char c = text[i];
            if(c == '.' && dotted && i + 1 < name.Length() && Letter(text[i+1])) continue;
            if(!Letter(c) && !('0' <= c && c <= '9')) return false;
        }
        return true;
    }

    inline bool Allowed(const Strings& fields, const String& name)
    {
        for(sint32 i = 0; i < fields.Count(); ++i)
            if(fields[i] == name) return true;
        return false;
    }

    // Use a literal rather than treating returned text as a ZAY expression.
    inline void SetText(const String& name, String value)
    {
        // Context retains JSON's escaped forward slashes in URL values.
        // Normalize before quoting the value for the Solver/DOM.
        if(value.Left(6) == "https:" || value.Left(5) == "http:")
            value.Replace("\\/", "/");
        sint32 OffsetCheck = 0;
        Parser::GetFloat<double>(value, value.Length(), &OffsetCheck);
        if(OffsetCheck <= 0 || OffsetCheck != value.Length())
        {
            value.Replace("\\", "\\\\");
            value.Replace("'", "\\'");
            value.Replace("\r", "\\r");
            value.Replace("\n", "\\n");
            value = '\'' + value + '\'';
        }
        ZayWidgetDOM::SetValue(name, value);
    }

    // Copy only allowlisted fields; preserve array indexes and .count.
    inline void Publish(const Context& json, const Strings& fields, const String& prefix)
    {
        if(const sint32 count = json.LengthOfNamable())
        {
            for(sint32 i = 0; i < count; ++i)
            {
                chararray key;
                const auto& child = json(i, &key);
                const String name = &key[0];
                if(Allowed(fields, name)) Publish(child, fields, prefix + name + '.');
            }
        }
        else if(const sint32 count = json.LengthOfIndexable())
        {
            ZayWidgetDOM::SetValue(prefix + "count", String::FromInteger(count));
            for(sint32 i = 0; i < count; ++i)
                Publish(json[i], fields, prefix + String::FromInteger(i) + '.');
        }
        else if(auto value = json.GetText())
            SetText(prefix.Left(prefix.Length()-1), value);
        else
            ZayWidgetDOM::SetValue(prefix + "count", "0");
    }

    inline void Store(const String& prefix, sint32 ticket, sint32 status, sint32 http, chars error = "")
    {
        ZayWidgetDOM::RemoveVariables(prefix);
        ZayWidgetDOM::SetValue(prefix + "ticket", String::FromInteger(ticket));
        ZayWidgetDOM::SetValue(prefix + "status", String::FromInteger(status));
        ZayWidgetDOM::SetValue(prefix + "http", String::FromInteger(http));
        SetText(prefix + "error", error);
    }

    struct State
    {
        uint32 generation = 0;
        sint32 ticket = 0;
    };

    struct Payload
    {
        ZayGlue::Host host;
        std::shared_ptr<std::function<void(const String&, const String&)>> dispatch;
        std::weak_ptr<State> state;
        uint32 generation;
        sint32 ticket;
        String prefix, dom, callback;
        Strings fields;
        sint32 http = 0;
    };

    inline bool IsCurrent(const Payload& data)
    {
        const auto state = data.state.lock();
        return state && data.host.IsAlive() && state->generation == data.generation &&
            ZayWidgetDOM::ExistVariable(data.prefix + "ticket") &&
            ZayWidgetDOM::GetValue(data.prefix + "ticket").ToInteger() == data.ticket;
    }

    inline void Notify(const Payload& data)
    {
        if(0 < data.callback.Length()) (*data.dispatch)(data.callback, data.dom);
        Platform::UpdateAllViews();
    }

    inline void Failed(const Payload& data, chars error)
    {
        BOSS_TRACE("[POST.GLUE] FAIL ticket=%d HTTP=%d error=%s", data.ticket, data.http, error);
        if(!IsCurrent(data))
        { BOSS_TRACE("[POST.GLUE] FAIL ignored: request no longer current"); return; }
        Store(data.prefix, data.ticket, -1, data.http, error);
        Notify(data);
    }

    inline void Received(payload raw, chars text)
    {
        std::unique_ptr<Payload> data((Payload*) raw);
        BOSS_TRACE("[POST.GLUE] RECV ticket=%d HTTP=%d body=%s", data->ticket, data->http, text? "present" : "none");
        if(!IsCurrent(*data))
        { BOSS_TRACE("[POST.GLUE] RECV ignored: host/generation/ticket changed"); return; }
        if(!text)
        {
            Failed(*data, (300 <= data->http && data->http < 400)? "REDIRECT_BLOCKED" :
                (data->http? "HTTP_ERROR" : "NETWORK_ERROR"));
            return;
        }
        const String response = String(text).Trim();
        if(response.Left(1) != "{" || response.Right(1) != "}")
        {
            Failed(*data, "INVALID_JSON");
            return;
        }
        const Context json(ST_Json, SO_OnlyReference, response);
        // The first field must be an actual top-level member. Empty arrays/objects
        // may have no children in Context, so check presence by enumerating keys.
        bool found = false;
        for(sint32 i = 0; i < json.LengthOfNamable(); ++i)
        {
            chararray key;
            const auto& child = json(i, &key);
            if(data->fields[0] != String(&key[0])) continue;
            found = (child.LengthOfNamable() || child.LengthOfIndexable() || !child.GetText());
            break;
        }
        if(!found)
        {
            Failed(*data, "RESPONSE_SCHEMA");
            return;
        }
        Store(data->prefix, data->ticket, 1, data->http);
        Publish(json, data->fields, data->prefix + "data.");
        BOSS_TRACE("[POST.GLUE] DOM published ticket=%d status=1 HTTP=%d callback=%s",
            data->ticket, data->http, data->callback.Length()? "yes" : "no");
        Notify(*data);
    }

    #if BOSS_WASM
        // The existing network module includes this header once. All GLUE calls
        // and completions follow Host's UI-thread lifetime contract. fetch also
        // runs in a Web Worker if that is where the WASM UI runtime lives; no
        // main-thread proxy, Asyncify or -sFETCH link option is required.
        // Keep this helper self-contained under Emscripten dead-code removal:
        // EM_JS does not infer its UTF8 helper or native allocation dependencies.
        EM_JS_DEPS(zay_post_utf8, "$UTF8ToString");

        extern "C" EMSCRIPTEN_KEEPALIVE void* ZayPostWasmAllocate(sint32 size)
        {
            return (0 < size)? std::malloc(static_cast<std::size_t>(size)) : nullptr;
        }

        extern "C" EMSCRIPTEN_KEEPALIVE void ZayPostWasmRelease(void* memory)
        {
            std::free(memory);
        }

        inline std::map<sint32, std::unique_ptr<Payload>>& WasmRequests()
        {
            static std::map<sint32, std::unique_ptr<Payload>> requests;
            return requests;
        }

        extern "C" EMSCRIPTEN_KEEPALIVE void ZayPostWasmComplete(
            sint32 id, sint32 http, const char* text, sint32 error)
        {
            auto& requests = WasmRequests();
            const auto found = requests.find(id);
            if(found == requests.end()) return;
            auto data = std::move(found->second);
            requests.erase(found); // Consume before a notification can re-enter.
            data->http = http;
            if(error)
            {
                const char* reason = "NETWORK_ERROR";
                switch(error)
                {
                case 2: reason = "TIMEOUT"; break;
                case 3: reason = "INVALID_HEADER"; break;
                case 4: reason = "RESPONSE_TOO_LARGE"; break;
                case 5: reason = "BROWSER_TRANSPORT_UNAVAILABLE"; break;
                case 6: reason = "REDIRECT_BLOCKED"; break;
                case 7: reason = "RESPONSE_ALLOCATION_FAILED"; break;
                }
                Failed(*data, reason);
            }
            else Received(data.release(), text);
        }

        EM_JS(void, ZayPostWasmSubmit, (int id, const char* urlptr,
            const char* bodyptr, const char* headersptr), {
            // Numeric errors match ZayPostWasmComplete. An ordinary fetch
            // rejection cannot reveal whether CORS, TLS or a redirect caused it.
            // Do not mislabel that rejection, log URLs/bodies, or retry a POST.
            var requests = Module['zayFormPostRequests'];
            if(!requests) requests = Module['zayFormPostRequests'] = new Map();
            var request = {done: false, timer: null, controller: null, http: 0};
            requests.set(id, request);
            var finish = function(http, bytes, error) {
                if(request.done) return;
                request.done = true;
                requests.delete(id);
                if(request.timer !== null) clearTimeout(request.timer);
                var pointer = 0;
                try {
                    if(bytes !== null) {
                        pointer = _ZayPostWasmAllocate(bytes.byteLength + 1);
                        if(!pointer) error = 7;
                        else {
                            HEAPU8.set(bytes, pointer);
                            HEAPU8[pointer + bytes.byteLength] = 0;
                        }
                    }
                    _ZayPostWasmComplete(id, http, pointer, error);
                } finally {
                    if(pointer) _ZayPostWasmRelease(pointer);
                }
            };
            if(typeof fetch !== 'function' || typeof AbortController !== 'function' ||
                typeof Headers !== 'function') {
                finish(0, null, 5);
                return;
            }
            var url = UTF8ToString(urlptr);
            var body = UTF8ToString(bodyptr);
            var headers = new Headers({
                'Content-Type': 'application/x-www-form-urlencoded; charset=UTF-8',
                'Accept': 'application/json'
            });
            try {
                var lines = UTF8ToString(headersptr).split('\n');
                for(var index = 0; index < lines.length; ++index) {
                    var line = lines[index].trim();
                    if(!line) continue;
                    var colon = line.indexOf(':');
                    var name = line.slice(0, colon).trim();
                    var value = line.slice(colon + 1).trim();
                    var lower = name.toLowerCase();
                    if(colon <= 0 || !name || !/^[A-Za-z0-9-]+$/.test(name) ||
                        value.indexOf('\r') >= 0 || value.indexOf('\n') >= 0 ||
                        lower === 'host' || lower === 'content-length' ||
                        lower === 'transfer-encoding' || lower === 'connection' ||
                        lower === 'cookie') {
                        finish(0, null, 3);
                        return;
                    }
                    headers.set(name, value);
                }
            } catch(error) {
                finish(0, null, 3);
                return;
            }
            request.controller = new AbortController();
            request.timer = setTimeout(function() {
                if(request.done) return;
                request.controller.abort();
                finish(request.http, null, 2);
            }, 10000);
            var maximum = 16 * 1024 * 1024;
            var stopped = function(http, error) {
                request.controller.abort();
                finish(http, null, error);
            };
            Promise.resolve().then(function() {
                if(request.done) return null;
                return fetch(url, {
                    method: 'POST', body: body, headers: headers,
                    credentials: 'omit', redirect: 'error', mode: 'cors',
                    cache: 'no-store', referrerPolicy: 'no-referrer',
                    signal: request.controller.signal
                });
            }).then(async function(response) {
                if(request.done || !response) return;
                var http = response.status;
                request.http = http;
                if(response.redirected || (300 <= http && http < 400)) {
                    stopped(http, 6);
                    return;
                }
                if(http < 200 || 300 <= http) {
                    // Keep the actual HTTP status; Received maps this to HTTP_ERROR.
                    stopped(http, 0);
                    return;
                }
                var declared = Number(response.headers.get('content-length'));
                if(Number.isFinite(declared) && maximum < declared) {
                    stopped(http, 4);
                    return;
                }
                var bytes;
                if(response.body && typeof response.body.getReader === 'function') {
                    var reader = response.body.getReader();
                    var chunks = [], total = 0;
                    try {
                        while(!request.done) {
                            var part = await reader.read();
                            if(request.done) return;
                            if(part.done) break;
                            total += part.value.byteLength;
                            if(maximum < total) {
                                stopped(http, 4);
                                return;
                            }
                            chunks.push(part.value);
                        }
                    } finally {
                        reader.releaseLock();
                    }
                    if(request.done) return;
                    bytes = new Uint8Array(total);
                    var offset = 0;
                    for(var item = 0; item < chunks.length; ++item) {
                        bytes.set(chunks[item], offset);
                        offset += chunks[item].byteLength;
                    }
                } else {
                    // Older fetch implementations may not expose a stream.
                    bytes = new Uint8Array(await response.arrayBuffer());
                    if(request.done) return;
                    if(maximum < bytes.byteLength) {
                        stopped(http, 4);
                        return;
                    }
                }
                finish(http, bytes, 0);
            }).catch(function(error) {
                // Timeout/reset already consumed their request, so late errors
                // from abort or an old response cannot publish or notify twice.
                if(!request.done) finish(request.http, null, 1);
            });
        });

        EM_JS(void, ZayPostWasmCancel, (int id), {
            var requests = Module['zayFormPostRequests'];
            var request = requests && requests.get(id);
            if(!request || request.done) return;
            request.done = true;
            requests.delete(id);
            if(request.timer !== null) clearTimeout(request.timer);
            if(request.controller) request.controller.abort();
        });

        inline void CancelWasm(const std::shared_ptr<State>& state)
        {
            auto& requests = WasmRequests();
            for(auto i = requests.begin(); i != requests.end();)
            {
                if(i->second->state.lock() != state) { ++i; continue; }
                const sint32 id = i->first;
                i = requests.erase(i);
                ZayPostWasmCancel(id);
            }
        }

        inline void SendWasm(std::unique_ptr<Payload> data, const String& url,
            const String& body, const String& headers)
        {
            auto& requests = WasmRequests();
            static sint32 next = 0;
            do { next = (next >= 2147483646)? 1 : next + 1; }
            while(requests.count(next));
            const sint32 id = next;
            requests.emplace(id, std::move(data));
            ZayPostWasmSubmit(id, url, body, headers);
        }
    #endif
}

inline void RegisterRestPostForm(ZaySon& NewZayson, const ZayGlue::Host& host,
    const std::shared_ptr<std::function<void(const String&, const String&)>>& DispatchCallback)
{
    const auto state = std::make_shared<ZayPostDetail::State>();
    NewZayson.AddGlue("restpostreset", ZAY_DECLARE_GLUE(params, state)
    {
        // Ignore outstanding replies after logout/server change; no HTTP session.
        ++state->generation;
        #if BOSS_WASM
            ZayPostDetail::CancelWasm(state);
        #endif
        BOSS_TRACE("[POST.GLUE] RESET");
    }, nullptr, "Invalidate outstanding form POST replies");
    NewZayson.AddGlue("restpostform", ZAY_DECLARE_GLUE(params, host, DispatchCallback, state)
    {
        using namespace ZayPostDetail;
        const sint32 argc = params.ParamCount();
        BOSS_TRACE("[POST.GLUE] ENTER argc=%d host=%d", argc, host.IsAlive()? 1 : 0);
        if(argc < 5 || ((argc - 5) % 2) != 0 || !host.IsAlive())
        { BOSS_TRACE("[POST.GLUE] REJECT: invalid argument count or host"); return; }
        const String dom = params.Param(0).ToText();
        if(dom.Left(2) != "d." || !ValidName(dom.Offset(2), true))
        { BOSS_TRACE("[POST.GLUE] REJECT: invalid DOM name"); return; }
        const String prefix = dom.Offset(2) + '.';
        if(state->ticket >= 2147483646) state->ticket = 0;
        const sint32 ticket = ++state->ticket;
        auto data = std::unique_ptr<Payload>(new Payload({host, DispatchCallback, state,
            state->generation, ticket, prefix, dom, params.Param(3).ToText(), Strings(), 0}));
        Store(prefix, ticket, 0, 0);
        BOSS_TRACE("[POST.GLUE] START ticket=%d status=0", ticket);
        const String url = params.Param(1).ToText();
        // Credentials must never be transmitted in a query, URL userinfo, or over HTTP.
        if(url.Left(8) != "https://" || url.Length() <= 8 || url.Find(0, "?") >= 0 ||
            url.Find(0, "#") >= 0 || url.Find(0, "@") >= 0 || url.Find(0, "\\") >= 0 ||
            url.Find(0, "\r") >= 0 || url.Find(0, "\n") >= 0)
        { Failed(*data, "HTTPS_URL_REQUIRED"); return; }
        const Strings requested = String::Split(params.Param(2).ToText(), ',');
        for(sint32 i = 0; i < requested.Count(); ++i)
        {
            const String field = requested[i].Trim();
            if(field.Length() == 0) continue;
            if(!ValidName(field)) { Failed(*data, "INVALID_RESPONSE_FIELD"); return; }
            data->fields.AtAdding() = field;
        }
        if(data->fields.Count() == 0) { Failed(*data, "RESPONSE_FIELDS_REQUIRED"); return; }
        String body;
        for(sint32 i = 5; i < argc; i += 2)
        {
            const String key = params.Param(i).ToText();
            if(key.Length() == 0) { Failed(*data, "INVALID_FORM_FIELD"); return; }
            if(body.Length() > 0) body += '&';
            body += key.ToUrlString();
            body += '=';
            body += params.Param(i+1).ToText().ToUrlString();
        }
        const String headers = params.Param(4).ToText();
        // The callback owns its payload; the status pointer belongs to that payload.
        BOSS_TRACE("[POST.GLUE] SEND ticket=%d fields=%d", data->ticket, (argc - 5) / 2);
        #if BOSS_WASM
            SendWasm(std::move(data), url, body, headers);
        #else
            auto* pending = data.release();
            Platform::Utility::SendRequest(url, Received, pending, body, headers, &pending->http);
        #endif
        BOSS_TRACE("[POST.GLUE] SendRequest returned");
        // No logging of credentials, form data or unfiltered responses.
    }, "[DomNameD:'d.reply'][HttpsUrl:'https://example.com/api'][ResponseFields:'items,name'][CallBack:''][Headers:''][Key:'key'][Value:'value']",
        "Asynchronous HTTPS form POST with response-field allowlist");
}
