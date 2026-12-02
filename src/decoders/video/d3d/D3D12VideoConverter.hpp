#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <blackout/VideoDecoder.hpp>
#include <cstdint>
#include <d3d12.h>
#include <windows.h>
#include <wrl/client.h>
struct AVFrame;

namespace decoders
{
    class D3D12VideoConverter
    {
    public:
        explicit D3D12VideoConverter(ID3D12Device* device) :
            m_Device(device)
        {
        }

        ~D3D12VideoConverter();
        void initialize();
        void convert(const AVFrame& frame, const blackout::VideoFrameTarget& target);

    private:
        template <class T>
        using Ptr = Microsoft::WRL::ComPtr<T>;

        struct Output
        {
            Ptr<ID3D12Resource> Texture;
            Ptr<ID3D12Fence> Ready;
        };

        Ptr<ID3D12Device> m_Device;
        Ptr<ID3D12CommandQueue> m_Queue;
        Ptr<ID3D12CommandAllocator> m_Allocator;
        Ptr<ID3D12GraphicsCommandList> m_List;
        Ptr<ID3D12DescriptorHeap> m_Heap;
        Ptr<ID3D12RootSignature> m_Root;
        Ptr<ID3D12PipelineState> m_HardwarePipeline, m_UploadPipeline;
        Ptr<ID3D12Resource> m_Upload;
        Ptr<ID3D12Fence> m_Fence;
        HANDLE m_Event{};
        std::uint64_t m_Value{};
        unsigned m_Stride{};
        std::uint8_t* m_Mapped{};
        static void check(HRESULT result, const char* operation);
        ID3D12PipelineState* pipeline(bool hardware);
        void reserveUpload(std::uint64_t bytes);
        Output& output(const blackout::VideoFrameTarget& target, unsigned width, unsigned height);
    };
}
