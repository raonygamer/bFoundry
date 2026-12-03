#pragma once
#include <cstdint>
#include <d3d12.h>
#include <wrl/client.h>

// Small steps every part of the preview renderer takes with Direct3D 12.
namespace preview
{
    Microsoft::WRL::ComPtr<ID3D12Resource> createBuffer(ID3D12Device& device, D3D12_HEAP_TYPE heap, std::uint64_t bytes, D3D12_RESOURCE_STATES state);
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> createDescriptorHeap(ID3D12Device& device, D3D12_DESCRIPTOR_HEAP_TYPE type, std::uint32_t count, bool shaderVisible);
    void transition(ID3D12GraphicsCommandList& commands, ID3D12Resource& resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to);
}
