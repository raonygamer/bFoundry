#pragma once
#include <cstdint>

namespace blackout
{
    enum class AudioResult : std::uint32_t
    {
        Frame,
        End,
        Error
    };

    struct AudioProperties
    {
        std::int64_t DurationMicroseconds; // -1 when the source has no known duration
        std::uint32_t SampleRate, Channels;
        std::int32_t StreamIndex;
    };

    // Interleaved float PCM in source channel order. Valid until the next stream operation.
    // ChannelMask uses WAVEFORMATEXTENSIBLE speaker bits, or zero for unspecified/custom order.
    struct AudioFrame
    {
        const float* Samples;
        std::uint32_t SampleFrames, SampleRate, Channels;
        std::uint64_t ChannelMask;
        std::int64_t Microseconds;
    };

    struct AudioDecoder
    {
        void* (*Open)(const char* path, std::int32_t streamIndex, AudioProperties*);
        AudioResult (*Next)(void*, AudioFrame*);
        bool (*Seek)(void*, std::int64_t microseconds);
        void (*Close)(void*);

        void* open(const char* path, AudioProperties& properties, std::int32_t streamIndex = -1) const
        {
            return Open(path, streamIndex, &properties);
        }

        AudioResult next(void* stream, AudioFrame& frame) const
        {
            return Next(stream, &frame);
        }

        bool seek(void* stream, std::int64_t microseconds) const
        {
            return Seek(stream, microseconds);
        }

        void close(void* stream) const
        {
            Close(stream);
        }
    };

    inline constexpr char AudioDecoderService[] = "blackout-decoders.audio.1";
}
