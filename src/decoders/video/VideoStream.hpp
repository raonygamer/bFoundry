#pragma once
#include "../media/PacketReader.hpp"
#include "d3d/D3D12VideoConverter.hpp"
#include "d3d/DecoderSelection.hpp"
#include "unix/WineVideo.hpp"
#include <blackout/VideoDecoder.hpp>
#include <memory>
#include <string>
#include <vector>
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

namespace decoders
{
    class VideoStream
    {
    public:
        explicit VideoStream(void (*log)(const char*) = nullptr) :
            m_Log(log)
        {
        }

        VideoStream(const VideoStream&) = delete;
        VideoStream& operator=(const VideoStream&) = delete;
        ~VideoStream();
        bool open(const char* path, ID3D12Device* device = nullptr);

        bool rewind()
        {
            return seek(0);
        }

        bool seek(std::int64_t milliseconds);
        blackout::VideoProperties properties() const;
        blackout::VideoResult next(blackout::VideoFrame& output, const blackout::VideoFrameTarget* target = nullptr);

    private:
        blackout::VideoResult convert(blackout::VideoFrame& output, const blackout::VideoFrameTarget* target, bool native = false);
        bool configureCodec();
        void updateTimestamp();
        DecoderSelection m_Selection;
        WineVideo m_Native;
        std::string m_Path;
        bool m_ReceivedFrame{}, m_Failed{};
        bool m_TryDirect{ true };
        blackout::VideoResult decode(blackout::VideoFrame& output, const blackout::VideoFrameTarget* target);
        void (*m_Log)(const char*);
        Microsoft::WRL::ComPtr<ID3D12Device> m_Device;
        std::unique_ptr<D3D12VideoConverter> m_Converter;
        AVFrame* m_Transfer{};
        int m_TransferWidth{}, m_TransferHeight{};
        const AVCodec* m_Decoder{};
        bool m_TrySharing{ true };
        const char* m_Mode{};
        PacketReader m_Reader;
        AVCodecContext* m_Codec{};
        AVFrame* m_Frame{};

        SwsContext* m_Scaler{};
        std::vector<std::uint8_t> m_Pixels;
        std::int64_t m_SeekMinimum{};
        std::int64_t m_PreviousPTS = -1;
    };
}
