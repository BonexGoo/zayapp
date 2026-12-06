#pragma once
// Read-only directory/image primitives. C++17; no DOM, rendering or app dependency.
#include <cstdint>
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace BOSS { namespace FileMedia {
constexpr std::uint64_t MaxFileBytes = 32ull * 1024 * 1024;
constexpr std::uint64_t MaxImagePixels = 32ull * 1024 * 1024;
constexpr std::size_t MaxDirectoryItems = 100000;
struct Entry {
    std::string name, path, extension;
    std::uint64_t bytes = 0;
    std::filesystem::file_time_type modified;
};
struct Directory {
    std::string error, root, title;
    std::vector<Entry> entries;
};
struct ImageBytes {
    std::string error, name, extension;
    std::vector<unsigned char> bytes;
    int width = 0, height = 0;
};
struct ImageHeader {
    int width = 0, height = 0;
    std::string error;
};
struct PageGroup {
    int index = -1, count = 0;
    bool spread = false;
};
struct LayoutResult {
    std::string state = "loading", error;
    PageGroup current, previous, next;
};
// One immutable directory snapshot, one asynchronous header scan. Queries for
// both capacities share its metadata and canonical group table.
class LayoutCache {
public:
    explicit LayoutCache(std::shared_ptr<const Directory> directory);
    ~LayoutCache();
    LayoutCache(const LayoutCache&) = delete;
    LayoutCache& operator=(const LayoutCache&) = delete;
    LayoutResult Query(int index, int capacity);
    void Cancel();
private:
    struct State;
    std::shared_ptr<State> state_;
};
bool NaturalLess(const std::string& a, const std::string& b);
Directory OpenDirectory(const std::string& root, const std::string& extensions);
int FindName(const Directory& directory, const std::string& exactName);
ImageBytes ReadImage(const Entry& entry, const std::string& root);
ImageBytes ReadImagePath(const std::string& fullPath);
ImageHeader ReadImageHeader(const Entry& entry, const std::string& root,
    const std::atomic<bool>* canceled = nullptr);
std::string PathKey(const std::string& canonicalRoot);
std::string JsonQuote(const std::string& text);
std::string EntryJson(const Entry& item, int index);
} }
