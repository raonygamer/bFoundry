#include "PacketReader.hpp"
#include <limits>

namespace decoders
{
    PacketReader::~PacketReader()
    {
        av_packet_free(&m_Packet);
        avformat_close_input(&m_Input);
    }

    bool PacketReader::open(const char* path, AVMediaType type, int requested)
    {
        if (!path || requested < -1 || avformat_open_input(&m_Input, path, nullptr, nullptr) < 0 ||
            avformat_find_stream_info(m_Input, nullptr) < 0)
            return false;
        if (requested >= 0 && (unsigned(requested) >= m_Input->nb_streams ||
                               m_Input->streams[requested]->codecpar->codec_type != type))
            return false;
        m_Index = av_find_best_stream(m_Input, type, requested, -1, &m_Codec, 0);
        if (m_Index < 0)
            return false;
        m_Packet = av_packet_alloc();
        return m_Packet != nullptr;
    }

    std::int64_t PacketReader::duration() const
    {
        if (stream().duration != AV_NOPTS_VALUE)
            return av_rescale_q(stream().duration, stream().time_base, { 1, AV_TIME_BASE });
        return m_Input->duration == AV_NOPTS_VALUE ? -1 : m_Input->duration;
    }

    bool PacketReader::seek(std::int64_t microseconds, AVCodecContext& codec)
    {
        if (microseconds < 0)
            return false;
        const auto start = stream().start_time == AV_NOPTS_VALUE ? 0 : stream().start_time;
        const auto relative = av_rescale_q(microseconds, { 1, AV_TIME_BASE }, stream().time_base);
        if (relative < 0 || (start > 0 && relative > std::numeric_limits<std::int64_t>::max() - start))
            return false;
        if (av_seek_frame(m_Input, m_Index, relative + start, AVSEEK_FLAG_BACKWARD) < 0)
            return false;
        av_packet_unref(m_Packet);
        avcodec_flush_buffers(&codec);
        m_Draining = false;
        return true;
    }

    int PacketReader::receive(AVCodecContext& codec, AVFrame& frame)
    {
        for (;;)
        {
            int result = avcodec_receive_frame(&codec, &frame);
            if (result != AVERROR(EAGAIN))
                return result;
            if (m_Draining)
                return AVERROR_INVALIDDATA;
            while ((result = av_read_frame(m_Input, m_Packet)) >= 0 && m_Packet->stream_index != m_Index)
                av_packet_unref(m_Packet);
            if (result < 0 && result != AVERROR_EOF)
                return result;
            m_Draining = result == AVERROR_EOF;
            result = avcodec_send_packet(&codec, m_Draining ? nullptr : m_Packet);
            av_packet_unref(m_Packet);
            if (result < 0)
                return result;
        }
    }
}
