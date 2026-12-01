#include "audio/AudioStream.hpp"
#include "video/VideoStream.hpp"
#include <blackout/ModAPI.hpp>
#include <memory>

namespace
{
    void (*s_Log)(const char*){};
}

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api))
        return false;
    s_Log = api->Log;
    static constexpr blackout::VideoDecoder s_Decoder{
        [](const char* path) -> void*
    {
        try
        {
            auto stream = std::make_unique<decoders::VideoStream>(s_Log);
            return stream->open(path) ? stream.release() : nullptr;
        }
        catch (...)
        {
            return nullptr;
        }
    },
        [](void* stream, blackout::VideoFrame* output)
    {
        try
        {
            return static_cast<decoders::VideoStream*>(stream)->next(*output);
        }
        catch (...)
        {
            return blackout::VideoResult::Error;
        }
    },
        [](void* stream)
    {
        return static_cast<decoders::VideoStream*>(stream)->rewind();
    },
        [](void* stream)
    {
        delete static_cast<decoders::VideoStream*>(stream);
    }
    };
    static constexpr blackout::BufferedVideoDecoder s_Buffered{
        s_Decoder,
        [](const char* path, ID3D12Device* device) -> void*
    {
        try
        {
            auto stream = std::make_unique<decoders::VideoStream>(s_Log);
            return stream->open(path, device) ? stream.release() : nullptr;
        }
        catch (...)
        {
            return nullptr;
        }
    },
        [](void* stream, blackout::VideoFrame* output, const blackout::VideoFrameTarget* target)
    {
        try
        {
            return static_cast<decoders::VideoStream*>(stream)->next(*output, target);
        }
        catch (...)
        {
            return blackout::VideoResult::Error;
        }
    },
        [](void* stream, std::int64_t time)
    {
        return stream && static_cast<decoders::VideoStream*>(stream)->seek(time);
    },
        [](void* stream)
    {
        return stream ? static_cast<decoders::VideoStream*>(stream)->properties() : blackout::VideoProperties{};
    }
    };
    static constexpr blackout::AudioDecoder s_Audio{
        [](const char* path, std::int32_t index, blackout::AudioProperties* properties) -> void*
    {
        try
        {
            auto stream = std::make_unique<decoders::AudioStream>();
            return properties && stream->open(path, index, *properties) ? stream.release() : nullptr;
        }
        catch (...)
        {
            return nullptr;
        }
    },
        [](void* stream, blackout::AudioFrame* frame)
    {
        if (!stream || !frame)
            return blackout::AudioResult::Error;
        try
        {
            return static_cast<decoders::AudioStream*>(stream)->next(*frame);
        }
        catch (...)
        {
            return blackout::AudioResult::Error;
        }
    },
        [](void* stream, std::int64_t time)
    {
        return stream && static_cast<decoders::AudioStream*>(stream)->seek(time);
    },
        [](void* stream)
    {
        delete static_cast<decoders::AudioStream*>(stream);
    }
    };
    return api->publishService(blackout::AudioDecoderService, &s_Audio) &&
           api->publishService(blackout::VideoDecoderService, &s_Decoder) &&
           api->publishService(blackout::BufferedVideoDecoderService, &s_Buffered);
}
