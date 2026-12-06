#pragma once
#include <cstdint>
#include <string>

namespace BOSS {
class Image;
class ZayWidget;
namespace FileMedia {
// UI-thread-only borrowed view. The pointer remains valid until the next
// file-media mutation or widget disposal. Consumers must not retain it across
// an asynchronous boundary. No source file is read or copied by this call.
struct BorrowedImage {
    const Image* image = nullptr;
    std::uint64_t revision = 0;
};
BorrowedImage BorrowImage(const ZayWidget* widget, const std::string& slot);
} }
