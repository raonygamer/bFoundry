#include "D3D12VideoConverter.hpp"
extern "C"
{
#include <libavutil/frame.h>
#include <libavutil/hwcontext_d3d12va.h>
}
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

namespace decoders
{
    namespace
    {
        struct Parameters
        {
            UINT Width, Height, YPitch{}, CPitch{};
            UINT UOffset{}, VOffset{}, ChromaStep{}, Slice{};
            float YBias, YScale, CBias, CScale, Red, Blue;
        };

        static_assert(sizeof(Parameters) == 14 * sizeof(UINT));

        void transition(ID3D12GraphicsCommandList* list, ID3D12Resource* resource, UINT subresource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
        {
            D3D12_RESOURCE_BARRIER barrier{};
            barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barrier.Transition = { resource, subresource, before, after };
            list->ResourceBarrier(1, &barrier);
        }

        void copyPlane(BYTE* destination, UINT pitch, const BYTE* source, int stride, UINT width, UINT height)
        {
            if (!source || std::abs(static_cast<long long>(stride)) < width)
                throw std::runtime_error("Invalid decoded video plane");
            if (stride == static_cast<int>(width) && pitch == width)
            {
                std::memcpy(destination, source, std::size_t(width) * height);
                return;
            }
            for (UINT row = 0; row < height; ++row)
                std::memcpy(destination + std::size_t(row) * pitch, source + std::ptrdiff_t(row) * stride, width);
        }
    }

    void D3D12VideoConverter::check(HRESULT result, const char* operation)
    {
        if (FAILED(result))
            throw std::runtime_error(std::string(operation) + " HRESULT " + std::to_string(result));
    }

    D3D12VideoConverter::~D3D12VideoConverter()
    {
        if (m_Mapped)
            m_Upload->Unmap(0, nullptr);
        if (m_Event)
            CloseHandle(m_Event);
    }

