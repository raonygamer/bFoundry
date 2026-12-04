#pragma once
#include <blackout/Upscaling.hpp>
#include <dxgi1_4.h>

namespace blackout
{
    // The swap chain the host is about to make, for a generator to make in its place.
    struct SwapChainRequest
    {
        IDXGIFactory2* Factory;
        ID3D12CommandQueue* Queue; // the direct queue that draws and presents
        HWND Window;
        const DXGI_SWAP_CHAIN_DESC1* Description;
    };

    // Borrowed on the render thread before each present through a generator's swap chain, once the back buffer is drawn.
    struct PresentedFrame
    {
        ID3D12Device* Device;
        ID3D12GraphicsCommandList* Commands; // the frame's own, submitted before the present
        IDXGISwapChain3* SwapChain;
        // The world this present shows, as the upscaler had it, or null without one: nothing is to be generated then.
        // Of its images only Depth and Motion are still as they were, readable by pixel and compute shaders.
        const UpscaleFrame* World;
        // The same picture without what is drawn over the upscaled world, as large as the back buffer and in its
        // format, readable by pixel and compute shaders. Null without a world or when the host cannot make one.
        ID3D12Resource* HUDLess;
        std::uint32_t Format, Width, Height; // of the back buffer; the format is a DXGI_FORMAT
        bool HDR;                            // HDR10
        float PeakNits;                      // the display's, with HDR
        std::uint64_t Frame;                 // counts presented frames
    };

    // Presents frames of its own between the game's, through a swap chain it makes. All calls come on the render
    // thread. Wanted is asked between frames; generated frames need an upscaler, whose depth and motion they use.
    // Create makes the swap chain described, with one reference for the host, or returns false to leave the host its
    // own. Present is asked before each present through that chain. Destroy follows once the GPU is idle and the host
    // has released the chain and its buffers, before it makes another.
    struct FrameGenerator
    {
        bool (*Wanted)();
        bool (*Create)(const SwapChainRequest&, IDXGISwapChain1** swapChain);
        void (*Present)(const PresentedFrame&);
        void (*Destroy)();

        bool wanted() const
        {
            return Wanted();
        }

        bool create(const SwapChainRequest& request, IDXGISwapChain1** swapChain) const
        {
            return Create(request, swapChain);
        }

        void present(const PresentedFrame& frame) const
        {
            Present(frame);
        }

        void destroy() const
        {
            Destroy();
        }
    };

    inline constexpr char FrameGeneratorService[] = "render.generate.1";
}
