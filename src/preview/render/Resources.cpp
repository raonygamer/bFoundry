#include "Resources.hpp"

namespace preview
{
    Microsoft::WRL::ComPtr<ID3D12Resource> createBuffer(ID3D12Device& device, D3D12_HEAP_TYPE heap, std::uint64_t bytes, D3D12_RESOURCE_STATES state)
    {
        const D3D12_HEAP_PROPERTIES properties{ heap };
        D3D12_RESOURCE_DESC description{};
        description.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        description.Width = bytes;
        description.Height = description.DepthOrArraySize = description.MipLevels = 1;
        description.SampleDesc.Count = 1;
        description.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        Microsoft::WRL::ComPtr<ID3D12Resource> result;
        device.CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &description, state, nullptr, IID_PPV_ARGS(&result));
        return result;
    }

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> createDescriptorHeap(ID3D12Device& device, D3D12_DESCRIPTOR_HEAP_TYPE type, std::uint32_t count, bool shaderVisible)
    {
        const D3D12_DESCRIPTOR_HEAP_DESC description{ type, count, shaderVisible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> result;
        device.CreateDescriptorHeap(&description, IID_PPV_ARGS(&result));
        return result;
    }

    void transition(ID3D12GraphicsCommandList& commands, ID3D12Resource& resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
    {
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition = { &resource, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to };
        commands.ResourceBarrier(1, &barrier);
    }
}
