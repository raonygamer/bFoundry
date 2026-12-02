#include "VideoStream.hpp"
#include <algorithm>
#include <cstdio>
#include <limits>
extern "C"
{
#include <libavutil/hwcontext_d3d12va.h>
#include <libavutil/pixdesc.h>
}

namespace decoders
{
    VideoStream::~VideoStream()
    {
        sws_freeContext(m_Scaler);
        av_frame_free(&m_Frame);
        av_frame_free(&m_Transfer);
        avcodec_free_context(&m_Codec);
    }

    bool VideoStream::open(const char* path, ID3D12Device* device)
    {
        if (!m_Reader.open(path, AVMEDIA_TYPE_VIDEO))
            return false;
        m_Path = path;
        m_Device = device;
        m_Decoder = m_Reader.codec();
        if (!configureCodec())
            return false;
        m_Frame = av_frame_alloc();
        m_Transfer = av_frame_alloc();
        return m_Frame && m_Transfer;
    }

    bool VideoStream::configureCodec()
    {
        for (;;)
        {
            avcodec_free_context(&m_Codec);
            m_Codec = avcodec_alloc_context3(m_Decoder);
            if (!m_Codec || avcodec_parameters_to_context(m_Codec, m_Reader.stream().codecpar) < 0)
                return false;
            m_Selection.configure(*m_Codec, *m_Decoder, m_Device.Get());
            if (!m_Codec->hw_device_ctx)
                return m_Native.open(m_Path.c_str(), m_Reader.stream().index);
            m_Codec->thread_count = 1;
            m_ReceivedFrame = false;
            if (avcodec_open2(m_Codec, m_Decoder, nullptr) >= 0)
                return true;
        }
    }

    blackout::VideoProperties VideoStream::properties() const
    {
        const auto& stream = m_Reader.stream();
        return { m_Reader.duration(), unsigned(m_Codec->width), unsigned(m_Codec->height),
                 stream.avg_frame_rate.num, stream.avg_frame_rate.den, stream.index };
    }

    bool VideoStream::seek(std::int64_t milliseconds)
    {
        if (m_Failed || milliseconds < 0 || milliseconds > std::numeric_limits<std::int64_t>::max() / 1000 ||
            !(m_Native.active() ? m_Native.seek(milliseconds) : m_Reader.seek(milliseconds * 1000, *m_Codec)))
            return false;
        av_frame_unref(m_Frame);
        av_frame_unref(m_Transfer);
        m_SeekMinimum = milliseconds;
        m_PreviousPTS = -1;
        return true;
    }

    void VideoStream::updateTimestamp()
    {
        const auto* stream = &m_Reader.stream();
        auto pts = m_Frame->best_effort_timestamp;
        if (pts != AV_NOPTS_VALUE)
        {
            pts -= stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
            m_PreviousPTS = std::max<std::int64_t>(0, av_rescale_q(pts, stream->time_base, { 1, 1000 }));
        }
        else
        {
            const auto rate = stream->avg_frame_rate;
            auto step = rate.num > 0 && rate.den > 0 ? av_rescale_q(1, av_inv_q(rate), { 1, 1000 }) : 33;
            m_PreviousPTS = m_PreviousPTS < 0 ? 0 : m_PreviousPTS + step;
        }
    }

    blackout::VideoResult VideoStream::convert(blackout::VideoFrame& output, const blackout::VideoFrameTarget* target, bool& transferFailed)
    {
        using enum blackout::VideoResult;
        auto mode = [&](const char* name)
        {
            if (m_Mode != name && m_Log)
                m_Log(name);
            m_Mode = name;
        };
        const bool surface = target && target->supportsSurface();
        if (surface && m_PresentationDevice.Get() != target->Device)
        {
            m_Converter.reset();
            m_PresentationDevice = target->Device;
            m_TryDirect = m_TrySharing = true;
        }
        AVFrame* source = m_Frame;
        auto tryConvert = [&](bool& available, const char* description)
        {
            if (!available || !surface)
                return false;
            try
            {
                if (!m_Converter)
                {
                    m_Converter = std::make_unique<D3D12VideoConverter>(target->Device);
                    m_Converter->initialize();
                }
                m_Converter->convert(*source, *target);
                output = { nullptr, std::uint32_t(source->width), std::uint32_t(source->height), 0, m_PreviousPTS };
                mode(description);
                return true;
            }
            catch (const std::exception& error)
            {
                if (m_Log)
                    m_Log(error.what());
                available = false;
                m_Converter.reset();
                return false;
            }
        };
        if (source->format == AV_PIX_FMT_D3D12 && target && target->Device == m_Device.Get() &&
            tryConvert(m_TryDirect, "Video: D3D12 hardware decode and GPU color conversion"))
            return Frame;
        bool staged = source->hw_frames_ctx != nullptr;
        if (staged)
        {
            auto* frames = reinterpret_cast<const AVHWFramesContext*>(source->hw_frames_ctx->data);
            if (m_TransferWidth != frames->width || m_TransferHeight != frames->height ||
                m_Transfer->format != frames->sw_format)
                av_frame_unref(m_Transfer);
            if (m_Transfer->buf[0])
            {
                m_Transfer->width = frames->width;
                m_Transfer->height = frames->height;
            }
            if (av_hwframe_transfer_data(m_Transfer, source, 0) < 0)
            {
                transferFailed = true;
                return Error;
            }
            m_TransferWidth = frames->width;
            m_TransferHeight = frames->height;
            m_Transfer->width = source->width;
            m_Transfer->height = source->height;
            m_Transfer->colorspace = source->colorspace;
            m_Transfer->color_range = source->color_range;
            source = m_Transfer;
        }
        if ((source->format == AV_PIX_FMT_YUV420P || source->format == AV_PIX_FMT_YUVJ420P ||
             source->format == AV_PIX_FMT_NV12) &&
            tryConvert(m_TrySharing, staged ? "Video: hardware decode, system-memory staging and D3D12 color conversion" : "Video: native VA-API hardware decode, one YUV upload and D3D12 color conversion"))
            return Frame;
        if (target && !target->Reserve)
            return Error;
        mode(staged ? "Video: hardware decode with system-memory presentation" : "Video: native VA-API hardware decode with system-memory presentation");
        const int width = m_Frame->width, height = m_Frame->height;
        if (width <= 0 || height <= 0 || width > 8192 || height > 8192)
            return Error;
        m_Scaler = sws_getCachedContext(m_Scaler, width, height, AVPixelFormat(source->format), width, height, AV_PIX_FMT_BGRA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!m_Scaler)
            return Error;
        const int matrix = m_Frame->colorspace == AVCOL_SPC_UNSPECIFIED ? SWS_CS_DEFAULT : int(m_Frame->colorspace);
        const auto* coefficients = sws_getCoefficients(matrix);
        sws_setColorspaceDetails(m_Scaler, coefficients, m_Frame->color_range == AVCOL_RANGE_JPEG, coefficients, 1, 0, 1 << 16, 1 << 16);
        const int pitch = width * 4;
        const auto bytes = std::size_t(pitch) * height;
        if (!target)
            m_Pixels.resize(bytes);
        auto* pixels = target ? target->reserve(bytes) : m_Pixels.data();
        if (!pixels)
            return Error;
        std::uint8_t* planes[]{ pixels, nullptr, nullptr, nullptr };
        int strides[]{ pitch, 0, 0, 0 };
        if (sws_scale(m_Scaler, source->data, source->linesize, 0, height, planes, strides) != height)
            return Error;
        output = { pixels, std::uint32_t(width), std::uint32_t(height), std::uint32_t(pitch), m_PreviousPTS };
        return Frame;
    }

