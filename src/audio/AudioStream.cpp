#include "AudioStream.hpp"
#include <algorithm>

namespace decoders
{
    AudioStream::~AudioStream()
    {
        swr_free(&m_Converter);
        av_channel_layout_uninit(&m_Layout);
        av_frame_free(&m_Frame);
        avcodec_free_context(&m_Codec);
    }

    bool AudioStream::open(const char* path, int index, blackout::AudioProperties& properties)
    {
        if (!m_Reader.open(path, AVMEDIA_TYPE_AUDIO, index))
            return false;
        m_Codec = avcodec_alloc_context3(m_Reader.codec());
        auto& stream = m_Reader.stream();
        if (!m_Codec || avcodec_parameters_to_context(m_Codec, stream.codecpar) < 0)
            return false;
        m_Codec->pkt_timebase = stream.time_base;
        if (avcodec_open2(m_Codec, m_Reader.codec(), nullptr) < 0)
            return false;
        m_Frame = av_frame_alloc();
        properties = { m_Reader.duration(), unsigned(m_Codec->sample_rate), unsigned(m_Codec->ch_layout.nb_channels), stream.index };
        return m_Frame != nullptr;
    }

    bool AudioStream::seek(std::int64_t microseconds)
    {
        if (!m_Reader.seek(microseconds, *m_Codec))
            return false;
        swr_free(&m_Converter);
        av_frame_unref(m_Frame);
        m_Minimum = microseconds;
        m_NextSample = av_rescale(microseconds, m_Codec->sample_rate, AV_TIME_BASE);
        return true;
    }

    bool AudioStream::configure()
    {
        auto format = AVSampleFormat(m_Frame->format);
        if (m_Converter && m_Format == format && m_Rate == m_Frame->sample_rate &&
            av_channel_layout_compare(&m_Layout, &m_Frame->ch_layout) == 0)
            return true;
        swr_free(&m_Converter);
        av_channel_layout_uninit(&m_Layout);
        if (av_channel_layout_copy(&m_Layout, &m_Frame->ch_layout) < 0)
            return false;
        m_Rate = m_Frame->sample_rate;
        m_Format = format;
        if (swr_alloc_set_opts2(&m_Converter, &m_Layout, AV_SAMPLE_FMT_FLT, m_Rate, &m_Layout, m_Format, m_Rate, 0, nullptr) < 0)
            return false;
        return swr_init(m_Converter) >= 0;
    }

    blackout::AudioResult AudioStream::next(blackout::AudioFrame& output)
    {
        using enum blackout::AudioResult;
        for (;;)
        {
            auto result = m_Reader.receive(*m_Codec, *m_Frame);
            if (result == AVERROR_EOF)
                return End;
            if (result < 0)
                return Error;
            const auto& layout = m_Frame->ch_layout;
            const int channels = layout.nb_channels, rate = m_Frame->sample_rate, count = m_Frame->nb_samples;
            if (rate <= 0 || channels <= 0 || channels > 64 || count <= 0 || std::int64_t(count) * channels > 16777216)
                return Error;
            const auto& stream = m_Reader.stream();
            const auto pts = m_Frame->best_effort_timestamp;
            auto start = m_NextSample;
            if (pts != AV_NOPTS_VALUE)
                start = av_rescale_q(pts - (stream.start_time == AV_NOPTS_VALUE ? 0 : stream.start_time), stream.time_base, { 1, rate });
            m_NextSample = start + count;
            auto minimum = av_rescale_rnd(m_Minimum, rate, AV_TIME_BASE, AV_ROUND_UP);
            if (m_NextSample <= minimum)
                continue;
            const auto trim = unsigned(std::max<std::int64_t>(0, minimum - start));
            const float* samples;
            if (m_Frame->format == AV_SAMPLE_FMT_FLT)
            {
                samples = reinterpret_cast<const float*>(m_Frame->data[0]);
            }
            else
            {
                if (!configure())
                    return Error;
                m_PCM.resize(std::size_t(count) * channels);
                auto* buffer = reinterpret_cast<std::uint8_t*>(m_PCM.data());
                if (swr_convert(m_Converter, &buffer, count, const_cast<const std::uint8_t**>(m_Frame->extended_data), count) != count)
                    return Error;
                samples = m_PCM.data();
            }
            output = { samples + std::size_t(trim) * channels, unsigned(count) - trim, unsigned(rate), unsigned(channels),
                       layout.order == AV_CHANNEL_ORDER_NATIVE ? layout.u.mask : 0,
                       av_rescale(start + trim, AV_TIME_BASE, rate) };
            return Frame;
        }
    }
}
