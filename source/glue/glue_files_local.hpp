#pragma once
#include <vector>
#include <platform/boss_platform.hpp>

// The host supplies the approved root. Resolve document paths with join()
// before passing absolute names to the operations below.
namespace LocalFiles {
using File = BOSS::Platform::File;
using BOSS::String;
using BOSS::WString;

namespace detail {
enum class Kind { invalid, missing, directory, regular };

inline String absolute(String path) {
    path.Replace('\\', '/');
    // BOSS normalizes a Unix path without a drive prefix as relative.
    if (path.Left(1) == "/") path = String("Q:").AddTail(path, path.Length());
    if (path.Length() < 3 || path.Middle(1, 2) != ":/" || path.Find(0, "//") >= 0) return {};
    const char c = path[0];
    if (!(('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z'))) return {};
    if (path.Length() > 3 && path.Right(1) == "/") path.SubTail(1);
    return path;
}

inline bool component(const String& name) {
    if (!name.Length() || name.Right(1) == "." || name.Right(1) == " ") return false;
    for (sint32 i = 0; i < name.Length(); ++i) {
        const uint08 c = (uint08)name[i];
        if (c < 32 || c == 127 || c == ':' || c == '/' || c == '\\'
            || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
        // Reject malformed or overlong UTF-8 before conversion to wide paths.
        if (c < 0x80) continue;
        if (c < 0xc2 || c > 0xf4) return false;
        sint32 extra = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        if (extra >= name.Length() - i) return false;
        const auto next = (uint08)name[i + 1];
        if ((c == 0xe0 && next < 0xa0) || (c == 0xed && next >= 0xa0)
            || (c == 0xf0 && next < 0x90) || (c == 0xf4 && next >= 0x90)) return false;
        while (extra--) if ((name[++i] & 0xc0) != 0x80) return false;
    }
    const sint32 dot = name.Find(0, ".");
    const auto stem = (dot < 0 ? name : name.Left(dot)).Trim().Upper();
    if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL"
        || stem == "CONIN$" || stem == "CONOUT$") return false;
    if (stem.Left(3) == "COM" || stem.Left(3) == "LPT") {
        const auto suffix = stem.Offset(3);
        if ((suffix.Length() == 1 && suffix[0] >= '0' && suffix[0] <= '9')
            || suffix == "\xc2\xb9" || suffix == "\xc2\xb2" || suffix == "\xc2\xb3") return false;
    }
    return true;
}

// GetAttributes may also return -1 for a dangling link. The parent must
// confirm that a name really is absent before creation.
inline bool absent(const String& dir, const String& name) {
    struct Query { const String& name; bool found; } query{name, false};
    const auto count = File::Search(dir, [](chars item, payload p) {
        auto& q = *static_cast<Query*>(p);
        if (!q.name.CompareNoCase(String(item))) q.found = true;
    }, &query, false);
    return count >= 0 && !query.found;
}

inline Kind inspect(const String& path) {
    if (path.Length() < 3) return Kind::invalid;
    String parent = path.Left(3);
    const auto root = File::GetAttributes(WString::FromChars(parent));
    if (root < 0 || !(root & 0x10) || (root & 0x400)) return Kind::invalid;
    bool missing = false;
    for (sint32 i = 3; i < path.Length();) {
        const auto end = path.Find(i, "/");
        const auto part = end < 0 ? path.Offset(i) : path.Middle(i, end - i);
        if (!component(part)) return Kind::invalid;
        if (!missing) {
            const auto next = end < 0 ? path : path.Left(end);
            const auto attrs = File::GetAttributes(WString::FromChars(next));
            if (attrs < 0) {
                if (!absent(parent, part)) return Kind::invalid;
                missing = true;
            } else if (attrs & 0x400) return Kind::invalid;
            else if (!(attrs & 0x10))
                return end < 0 && File::Exist(next) ? Kind::regular : Kind::invalid;
            parent = next;
        }
        if (end < 0) break;
        i = end + 1;
    }
    return missing ? Kind::missing : Kind::directory;
}
} // namespace detail

inline bool folder(const String& absolute) {
    return detail::inspect(detail::absolute(absolute)) == detail::Kind::directory;
}
inline bool goodRoot(const String& absolute) { return folder(absolute); }
inline bool file(const String& absolute) {
    return detail::inspect(detail::absolute(absolute)) == detail::Kind::regular;
}

inline String join(const String& root, const String& relative, bool allowMissing = true) {
    String path = detail::absolute(root);
    if (detail::inspect(path) != detail::Kind::directory) return {};
    if (!relative.Length()) return path;
    if (relative.Left(1) == "/" || relative.Right(1) == "/" || relative.Find(0, "\\") >= 0) return {};
    if (path.Right(1) != "/") path += '/';
    path.AddTail(relative, relative.Length());
    const auto kind = detail::inspect(path);
    if (kind == detail::Kind::invalid || (!allowMissing && kind == detail::Kind::missing)) return {};
    return path;
}

inline bool make(const String& absolute, bool exclusive = false) {
    const auto path = detail::absolute(absolute);
    const auto type = detail::inspect(path);
    if (type == detail::Kind::directory) return !exclusive;
    return type == detail::Kind::missing && File::CreateDir(WString::FromChars(path), true) && folder(path);
}

inline std::vector<String> list(const String& absolute) {
    std::vector<String> names;
    const auto path = detail::absolute(absolute);
    if (folder(path)) File::Search(path, [](chars item, payload p) {
        static_cast<std::vector<String>*>(p)->emplace_back(item);
    }, &names, false);
    return names;
}

inline String readChecked(const String& absolute, bool& success) {
    success=false;
    const auto path = detail::absolute(absolute);
    uint64 n = 0;
    if (!file(path) || File::GetAttributes(WString::FromChars(path), &n) < 0 || n > 0x7ffffffe) return {};
    std::vector<uint08> data((sint32)n);
    const auto input = File::OpenForRead(path);
    if (!input) return {};
    const bool ok = !n || File::Read(input, data.data(), (sint32)n) == (sint32)n;
    File::Close(input);
    // String::FromFile strips UTF-8 BOMs. Preserve the original bytes here.
    success=ok;
    return ok && n ? String((chars)data.data(), (sint32)n) : String();
}

inline String read(const String& absolute) {
    bool success;
    return readChecked(absolute,success);
}

namespace detail {
// Serialized host operations. Rename does not replace existing files on all
// backends. Preserve the previous file until installation succeeds.
template<class Emit>
inline bool replace(const String& path, bool overwrite, uint64 size, Emit emit) {
    const auto before = inspect(path);
    if (before != Kind::missing && !(overwrite && before == Kind::regular)) return false;
    sint32 pos = path.Length();
    while (pos > 0 && path[pos - 1] != '/') --pos;
    char token[] = ".write-XXXXXXXXXXXX";
    if (!File::Tempname(token, sizeof(token) - 1)) return false;
    const String temp = path.Left(pos) + token, backup = temp + ".bak";
    if (inspect(temp) != Kind::missing || inspect(backup) != Kind::missing) return false;
    const auto output = File::OpenForWrite(temp);
    if (!output) return false;
    bool ok = emit(output);
    File::Close(output);
    const auto dest = WString::FromChars(path), stage = WString::FromChars(temp), old = WString::FromChars(backup);
    uint64 written = 0;
    ok = ok && File::GetAttributes(stage, &written) >= 0 && written == size && inspect(path) == before;
    const bool moved = ok && before == Kind::regular && File::Rename(dest, old);
    if (ok && (before == Kind::missing || moved) && File::Rename(stage, dest)) {
        if (moved) File::Remove(old);
        return true;
    }
    if (moved) File::Rename(old, dest); // On restoration failure retain the backup.
    File::Remove(stage);
    return false;
}
} // namespace detail

inline bool writeBytes(const String& absolute, bytes data, sint32 count) {
    if (count < 0 || (!data && count)) return false;
    return detail::replace(detail::absolute(absolute), true, count, [&](id_file out) {
        return !count || File::Write(out, data, count) == count;
    });
}
inline bool write(const String& absolute, const String& text) {
    return writeBytes(absolute, (bytes)(chars)text, text.Length());
}

inline bool copy(const String& sourceAbs, const String& destAbs, bool overwrite = false) {
    const auto src = detail::absolute(sourceAbs), dst = detail::absolute(destAbs);
    uint64 size = 0;
    if (!src.CompareNoCase(dst) || !file(src) || File::GetAttributes(WString::FromChars(src), &size) < 0)
        return false;
    return detail::replace(dst, overwrite, size, [&](id_file out) {
        const auto in = File::OpenForRead(src);
        if (!in) return false;
        uint08 block[32768];
        uint64 left = size;
        while (left) {
            const sint32 chunk = (sint32)(left < sizeof(block) ? left : sizeof(block));
            if (File::Read(in, block, chunk) != chunk || File::Write(out, block, chunk) != chunk) break;
            left -= chunk;
        }
        File::Close(in);
        return left == 0;
    });
}
} // namespace LocalFiles
