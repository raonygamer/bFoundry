#pragma once
#include "../../media/PacketReader.hpp"
#include "../unix/NativeVideoABI.hpp"
extern "C"
{
#include <libavutil/hwcontext.h>
}

namespace decoders
{
    class VAAPIStream
    {
    public:
        ~VAAPIStream();
        bool open(const native::OpenArgs& args);
        native::Result next(native::FrameArgs& args);
        bool seek(std::int64_t milliseconds);

    private:
        PacketReader m_Reader;
        AVCodecContext* m_Codec{};
        AVFrame* m_Hardware{};
        AVFrame* m_Staging{};
        int m_AllocatedWidth{}, m_AllocatedHeight{};
        std::int64_t m_NextTimestamp{};
    };
}
