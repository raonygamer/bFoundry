#include "DecoderSelection.hpp"
extern "C"
{
#include <libavutil/hwcontext_d3d12va.h>
}
#include <array>

namespace decoders
{
    namespace
    {
        const AVCodecHWConfig* findConfiguration(const AVCodec& codec, AVHWDeviceType type)
        {
            for (int index = 0; auto* config = avcodec_get_hw_config(&codec, index); ++index)
                if (config->device_type == type && (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX))
                    return config;
            return nullptr;
        }

        AVBufferRef* openDevice(AVHWDeviceType type, ID3D12Device* renderer)
        {
            AVBufferRef* device{};
            if (type == AV_HWDEVICE_TYPE_D3D12VA && renderer)
            {
                device = av_hwdevice_ctx_alloc(type);
                if (!device)
                    return nullptr;
                auto* context = reinterpret_cast<AVHWDeviceContext*>(device->data);
                auto* native = static_cast<AVD3D12VADeviceContext*>(context->hwctx);
                native->device = renderer;
                renderer->AddRef();
                context->free = [](AVHWDeviceContext* owned)
                {
                    static_cast<AVD3D12VADeviceContext*>(owned->hwctx)->device->Release();
                };
                if (av_hwdevice_ctx_init(device) < 0)
                    av_buffer_unref(&device);
            }
            else if (av_hwdevice_ctx_create(&device, type, nullptr, nullptr, 0) < 0)
            {
                return nullptr;
            }
            return device;
        }
    }

    void DecoderSelection::configure(AVCodecContext& context, const AVCodec& codec, ID3D12Device* renderer)
    {
        constexpr std::array order{ AV_HWDEVICE_TYPE_D3D12VA, AV_HWDEVICE_TYPE_D3D11VA, AV_HWDEVICE_TYPE_DXVA2 };
        while (m_Attempt < order.size())
        {
            const auto type = order[m_Attempt++];
            auto* config = findConfiguration(codec, type);
            if (!config)
                continue;
            context.hw_device_ctx = openDevice(type, renderer);
            if (!context.hw_device_ctx)
                continue;
            context.opaque = const_cast<AVCodecHWConfig*>(config);
            context.get_format = [](AVCodecContext* codecContext, const AVPixelFormat* formats)
            {
                auto selected = static_cast<const AVCodecHWConfig*>(codecContext->opaque)->pix_fmt;
                for (auto p = formats; *p != AV_PIX_FMT_NONE; ++p)
                    if (*p == selected)
                        return selected;
                return AV_PIX_FMT_NONE;
            };
            return;
        }
    }
}
