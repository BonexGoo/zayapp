#pragma once
// Generic asynchronous form POST GLUE. Transport is owned by Boss2D Platform.
#include <platform/boss_platform.hpp>
#include <memory>
#include <string>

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

    // bx261217: a top-level opaque ID map is opt-in twice: "name,__idmap_name".
    // Do not open the normal recursive field allowlist to arbitrary property names.
    // Each accepted key is decimal and each value is a single quoted token.
    inline bool PublishIdMaps(const Context& root, const Strings& fields, const String& prefix)
    {
        bool privateReply = false;
        for(sint32 i = 0; i < fields.Count(); ++i)
        {
            const String& selector = fields[i];
            if(selector.Left(8) != "__idmap_" || selector.Length() <= 8) continue;
            const String name = selector.Offset(8);
            if(!Allowed(fields, name)) continue;
            const auto& values = root((chars) name);
            const sint32 count = values.LengthOfNamable();
            if(!count) continue;
            privateReply = true;
            for(sint32 j = 0; j < count; ++j)
            {
                chararray key;
                const auto& item = values(j, &key);
                const String id(&key[0]);
                if(id.Length() == 0 || id.Length() > 20 || !item.GetText() ||
                    item.LengthOfNamable() || item.LengthOfIndexable()) continue;
                bool valid = true;
                for(sint32 k = 0; k < id.Length(); ++k)
                    if(id[k] < '0' || '9' < id[k]) { valid = false; break; }
                const String token(item.GetText());
                if(!valid || !token.Length() || token.Length() > 512) continue;
                for(sint32 k = 0; k < token.Length(); ++k)
                {
                    const char c = token[k];
                    if(!Letter(c) && (c < '0' || '9' < c) && c != '.' && c != '-')
                    { valid = false; break; }
                }
                if(valid) ZayWidgetDOM::SetValue(prefix + name + '.' + id, '\'' + token + '\'');
            }
        }
        return privateReply;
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
        PublishIdMaps(json, data->fields, data->prefix + "data.");
        BOSS_TRACE("[POST.GLUE] DOM published ticket=%d status=1 HTTP=%d callback=%s",
            data->ticket, data->http, data->callback.Length()? "yes" : "no");
        Notify(*data);
    }

    // General text-only POST: preserve the wire body separately from parsed fields.
    inline String TextLiteral(String value)
    {
        value.Replace("\\", "\\\\"); value.Replace("'", "\\'");
        value.Replace("\r", "\\r"); value.Replace("\n", "\\n"); value.Replace("\t", "\\t");
        return '\'' + value + '\'';
    }

    inline String EncodeBase64(bytes data, sint32 size)
    {
        static const char Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        // Use a contiguous buffer, avoiding repeated reallocations for large responses.
        std::string output;
        output.reserve(((size + 2) / 3) * 4);
        for(sint32 i = 0; i < size; i += 3)
        {
            const uint32 a = data[i];
            const uint32 b = i + 1 < size? data[i + 1] : 0;
            const uint32 c = i + 2 < size? data[i + 2] : 0;
            const uint32 v = (a << 16) | (b << 8) | c;
            output += Alphabet[(v >> 18) & 63];
            output += Alphabet[(v >> 12) & 63];
            output += i + 1 < size? Alphabet[(v >> 6) & 63] : '=';
            output += i + 2 < size? Alphabet[v & 63] : '=';
        }
        return String(output.c_str(), (sint32) output.size());
    }

    struct BodyPayload
    {
        Payload request;
        uint64 started = 0;
        sint32 size = 0;
        sint32 limit = 0;
    };

    inline void BodyReceived(payload raw, chars text)
    {
        std::unique_ptr<BodyPayload> data((BodyPayload*) raw);
        auto& req = data->request;
        if(!IsCurrent(req)) return;
        const bool ok = text && 200 <= req.http && req.http < 300 && 0 <= data->size && data->size <= data->limit;
        Store(req.prefix, req.ticket, ok? 1 : -1, req.http,
            ok? "" : (data->size > data->limit? "RESPONSE_LIMIT" : "REQUEST_FAILED"));
        const uint64 now = Platform::Utility::CurrentTimeMsec();
        ZayWidgetDOM::SetValue(req.prefix + "latency_ms", String::FromInteger((sint64)(now >= data->started? now - data->started : 0)));
        ZayWidgetDOM::SetValue(req.prefix + "bytes", String::FromInteger(data->size));
        ZayWidgetDOM::SetValue(req.prefix + "schema", "0");
        ZayWidgetDOM::SetValue(req.prefix + "body", "''");
        ZayWidgetDOM::SetValue(req.prefix + "body_b64", "''");
        if(text && 0 <= data->size && data->size <= data->limit)
        {
            const String response = String(text, data->size);
            const String trimmed = String(response).Trim();
            // The exact response bytes are safe to store/export as Base64.
            ZayWidgetDOM::SetValue(req.prefix + "body_b64", TextLiteral(EncodeBase64((bytes) text, data->size)));
            // Expose short plain text for protocol parsing; arbitrary text stays in Base64.
            bool plain = trimmed.Length() <= 4096;
            const chars trimmedText = trimmed;
            for(sint32 i = 0; plain && i < trimmed.Length(); ++i)
                if((uint08) trimmedText[i] < 32 || trimmedText[i] == '\'' || trimmedText[i] == '\\') plain = false;
            if(plain) ZayWidgetDOM::SetValue(req.prefix + "body", TextLiteral(trimmed));
            if(ok && req.fields.Count() && trimmed.Left(1) == "{" && trimmed.Right(1) == "}")
            {
                const Context json(ST_Json, SO_OnlyReference, response, response.Length());
                bool found = false;
                for(sint32 i = 0; i < json.LengthOfNamable(); ++i)
                {
                    chararray key;
                    const auto& child = json(i, &key);
                    if(req.fields[0] == String(&key[0]))
                    {found = child.LengthOfNamable() || child.LengthOfIndexable() || !child.GetText(); break;}
                }
                if(found)
                {
                    Publish(json, req.fields, req.prefix + "data.");
                    if(PublishIdMaps(json, req.fields, req.prefix + "data."))
                    {
                        // Opaque tokens are transient. Do not retain a second copy for export.
                        ZayWidgetDOM::SetValue(req.prefix + "body", "''");
                        ZayWidgetDOM::SetValue(req.prefix + "body_b64", "''");
                    }
                    ZayWidgetDOM::SetValue(req.prefix + "schema", "1");
                }
            }
        }
        Platform::UpdateAllViews();
    }
}

