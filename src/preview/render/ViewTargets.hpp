#pragma once
#include <blackout/OutputPass.hpp>
#include <cstdint>
#include <d3d12.h>
#include <wrl/client.h>

namespace preview
{
    using Microsoft::WRL::ComPtr;

    // The images a view is drawn into, at one size and sample count, and the descriptor that reads the result.
    class ViewTargets
    {
    public:
        // makes the images fit, keeping them when they already do
        bool fit(const blackout::OutputFrame& frame, std::uint32_t width, std::uint32_t height, std::uint32_t samples);
        void retain(const blackout::OutputFrame& frame) const;

        // binds the colour and depth images, cleared
        void begin(ID3D12GraphicsCommandList& commands, const float (&clear)[4]) const;
        // leaves the picture readable by pixel shaders
        void end(ID3D12GraphicsCommandList& commands) const;

        ID3D12DescriptorHeap* heap() const
        {
            return m_Heap.Get();
        }

        std::uint32_t width() const
        {
            return m_Width;
        }

        std::uint32_t height() const
        {
            return m_Height;
        }

        std::uint32_t samples() const
        {
            return m_Samples;
        }

    private:
        ComPtr<ID3D12Resource> m_Colour, m_Depth, m_Picture; // m_Colour only with several samples
        ComPtr<ID3D12DescriptorHeap> m_Targets, m_DepthTarget, m_Heap;
        std::uint32_t m_Width{}, m_Height{}, m_Samples{};
    };
}
