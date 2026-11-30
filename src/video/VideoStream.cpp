#include "VideoStream.hpp"
#include <algorithm>

namespace decoders {
VideoStream::~VideoStream() {
    sws_freeContext(m_Scaler);
    av_packet_free(&m_Packet);
    av_frame_free(&m_Frame);
    avcodec_free_context(&m_Codec);
    avformat_close_input(&m_Input);
}

bool VideoStream::open(const char* path) {
    if (!path || avformat_open_input(&m_Input, path, nullptr, nullptr) < 0 ||
        avformat_find_stream_info(m_Input, nullptr) < 0) return false;
    const AVCodec* decoder{};
    m_Stream = av_find_best_stream(m_Input, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (m_Stream < 0 || !decoder) return false;
    m_Codec = avcodec_alloc_context3(decoder);
    if (!m_Codec || avcodec_parameters_to_context(m_Codec, m_Input->streams[m_Stream]->codecpar) < 0) return false;
    m_Codec->thread_count = 2;
    if (avcodec_open2(m_Codec, decoder, nullptr) < 0) return false;
    m_Frame = av_frame_alloc();
    m_Packet = av_packet_alloc();
    return m_Frame && m_Packet;
}

bool VideoStream::rewind() {
    auto start = m_Input->streams[m_Stream]->start_time;
    if (av_seek_frame(m_Input, m_Stream, start == AV_NOPTS_VALUE ? 0 : start, AVSEEK_FLAG_BACKWARD) < 0) return false;
    avcodec_flush_buffers(m_Codec);
    av_packet_unref(m_Packet);
    av_frame_unref(m_Frame);
    m_Draining = false;
    m_PreviousPTS = -1;
    return true;
}

bool VideoStream::convert(blackout::VideoFrame& output) {
    const int width = m_Frame->width, height = m_Frame->height;
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192) return false;
    m_Scaler = sws_getCachedContext(m_Scaler, width, height, AVPixelFormat(m_Frame->format),
        width, height, AV_PIX_FMT_BGRA, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!m_Scaler) return false;
    const int matrix = m_Frame->colorspace == AVCOL_SPC_UNSPECIFIED ? SWS_CS_DEFAULT : int(m_Frame->colorspace);
    const auto* coefficients = sws_getCoefficients(matrix);
    sws_setColorspaceDetails(m_Scaler, coefficients, m_Frame->color_range == AVCOL_RANGE_JPEG,
                             coefficients, 1, 0, 1 << 16, 1 << 16);
    const int pitch = width * 4;
    m_Pixels.resize(std::size_t(pitch) * height);
    std::uint8_t* planes[]{m_Pixels.data(), nullptr, nullptr, nullptr};
    int strides[]{pitch, 0, 0, 0};
    if (sws_scale(m_Scaler, m_Frame->data, m_Frame->linesize, 0, height, planes, strides) != height) return false;
    const auto* stream = m_Input->streams[m_Stream];
    auto pts = m_Frame->best_effort_timestamp;
    if (pts != AV_NOPTS_VALUE) {
        pts -= stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
        m_PreviousPTS = std::max<std::int64_t>(0, av_rescale_q(pts, stream->time_base, {1, 1000}));
    } else {
        const auto rate = stream->avg_frame_rate;
        auto step = rate.num > 0 && rate.den > 0 ? av_rescale_q(1, av_inv_q(rate), {1, 1000}) : 33;
        m_PreviousPTS = m_PreviousPTS < 0 ? 0 : m_PreviousPTS + step;
    }
    output = {m_Pixels.data(), std::uint32_t(width), std::uint32_t(height), std::uint32_t(pitch), m_PreviousPTS};
    return true;
}

blackout::VideoResult VideoStream::next(blackout::VideoFrame& output) {
    using enum blackout::VideoResult;
    for (;;) {
        const int result = avcodec_receive_frame(m_Codec, m_Frame);
        if (!result) {
            bool converted = convert(output);
            av_frame_unref(m_Frame);
            return converted ? Frame : Error;
        }
        if (result == AVERROR_EOF) return End;
        if (result != AVERROR(EAGAIN) || m_Draining) return Error;
        int read;
        while ((read = av_read_frame(m_Input, m_Packet)) >= 0 && m_Packet->stream_index != m_Stream)
            av_packet_unref(m_Packet);
        if (read < 0 && read != AVERROR_EOF) return Error;
        m_Draining = read == AVERROR_EOF;
        const int sent = avcodec_send_packet(m_Codec, m_Draining ? nullptr : m_Packet);
        av_packet_unref(m_Packet);
        if (sent < 0) return Error;
    }
}
}
