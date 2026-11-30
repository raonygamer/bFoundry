#pragma once
#include <cstdint>

namespace blackout {
enum class VideoResult : std::uint32_t { Frame, End, Error };
struct VideoFrame {
    const std::uint8_t* BGRA;
    std::uint32_t Width, Height, Pitch;
    std::int64_t Milliseconds;
};
// The decoded frame is valid until the next operation on this stream.
struct VideoDecoder {
    void* (*Open)(const char*);
    VideoResult (*Next)(void*, VideoFrame*);
    bool (*Rewind)(void*);
    void (*Close)(void*);
    void* open(const char* path) const { return Open(path); }
    VideoResult next(void* stream, VideoFrame& frame) const { return Next(stream, &frame); }
    bool rewind(void* stream) const { return Rewind(stream); }
    void close(void* stream) const { Close(stream); }
};
inline constexpr char VideoDecoderService[] = "blackout-decoders.video.1";
}
