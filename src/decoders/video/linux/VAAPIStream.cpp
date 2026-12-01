#include "VAAPIStream.hpp"
#include <limits>

namespace decoders
{
    VAAPIStream::~VAAPIStream()
    {
        av_frame_free(&m_Staging);
        av_frame_free(&m_Hardware);
        avcodec_free_context(&m_Codec);
    }

    bool VAAPIStream::open(const native::OpenArgs& args)
    {
        if (!m_Reader.open(args.Path, AVMEDIA_TYPE_VIDEO, args.StreamIndex))
            return false;
        auto* decoder = m_Reader.codec();
        bool supported = false;
        for (int i = 0; auto* config = avcodec_get_hw_config(decoder, i); ++i)
        {
            if (config->device_type == AV_HWDEVICE_TYPE_VAAPI &&
                (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX))
            {
                supported = true;
                break;
            }
        }
        if (!supported)
            return false;
        m_Codec = avcodec_alloc_context3(decoder);
        if (!m_Codec || avcodec_parameters_to_context(m_Codec, m_Reader.stream().codecpar) < 0 ||
            av_hwdevice_ctx_create(&m_Codec->hw_device_ctx, AV_HWDEVICE_TYPE_VAAPI, nullptr, nullptr, 0) < 0)
            return false;
        m_Codec->thread_count = 1;
        m_Codec->get_format = [](AVCodecContext*, const AVPixelFormat* formats)
        {
            for (auto f = formats; *f != AV_PIX_FMT_NONE; ++f)
                if (*f == AV_PIX_FMT_VAAPI)
                    return *f;
            return AV_PIX_FMT_NONE;
        };
        m_Hardware = av_frame_alloc();
        m_Staging = av_frame_alloc();
        return m_Hardware && m_Staging && avcodec_open2(m_Codec, decoder, nullptr) >= 0;
    }

    bool VAAPIStream::seek(std::int64_t time)
    {
        if (time < 0 || time > std::numeric_limits<std::int64_t>::max() / 1000 || !m_Reader.seek(time * 1000, *m_Codec))
            return false;
        av_frame_unref(m_Hardware);
        m_NextTimestamp = time;
        return true;
    }

    native::Result VAAPIStream::next(native::FrameArgs& args)
    {
        using enum native::Result;
        const int result = m_Reader.receive(*m_Codec, *m_Hardware);
        if (result == AVERROR_EOF)
            return End;
        if (result < 0 || m_Hardware->format != AV_PIX_FMT_VAAPI || !m_Hardware->hw_frames_ctx)
            return Error;
        const auto& stream = m_Reader.stream();
        const auto pts = m_Hardware->best_effort_timestamp;
        args.Timestamp = pts == AV_NOPTS_VALUE ? m_NextTimestamp : av_rescale_q(pts - (stream.start_time == AV_NOPTS_VALUE ? 0 : stream.start_time), stream.time_base, { 1, 1000 });
        auto rate = stream.avg_frame_rate;
        m_NextTimestamp = args.Timestamp + (rate.num > 0 && rate.den > 0 ? av_rescale_q(1, av_inv_q(rate), { 1, 1000 }) : 33);
        if (args.Timestamp < args.Minimum)
            return Skipped;

        const auto* frames = reinterpret_cast<const AVHWFramesContext*>(m_Hardware->hw_frames_ctx->data);
        if (frames->sw_format == AV_PIX_FMT_NV12)
            args.Format = native::PixelFormat::NV12;
        else if (frames->sw_format == AV_PIX_FMT_P010LE)
            args.Format = native::PixelFormat::P010;
        else
            return Error;
        if (!m_Staging->buf[0] || m_AllocatedWidth != frames->width || m_AllocatedHeight != frames->height ||
            m_Staging->format != frames->sw_format)
        {
            av_frame_unref(m_Staging);
            m_Staging->format = frames->sw_format;
            m_Staging->width = m_AllocatedWidth = frames->width;
            m_Staging->height = m_AllocatedHeight = frames->height;
            if (av_frame_get_buffer(m_Staging, 0) < 0)
                return Error;
        }
        if (av_hwframe_transfer_data(m_Staging, m_Hardware, 0) < 0)
            return Error;
        args.Width = m_Hardware->width;
        args.Height = m_Hardware->height;
        args.FullRange = m_Hardware->color_range == AVCOL_RANGE_JPEG;
        args.ColorMatrix = m_Hardware->colorspace == AVCOL_SPC_BT709 ? native::Matrix::BT709 : m_Hardware->colorspace == AVCOL_SPC_BT2020_NCL ? native::Matrix::BT2020
                                                                                                                                              : native::Matrix::Default;
        for (int i = 0; i < 2; ++i)
        {
            args.Planes[i] = m_Staging->data[i];
            args.Pitch[i] = m_Staging->linesize[i];
        }
        return Frame;
    }
}
