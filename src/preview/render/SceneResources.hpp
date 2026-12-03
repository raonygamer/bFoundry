#pragma once
#include "preview/level/PreviewScene.hpp"
#include <array>
#include <blackout/OutputPass.hpp>
#include <d3d12.h>
#include <vector>
#include <wrl/client.h>

namespace preview
{
    using Microsoft::WRL::ComPtr;

    // A scene on the GPU: its geometry, its textures and their descriptors. Built in one command list.
    class SceneResources
    {
    public:
        // records the copies into the frame; the object may be drawn from the same command list
        bool upload(const blackout::OutputFrame& frame, const PreviewScene& scene);
        // keeps every resource alive through this command list, for an owner about to let go
        void retain(const blackout::OutputFrame& frame) const;

        ID3D12DescriptorHeap* heap() const
        {
            return m_Heap.Get();
        }

        // a texture of the scene, or white for -1
        D3D12_GPU_DESCRIPTOR_HANDLE texture(std::int32_t index) const;

        const D3D12_VERTEX_BUFFER_VIEW& vertices() const
        {
            return m_VertexView;
        }

        const D3D12_INDEX_BUFFER_VIEW& indices() const
        {
            return m_IndexView;
        }

        const std::vector<SceneDraw>& draws() const
        {
            return m_Draws;
        }

        bool hasSky() const
        {
            return m_Sky >= 0;
        }

        D3D12_GPU_DESCRIPTOR_HANDLE sky() const
        {
            return texture(m_Sky);
        }

        // the colour distance fades towards
        const std::array<float, 3>& haze() const
        {
            return m_Haze;
        }

    private:
        ComPtr<ID3D12Resource> m_Geometry;
        std::vector<ComPtr<ID3D12Resource>> m_Textures; // white first
        ComPtr<ID3D12DescriptorHeap> m_Heap;
        D3D12_VERTEX_BUFFER_VIEW m_VertexView{};
        D3D12_INDEX_BUFFER_VIEW m_IndexView{};
        std::vector<SceneDraw> m_Draws;
        std::int32_t m_Sky{ -1 };
        std::array<float, 3> m_Haze{};
        std::uint32_t m_DescriptorSize{};
    };
}