inline void RegisterRestPostForm(ZaySon& NewZayson, const ZayGlue::Host& host,
    const std::shared_ptr<std::function<void(const String&, const String&)>>& DispatchCallback)
{
    const auto state = std::make_shared<ZayPostDetail::State>();
    NewZayson.AddGlue("restpostreset", ZAY_DECLARE_GLUE(params, state)
    {
        // Ignore outstanding replies after logout/server change; no HTTP session.
        ++state->generation;
        BOSS_TRACE("[POST.GLUE] RESET");
    }, nullptr, "Invalidate outstanding form POST replies");
    NewZayson.AddGlue("restpostform", ZAY_DECLARE_GLUE(params, host, DispatchCallback, state)
    {
        using namespace ZayPostDetail;
        const sint32 argc = params.ParamCount();
        BOSS_TRACE("[POST.GLUE] ENTER argc=%d host=%d", argc, host.IsAlive()? 1 : 0);
        if(argc < 5 || !host.IsAlive())
        { BOSS_TRACE("[POST.GLUE] REJECT: invalid argument count or host"); return; }
        // Optional trailing 0/1 after the complete Key,Value pairs.
        const bool hasTlsOption = ((argc - 5) % 2) != 0;
        const sint32 formEnd = argc - (hasTlsOption? 1 : 0);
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
        const String tlsOption = hasTlsOption? params.Param(argc - 1).ToText() : String("0");
        if(tlsOption != "0" && tlsOption != "1")
        { Failed(*data, "INVALID_TLS_OPTION"); return; }
        const bool ignoreSslErrors = (tlsOption == "1");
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
        for(sint32 i = 5; i < formEnd; i += 2)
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
        auto* pending = data.release();
        BOSS_TRACE("[POST.GLUE] SEND ticket=%d fields=%d", pending->ticket, (formEnd - 5) / 2);
        Platform::Utility::SendRequest(url, Received, pending, body, headers, &pending->http, nullptr, ignoreSslErrors);
        BOSS_TRACE("[POST.GLUE] SendRequest returned");
        // No logging of credentials, form data or unfiltered responses.
    }, "[DomNameD:'d.reply'][HttpsUrl:'https://example.com/api'][ResponseFields:'items,name'][CallBack:''][Headers:''][Key:'key'][Value:'value']#[IgnoreSSLErrors:0]",
        "Asynchronous HTTPS form POST with response-field allowlist");

    // Raw body POST, independent of the application's URL, protocol and business rules.
    NewZayson.AddGlue("restpostbody", ZAY_DECLARE_GLUE(params, host, DispatchCallback, state)
    {
        using namespace ZayPostDetail;
        const sint32 argc = params.ParamCount();
        if(argc < 5 || argc > 7 || !host.IsAlive()) return;
        const String dom = params.Param(0).ToText();
        if(dom.Left(2) != "d." || !ValidName(dom.Offset(2), true)) return;
        const String prefix = dom.Offset(2) + '.';
        if(state->ticket >= 2147483646) state->ticket = 0;
        const sint32 ticket = ++state->ticket;
        Store(prefix, ticket, 0, 0);
        const String url = params.Param(1).ToText();
        if((url.Left(8) != "https://" && url.Left(7) != "http://") || url.Length() <= 7 ||
            url.Find(0, "#") >= 0 || url.Find(0, "@") >= 0 || url.Find(0, "\\") >= 0 ||
            url.Find(0, "\r") >= 0 || url.Find(0, "\n") >= 0)
        {Store(prefix, ticket, -1, 0, "INVALID_HTTP_URL"); return;}
        auto data = std::unique_ptr<BodyPayload>(new BodyPayload{
            {host, DispatchCallback, state, state->generation, ticket, prefix, dom, String(), Strings(), 0}});
        const Strings requested = String::Split(params.Param(4).ToText(), ',');
        for(sint32 i = 0; i < requested.Count(); ++i)
        {
            const String field = String(requested[i]).Trim();
            if(!field.Length()) continue;
            if(!ValidName(field)) {Store(prefix, ticket, -1, 0, "INVALID_RESPONSE_FIELD"); return;}
            data->request.fields.AtAdding() = field;
        }
        const String tlsOption = (6 < argc)? params.Param(6).ToText() : String("0");
        if(tlsOption != "0" && tlsOption != "1")
        {Store(prefix, ticket, -1, 0, "INVALID_TLS_OPTION"); return;}
        const bool ignoreSslErrors = (tlsOption == "1");
        if(ignoreSslErrors && url.Left(8) != "https://")
        {Store(prefix, ticket, -1, 0, "HTTPS_URL_REQUIRED"); return;}
        data->limit = 5 < argc? (sint32) params.Param(5).ToInteger() : 1024 * 1024;
        if(data->limit < 1 || data->limit > 8 * 1024 * 1024)
        {Store(prefix, ticket, -1, 0, "INVALID_RESPONSE_LIMIT"); return;}
        const String body = params.Param(2).ToText();
        const String headers = params.Param(3).ToText();
        data->started = Platform::Utility::CurrentTimeMsec();
        auto* pending = data.release();
        Platform::Utility::SendRequest(url, BodyReceived, pending, body, headers, &pending->request.http, &pending->size, ignoreSslErrors);
    }, "[DomNameD][Url][Body][Headers][ResponseFields:'']#[MaxResponseBytes:1048576][IgnoreSSLErrors:0]",
        "Raw asynchronous HTTP POST. Poll status/ticket; raw response is Base64 and optional selected JSON fields are published.");

    // Generic template and wire-data utilities; no application-specific fields.
    NewZayson.AddGlue("textreplace", ZAY_DECLARE_GLUE(params)
    {
        if(!params.CanReturn() || params.ParamCount() < 3 || params.ParamCount() % 2 == 0) return;
        String text = params.Param(0).ToText();
        for(sint32 i = 1; i < params.ParamCount(); i += 2)
        {
            const String key = params.Param(i).ToText();
            if(key.Length()) text.Replace(key, params.Param(i + 1).ToText());
        }
        params.Return(ZayPostDetail::TextLiteral(text));
    }, "[Text][Search][Replacement]#[Search2][Replacement2]", "Replace text placeholders");
    NewZayson.AddGlue("getcommentbase64", ZAY_DECLARE_GLUE(params)
    {
        if(params.ParamCount() != 2 || !params.CanReturn()) return;
        const String dom = params.Param(0).ToText();
        if(dom.Left(2) != "d." || !ZayPostDetail::ValidName(dom.Offset(2), true)) return;
        const String text = ZayWidgetDOM::GetComment(dom.Offset(2));
        const sint32 limit = params.Param(1).ToInteger();
        if(limit < 0 || limit > 8 * 1024 * 1024 || text.Length() > limit) {params.Return("''"); return;}
        params.Return(ZayPostDetail::TextLiteral(ZayPostDetail::EncodeBase64((bytes)(chars) text, text.Length())));
    }, "[DomNameD][MaxBytes]", "Read exact comment bytes as Base64");
}
