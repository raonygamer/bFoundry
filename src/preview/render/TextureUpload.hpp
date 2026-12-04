#pragma once
#include <blackout/OutputPass.hpp>
#include <blackout/TextureReplacement.hpp>
#include <cstdint>
#include <d3d12.h>
#include <span>
#include <vector>
#include <wrl/client.h>

namespace preview
{
    using Microsoft::WRL::ComPtr;

    // Textures made ready off the render thread: their resources, their levels in upload memory and views of them in
    // a heap the shaders do not see. The render thread then only records the copies.
    class TextureUpload
    {
    public:
        struct Entry
        {
            std::uint32_t Slot; // where the owner keeps the texture
            blackout::TextureImage Image;
        };

        // any thread. The first bytes of the upload memory are left to the caller, who writes them through leading()
        bool prepare(ID3D12Device& device, std::span<const Entry> entries, std::uint64_t leadingBytes = 0);

        std::uint8_t* leading() const
        {
            return m_Mapped;
        }

        // render thread, once: the textures end up readable by pixel shaders, and the upload memory is held through
        // this command list
        void record(const blackout::OutputFrame& frame);

        ID3D12Device* device() const
        {
            return m_Device;
        }

        ID3D12Resource* source() const
        {
            return m_Source.Get();
        }

        std::size_t size() const
        {
            return m_Copies.size();
        }

        std::uint32_t slot(std::size_t i) const
        {
            return m_Copies[i].Slot;
        }

        const ComPtr<ID3D12Resource>& texture(std::size_t i) const
        {
            return m_Copies[i].Texture;
        }

        // the texture's view, in a heap the shaders do not see
        D3D12_CPU_DESCRIPTOR_HANDLE view(std::size_t i) const;

    private:
        struct Copy
        {
            std::uint32_t Slot;
            ComPtr<ID3D12Resource> Texture;
            std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> Levels;
        };

        ID3D12Device* m_Device{};
        ComPtr<ID3D12Resource> m_Source;
        ComPtr<ID3D12DescriptorHeap> m_Views;
        std::uint32_t m_ViewSize{};
        std::uint8_t* m_Mapped{};
        std::vector<Copy> m_Copies;
    };
}
