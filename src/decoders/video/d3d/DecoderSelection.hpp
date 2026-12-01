#pragma once
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext.h>
}
struct ID3D12Device;

namespace decoders
{
    class DecoderSelection
    {
    public:
        // Advances through the configurations advertised by the codec. An empty
        // hardware context indicates that all applicable devices were exhausted.
        void configure(AVCodecContext& context, const AVCodec& codec, ID3D12Device* renderer);

    private:
        unsigned m_Attempt{};
    };
}