    void D3D12VideoConverter::reserveUpload(std::uint64_t bytes)
    {
        if (m_Upload && m_Upload->GetDesc().Width >= bytes)
            return;
        if (m_Mapped)
            m_Upload->Unmap(0, nullptr);
        m_Mapped = nullptr;
        m_Upload.Reset();
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = bytes;
        desc.Height = desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_UPLOAD;
        heap.CreationNodeMask = heap.VisibleNodeMask = 1;
        check(m_Device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&m_Upload)), "Allocate video upload");
        D3D12_RANGE reads{};
        check(m_Upload->Map(0, &reads, reinterpret_cast<void**>(&m_Mapped)), "Map video upload");
    }

    D3D12VideoConverter::Output& D3D12VideoConverter::output(const blackout::VideoFrameTarget& target, unsigned width, unsigned height)
    {
        auto* current = static_cast<Output*>(*target.GPUStorage);
        if (current && current->Ready.Get() == m_Fence.Get() && current->Texture->GetDesc().Width == width &&
            current->Texture->GetDesc().Height == height)
            return *current;
        auto next = std::make_unique<Output>();
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = width;
        desc.Height = height;
        desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_DEFAULT;
        heap.CreationNodeMask = heap.VisibleNodeMask = 1;
        check(m_Device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&next->Texture)), "Allocate converted video texture");
        next->Ready = m_Fence;
        delete current;
        *target.DestroyStorage = [](void* storage)
        {
            delete static_cast<Output*>(storage);
        };
        *target.GPUStorage = next.release();
        return *static_cast<Output*>(*target.GPUStorage);
    }

    void D3D12VideoConverter::convert(const AVFrame& frame, const blackout::VideoFrameTarget& target)
    {
        if (frame.width <= 0 || frame.height <= 0 || frame.width > 8192 || frame.height > 8192)
            throw std::runtime_error("Unsupported video dimensions");
        const bool hardware = frame.format == AV_PIX_FMT_D3D12;
        auto* state = pipeline(hardware);
        auto& destination = output(target, frame.width, frame.height);
        auto descriptor = m_Heap->GetCPUDescriptorHandleForHeapStart();
        Parameters params{ UINT(frame.width), UINT(frame.height) };
        auto* source = hardware ? reinterpret_cast<const AVD3D12VAFrame*>(frame.data[0]) : nullptr;
        UINT slice{}, planeStride{};
        bool tenBit{};
        if (hardware)
        {
            if (!source || !source->texture || !source->sync_ctx.fence)
                throw std::runtime_error("Missing decoder surface");
            const auto shape = source->texture->GetDesc();
            tenBit = shape.Format == DXGI_FORMAT_P010;
            if ((!tenBit && shape.Format != DXGI_FORMAT_NV12) || (shape.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE))
                throw std::runtime_error("Decoder surface requires system-memory staging");
            slice = source->subresource_index;
            if (slice >= shape.DepthOrArraySize || shape.MipLevels != 1)
                throw std::runtime_error("Invalid decoder slice");
            planeStride = shape.DepthOrArraySize;
            for (UINT plane = 0; plane < 2; ++plane)
            {
                D3D12_SHADER_RESOURCE_VIEW_DESC view{};
                view.Format = tenBit ? (plane ? DXGI_FORMAT_R16G16_UNORM : DXGI_FORMAT_R16_UNORM)
                                     : (plane ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM);
                view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
                view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
                view.Texture2DArray.FirstArraySlice = slice;
                view.Texture2DArray.ArraySize = view.Texture2DArray.MipLevels = 1;
                view.Texture2DArray.PlaneSlice = plane;
                m_Device->CreateShaderResourceView(source->texture, &view, descriptor);
                descriptor.ptr += m_Stride;
            }
            check(m_Queue->Wait(source->sync_ctx.fence, source->sync_ctx.fence_value), "Wait for video decoder");
        }
        else
        {
            const UINT cw = (params.Width + 1) / 2, ch = (params.Height + 1) / 2;
            const bool packed = frame.format == AV_PIX_FMT_NV12;
            params.ChromaStep = packed ? 2 : 1;
            params.YPitch = (params.Width + 3) & ~3u;
            params.CPitch = (cw * params.ChromaStep + 3) & ~3u;
            params.UOffset = params.YPitch * params.Height;
            params.VOffset = params.UOffset + (packed ? 1 : params.CPitch * ch);
            const UINT bytes = params.UOffset + params.CPitch * ch * (packed ? 1 : 2);
            reserveUpload(bytes);
            copyPlane(m_Mapped, params.YPitch, frame.data[0], frame.linesize[0], params.Width, params.Height);
            copyPlane(m_Mapped + params.UOffset, params.CPitch, frame.data[1], frame.linesize[1], cw * params.ChromaStep, ch);
            if (!packed)
                copyPlane(m_Mapped + params.VOffset, params.CPitch, frame.data[2], frame.linesize[2], cw, ch);
            D3D12_SHADER_RESOURCE_VIEW_DESC view{};
            view.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
            view.Format = DXGI_FORMAT_R32_TYPELESS;
            view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            view.Buffer.NumElements = bytes / 4;
            view.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
            m_Device->CreateShaderResourceView(m_Upload.Get(), &view, descriptor);
            descriptor.ptr += m_Stride;
            m_Device->CreateShaderResourceView(nullptr, &view, descriptor);
            descriptor.ptr += m_Stride;
        }
        const bool full = frame.color_range == AVCOL_RANGE_JPEG || frame.format == AV_PIX_FMT_YUVJ420P;
        const float unit = tenBit ? 256.f / 65535.f : 1.f / 255.f;
        params.YBias = full ? 0.f : 16 * unit;
        params.CBias = 128 * unit;
        params.YScale = full ? (tenBit ? 65535.f / 65472.f : 1.f) : 1.f / (219 * unit);
        params.CScale = full ? params.YScale : 1.f / (224 * unit);
        params.Red = 0.299f;
        params.Blue = 0.114f;
        if (frame.colorspace == AVCOL_SPC_BT709)
        {
            params.Red = 0.2126f;
            params.Blue = 0.0722f;
        }
        if (frame.colorspace == AVCOL_SPC_BT2020_NCL)
        {
            params.Red = 0.2627f;
            params.Blue = 0.0593f;
        }
        m_Device->CreateUnorderedAccessView(destination.Texture.Get(), nullptr, nullptr, descriptor);
        check(m_Allocator->Reset(), "Reset video allocator");
        check(m_List->Reset(m_Allocator.Get(), state), "Reset video conversion list");
        auto transitionSource = [&](D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
        {
            if (source)
                for (UINT plane = 0; plane < 2; ++plane)
                    transition(m_List.Get(), source->texture, slice + plane * planeStride, before, after);
        };
        transitionSource(D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        transition(m_List.Get(), destination.Texture.Get(), 0, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        ID3D12DescriptorHeap* heaps[]{ m_Heap.Get() };
        m_List->SetDescriptorHeaps(1, heaps);
        m_List->SetComputeRootSignature(m_Root.Get());
        m_List->SetComputeRootDescriptorTable(0, m_Heap->GetGPUDescriptorHandleForHeapStart());
        m_List->SetComputeRoot32BitConstants(1, 14, &params, 0);
        m_List->Dispatch((params.Width + 15) / 16, (params.Height + 15) / 16, 1);
        transition(m_List.Get(), destination.Texture.Get(), 0, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
        transitionSource(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
        check(m_List->Close(), "Close video conversion list");
        ID3D12CommandList* lists[]{ m_List.Get() };
        m_Queue->ExecuteCommandLists(1, lists);
        check(m_Queue->Signal(m_Fence.Get(), ++m_Value), "Signal video completion");
        // Only the decoder worker waits. This also keeps FFmpeg's pooled source surface
        // alive until the compute queue has finished reading it.
        if (m_Fence->GetCompletedValue() < m_Value)
        {
            if (SUCCEEDED(m_Fence->SetEventOnCompletion(m_Value, m_Event)))
            {
                WaitForSingleObject(m_Event, INFINITE);
            }
            else
            {
                check(m_Fence->SetEventOnCompletion(m_Value, nullptr), "Wait for video completion");
            }
        }
        check(m_Device->GetDeviceRemovedReason(), "Video compute device removed");
        *target.RGBA = destination.Texture.Get();
        *target.Ready = m_Fence.Get();
        *target.FenceValue = m_Value;
    }
}
