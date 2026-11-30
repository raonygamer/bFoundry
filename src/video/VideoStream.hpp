#pragma once
#include <blackout/VideoDecoder.hpp>
#include <vector>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

namespace decoders {
class VideoStream {
public:
    VideoStream() = default;
    VideoStream(const VideoStream&) = delete;
    VideoStream& operator=(const VideoStream&) = delete;
    ~VideoStream();
    bool open(const char* path);
    bool rewind();
    blackout::VideoResult next(blackout::VideoFrame& output);
private:
    bool convert(blackout::VideoFrame& output);
    AVFormatContext* m_Input{};
    AVCodecContext* m_Codec{};
    AVFrame* m_Frame{};
    AVPacket* m_Packet{};
    SwsContext* m_Scaler{};
    std::vector<std::uint8_t> m_Pixels;
    int m_Stream = -1;
    bool m_Draining{};
    std::int64_t m_PreviousPTS = -1;
};
}
