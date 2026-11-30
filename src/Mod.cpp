#include "video/VideoStream.hpp"
#include <blackout/ModAPI.hpp>
#include <memory>

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api)) return false;
    static constexpr blackout::VideoDecoder s_Decoder{
        [](const char* path) -> void* {
            try {
                auto stream = std::make_unique<decoders::VideoStream>();
                return stream->open(path) ? stream.release() : nullptr;
            } catch (...) { return nullptr; }
        },
        [](void* stream, blackout::VideoFrame* output) {
            try { return static_cast<decoders::VideoStream*>(stream)->next(*output); }
            catch (...) { return blackout::VideoResult::Error; }
        },
        [](void* stream) { return static_cast<decoders::VideoStream*>(stream)->rewind(); },
        [](void* stream) { delete static_cast<decoders::VideoStream*>(stream); }
    };
    return api->publishService(blackout::VideoDecoderService, &s_Decoder);
}
