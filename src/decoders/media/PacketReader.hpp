#pragma once
#include <cstdint>
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

namespace decoders
{
    class PacketReader
    {
    public:
        PacketReader() = default;
        PacketReader(const PacketReader&) = delete;
        PacketReader& operator=(const PacketReader&) = delete;
        ~PacketReader();
        bool open(const char* path, AVMediaType type, int requested = -1);

        AVStream& stream() const
        {
            return *m_Input->streams[m_Index];
        }

        const AVCodec* codec() const
        {
            return m_Codec;
        }

        std::int64_t duration() const;
        bool seek(std::int64_t microseconds, AVCodecContext& codec);
        int receive(AVCodecContext& codec, AVFrame& frame);

    private:
        AVFormatContext* m_Input{};
        const AVCodec* m_Codec{};
        AVPacket* m_Packet{};
        int m_Index{ -1 };
        bool m_Draining{};
    };
}
