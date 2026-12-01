#include "D3D12VideoConverter.hpp"
#include "VideoShader.hpp"
#include <d3dcompiler.h>
#include <stdexcept>

namespace decoders
{
    void D3D12VideoConverter::initialize()
    {
        D3D12_COMMAND_QUEUE_DESC queue{};
        queue.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
        check(m_Device->CreateCommandQueue(&queue, IID_PPV_ARGS(&m_Queue)), "Create video compute queue");
        check(m_Device->CreateCommandAllocator(queue.Type, IID_PPV_ARGS(&m_Allocator)), "Create video allocator");
        check(m_Device->CreateCommandList(0, queue.Type, m_Allocator.Get(), nullptr, IID_PPV_ARGS(&m_List)), "Create video list");
        check(m_List->Close(), "Close video list");
        check(m_Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_Fence)), "Create video fence");
        m_Event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!m_Event)
            throw std::runtime_error("Create video completion event");

        D3D12_DESCRIPTOR_HEAP_DESC heap{};
        heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        heap.NumDescriptors = 3;
        heap.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        check(m_Device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_Heap)), "Create video descriptors");
        m_Stride = m_Device->GetDescriptorHandleIncrementSize(heap.Type);

        D3D12_DESCRIPTOR_RANGE ranges[2]{};
        ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        ranges[0].NumDescriptors = 2;
        ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
        ranges[1].NumDescriptors = 1;
        ranges[1].OffsetInDescriptorsFromTableStart = 2;
        D3D12_ROOT_PARAMETER parameters[2]{};
        parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[0].DescriptorTable = { 2, ranges };
        parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[1].Constants.Num32BitValues = 14;
        D3D12_ROOT_SIGNATURE_DESC signature{};
        signature.NumParameters = 2;
        signature.pParameters = parameters;
        Ptr<ID3DBlob> blob;
        check(D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr), "Serialize video root signature");
        check(m_Device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&m_Root)), "Create video root signature");
    }

    ID3D12PipelineState* D3D12VideoConverter::pipeline(bool hardware)
    {
        auto& state = hardware ? m_HardwarePipeline : m_UploadPipeline;
        if (state)
            return state.Get();
        const D3D_SHADER_MACRO defines[] = { { "HARDWARE", "1" }, {} };
        Ptr<ID3DBlob> code, errors;
        auto hr = D3DCompile(VideoShader, sizeof(VideoShader) - 1, nullptr, hardware ? defines : nullptr, nullptr, "main", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
        if (FAILED(hr) && errors)
            throw std::runtime_error(static_cast<const char*>(errors->GetBufferPointer()));
        check(hr, "Compile video shader");
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature = m_Root.Get();
        desc.CS = { code->GetBufferPointer(), code->GetBufferSize() };
        check(m_Device->CreateComputePipelineState(&desc, IID_PPV_ARGS(&state)), "Create video pipeline");
        return state.Get();
    }
}
