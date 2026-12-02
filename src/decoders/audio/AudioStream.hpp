#pragma once
#include "../media/PacketReader.hpp"
#include <blackout/AudioDecoder.hpp>
#include <vector>
extern "C"
{
#include <libswresample/swresample.h>
}

namespace decoders
{
    class AudioStream
    {
    public:
        ~AudioStream();
        bool open(const char* path, int index, blackout::AudioProperties& properties);
        bool seek(std::int64_t microseconds);
        blackout::AudioResult next(blackout::AudioFrame& output);

    private:
        bool configure();
        PacketReader m_Reader;
        AVCodecContext* m_Codec{};
        AVFrame* m_Frame{};
        SwrContext* m_Converter{};
        AVChannelLayout m_Layout{};
        AVSampleFormat m_Format{ AV_SAMPLE_FMT_NONE };
        int m_Rate{};
        std::int64_t m_Minimum{}, m_NextSample{};
        std::vector<float> m_PCM;
    };
}
