#pragma once
// Raw RGBA8 APNG/UV primitives. No platform image decoder, color conversion,
// premultiplication, external compression library, or application dependency.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace BOSS { namespace UvApng {
struct Limits {
    std::size_t max_input_bytes = 96u * 1024u * 1024u;
    std::uint32_t max_dimension = 4096;
    std::uint64_t max_frame_pixels = 4u * 1024u * 1024u;
    std::uint32_t max_frames = 256;
    std::size_t cached_frames = 2;
};
struct Frame {
    std::uint32_t width = 0, height = 0;
    std::vector<std::uint8_t> rgba; // Top-left, straight, byte-exact raw channels.
};
struct Info {
    std::uint32_t width = 0, height = 0, frames = 0;
    double duration = 0, last_frame_start = 0;
};
class Decoder {
public:
    explicit Decoder(Limits limits = Limits());
    ~Decoder();
    Decoder(Decoder&&) noexcept;
    Decoder& operator=(Decoder&&) noexcept;
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;
    bool Open(std::vector<std::uint8_t> bytes, std::string& error);
    void Clear();
    const Info& GetInfo() const;
    std::size_t FrameAt(double seconds) const; // Clamp; never wrap/advance a clock.
    std::shared_ptr<const Frame> Decode(std::size_t index, std::string& error);
    std::size_t CachedBytes() const;
    std::size_t InputBytes() const;
    std::uint64_t DecodeCount() const;
private:
    struct State;
    std::unique_ptr<State> state_;
};

enum class Channels { RGBA, BGRA, RGB, BGR };
enum class SourceRegion { Full, SpreadLeft, SpreadRight };
struct TextureView {
    const std::uint8_t* pixels = nullptr;
    std::uint32_t width = 0, height = 0;
    std::size_t stride = 0;
    Channels channels = Channels::RGBA;
    bool bottom_up = false;
    // Spread halves select one leaf of a contained full-width source, without
    // integer cropping or mirroring. Existing aggregate initializers stay Full.
    SourceRegion region = SourceRegion::Full;
};
enum class Sampling { Nearest, Bilinear };
// Each UV-map pixel is selected as an indivisible label+payload. Texture
// sampling happens only after decoding U12/V12 and A100/A200. Other pixels
// are copied as ordinary straight RGBA, including their original alpha.
bool Compose(const Frame& map, const TextureView& a, const TextureView& b,
    Sampling sampling, Frame& display, std::string& error, double source_aspect = 0);
std::uint32_t Crc32(const std::uint8_t* bytes, std::size_t count);
} }