    blackout::VideoResult VideoStream::next(blackout::VideoFrame& output, const blackout::VideoFrameTarget* target)
    {
        if (m_Failed)
            return blackout::VideoResult::Error;
        for (;;)
        {
            const auto resume = std::max(m_SeekMinimum, m_PreviousPTS < 0 ? 0 : m_PreviousPTS + 1);
            av_frame_unref(m_Frame);
            const auto received = receive(target ? target->MinimumMilliseconds : 0);
            if (received == blackout::VideoResult::Frame)
            {
                if (m_PreviousPTS < m_SeekMinimum)
                    continue;
                if (target && m_PreviousPTS < target->MinimumMilliseconds)
                {
                    av_frame_unref(m_Frame);
                    return blackout::VideoResult::Skipped;
                }
                bool transferFailed{};
                const auto result = convert(output, target, transferFailed);
                av_frame_unref(m_Frame);
                if (!transferFailed || !m_Codec->hw_device_ctx)
                    return result;
            }
            else if (!m_Codec->hw_device_ctx || received == blackout::VideoResult::Skipped || (received == blackout::VideoResult::End && m_ReceivedFrame))
                return received;
            if (m_Log)
            {
                auto* device = reinterpret_cast<const AVHWDeviceContext*>(m_Codec->hw_device_ctx->data);
                char message[128];
                std::snprintf(message, sizeof(message), "Video: %s could not deliver a usable frame, trying next decoder", av_hwdevice_get_type_name(device->type));
                m_Log(message);
            }
            if (!configureCodec() || !seek(resume))
            {
                m_Failed = true;
                if (m_Log)
                    m_Log("Video: hardware decoding unavailable");
                return blackout::VideoResult::Error;
            }
        }
    }

    blackout::VideoResult VideoStream::receive(std::int64_t minimum)
    {
        using enum blackout::VideoResult;
        for (;;)
        {
            if (m_Native.active())
            {
                native::FrameArgs args{};
                args.Minimum = std::max(m_SeekMinimum, minimum);
                auto status = m_Native.next(args);
                if (status == native::Result::End)
                    return End;
                if (status == native::Result::Error)
                    return Error;
                m_PreviousPTS = args.Timestamp;
                if (status == native::Result::Skipped)
                {
                    if (args.Timestamp < m_SeekMinimum)
                        continue;
                    return Skipped;
                }
                m_Frame->width = args.Width;
                m_Frame->height = args.Height;
                m_Frame->format = args.Format == native::PixelFormat::NV12 ? AV_PIX_FMT_NV12 : AV_PIX_FMT_P010LE;
                m_Frame->color_range = args.FullRange ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
                m_Frame->colorspace = args.ColorMatrix == native::Matrix::BT709 ? AVCOL_SPC_BT709 : args.ColorMatrix == native::Matrix::BT2020 ? AVCOL_SPC_BT2020_NCL
                                                                                                                                               : AVCOL_SPC_UNSPECIFIED;
                for (int i = 0; i < 2; ++i)
                {
                    m_Frame->data[i] = const_cast<std::uint8_t*>(args.Planes[i]);
                    m_Frame->linesize[i] = args.Pitch[i];
                }
                return Frame;
            }
            const int result = m_Reader.receive(*m_Codec, *m_Frame);
            if (result == AVERROR_EOF)
                return End;
            if (result < 0)
                return Error;
            if (!m_Frame->hw_frames_ctx)
            {
                av_frame_unref(m_Frame);
                return Error;
            }
            m_ReceivedFrame = true;
            updateTimestamp();
            return Frame;
        }
    }
}
