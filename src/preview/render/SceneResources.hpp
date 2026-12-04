#pragma once
#include "TextureUpload.hpp"
#include "preview/level/PreviewScene.hpp"
#include <array>
#include <blackout/OutputPass.hpp>
#include <blackout/PreviewPass.hpp>
#include <d3d12.h>
#include <memory>
#include <span>
#include <vector>
#include <wrl/client.h>

namespace preview
{
    using Microsoft::WRL::ComPtr;

    // what the geometry is held in once recorded: vertices and indices to draw, and to build and trace from
    inline constexpr D3D12_RESOURCE_STATES s_GeometryRead = D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER | D3D12_RESOURCE_STATE_INDEX_BUFFER | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;

    // A scene on the GPU: its geometry, its textures and their descriptors. Its resources are made and filled on any
    // thread; the render thread records the copies and can later put new textures in place of some.
    class SceneResources
    {
    public:
        // any thread: the scene with these images in place of its textures, one for each
        bool prepare(ID3D12Device& device, const PreviewScene& scene, std::span<const textures::Image* const> images);
        // render thread, once, before the scene is drawn
        bool record(const blackout::OutputFrame& frame);
        // render thread: textures made ready for slots of this scene, counted from 0 as the scene counts them
        bool replace(const blackout::OutputFrame& frame, TextureUpload& textures);
        // once recorded, the opaque surfaces for preview passes, leaving the revision as it is; false without any
        bool traced(blackout::PreviewGeometry& geometry) const;
        // keeps every resource alive through this command list, for an owner about to let go
        void retain(const blackout::OutputFrame& frame) const;

        ID3D12Device* device() const
        {
            return m_Device;
        }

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
        // the shader visible heap made again from the views, the one replaced held through this command list
        bool publishViews(const blackout::OutputFrame& frame);

        ID3D12Device* m_Device{};
        std::unique_ptr<TextureUpload> m_Upload; // until recorded
        std::uint64_t m_GeometryBytes{}, m_TracedOffset{};
        std::uint32_t m_VertexCount{}, m_TracedCount{};
        ComPtr<ID3D12Resource> m_Geometry;
        std::vector<ComPtr<ID3D12Resource>> m_Textures; // white first
        ComPtr<ID3D12DescriptorHeap> m_Views, m_Heap;   // the views of the textures in order, then those the shaders see
        D3D12_VERTEX_BUFFER_VIEW m_VertexView{};
        D3D12_INDEX_BUFFER_VIEW m_IndexView{};
        std::vector<SceneDraw> m_Draws;
        std::int32_t m_Sky{ -1 };
        std::array<float, 3> m_Haze{};
        std::uint32_t m_DescriptorSize{};
    };
}
