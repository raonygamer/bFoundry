#pragma once

#include <foundry/black/Draw2D.hpp>
#include <foundry/host/render/FrameSurface.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::host::d3d
{
    class Direct3D;
}

namespace foundry::display
{
    class MaterialImages;

    /// BLACK's HUD and Apt batches, recorded in order on the shared canvas.
    class FOUNDRY_API InterfaceBatch
    {
    public:
        /// @param renderer Recorder that owns the quad indices and programs.
        /// @param materials Texture residency shared with other title producers.
        InterfaceBatch(host::render::Renderer& renderer, MaterialImages& materials) noexcept;
        /// Retire the mask, indices and programs after their last recorded use.
        ~InterfaceBatch();
        InterfaceBatch(const InterfaceBatch&) = delete;
        InterfaceBatch& operator=(const InterfaceBatch&) = delete;

        /// @param vertex Offline position and tint program, ownership transferred.
        /// @param fragment Offline image modulation program, ownership transferred.
        void SetShaders(host::render::ShaderHandle vertex, host::render::ShaderHandle fragment);

        /// Install below the HUD placement and artwork hooks before title startup.
        /// @param hooks Session registrations removed before this batch is destroyed.
        /// @param device Native device serializing access to the recorder.
        /// @return False if the bindings or programs are incomplete.
        bool Install(HookGroup& hooks, host::d3d::Direct3D& device);

        /// Configure a new logical 640 by 480 pass.
        /// @param state Title layer settings.
        void Begin(black::InterfaceState& state) noexcept;
        /// @param state Active layer settings, updated to indicate an empty or visible scissor.
        /// @param least Top left corner in logical pixels.
        /// @param most Bottom right corner in logical pixels.
        void Clip(black::InterfaceState& state, const std::array<float, 2>& least, const std::array<float, 2>& most) noexcept;

        /// Consume a completed run without retaining title memory.
        /// @param surface Native frame in the device recording lock.
        /// @param state Layer settings at the time of the flush.
        /// @param primitive Selector in BLACK's table at USA 0x28B470.
        /// @param texture Material header address, ignored by solid runs.
        /// @param vertices Borrowed positions, UVs and packed ARGB. Linear images use texel coordinates.
        /// @return True when a draw was recorded.
        bool Record(host::render::FrameSurface& surface, const black::InterfaceState& state, std::uint32_t primitive, bjit::guest::Address texture, std::span<const black::Batch2D::Vertex> vertices);

    private:
        host::render::Renderer& recorder;          ///< Session recorder.
        MaterialImages& images;                    ///< Shared material storage.
        host::render::ShaderHandle vertexShader;   ///< Screen transform.
        host::render::ShaderHandle fragmentShader; ///< Colour modulation.
        host::render::BufferHandle indices;        ///< All complete quads of a full title batch.
        host::render::NativeClip clip;             ///< Active rectangle in logical pixels.
        host::render::TargetHandle mask;           ///< Apt depth independent of world annotations.
        host::render::Extent maskSize;             ///< Dimensions of the mask allocation.
        bool clearMask = true;                     ///< First use in a pass starts with no coverage.
    };
}
