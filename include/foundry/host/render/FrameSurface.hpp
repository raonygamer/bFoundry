#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/render/NativeImage.hpp>
#include <foundry/host/render/Renderer.hpp>

#include <atomic>
#include <unordered_map>

namespace foundry::host::render
{
    /// Application-owned scene attachments and overlay images. All recording is serialized with presentation.
    class FOUNDRY_API FrameSurface
    {
    public:
        /// @param recorder Renderer outliving the surface and all of its producers.
        explicit FrameSurface(Renderer& recorder) noexcept;
        /// Retire attachments and remaining images in recording order.
        ~FrameSurface();
        /// Device handles have a single owner.
        FrameSurface(const FrameSurface&) = delete;
        /// Device handles have a single owner.
        FrameSurface& operator=(const FrameSurface&) = delete;

        /// @return Recorder for this frame. Access only under the device recording lock.
        Renderer& GetRenderer() const noexcept
        {
            return renderer;
        }

        /// @param pixels Requested vertical extent on the next frame, zero for the original height.
        /// @note May be called by the window thread.
        void SetHeight(std::uint32_t pixels) noexcept
        {
            height.store(pixels, std::memory_order_relaxed);
        }

        /// Begin the main pass or resume it without clearing when an observer ended it.
        /// @return Actual render extent, fixed until presentation.
        Extent Begin();

        /// Suppress the next display update while allowing pending commands to retire.
        void RepeatFrame() noexcept
        {
            repeat = true;
        }

        /// @return Number of native frames whose title inputs have been consumed, including repeats.
        /// @note Safe on the streaming thread. Device retirement is independent of guest memory.
        std::uint32_t GetSubmittedFrames() const noexcept
        {
            return submitted.load(std::memory_order_acquire);
        }

        /// Set output grading for this and subsequent presents until changed.
        /// @param value Curve captured by value with each completed frame.
        void SetCurve(DisplayCurve value) noexcept
        {
            curve = value;
        }

        /// Complete the recorded frame, clearing an empty frame when no producers drew.
        void Present();

        /// Configure native interface drawing before the title starts.
        /// @param vertex Borrowed vertex program for the runtime's native vertices.
        /// @param fragment Borrowed fragment program for sampled images.
        void SetImageShaders(ShaderHandle vertex, ShaderHandle fragment) noexcept;

        /// @param size BGRA image extent.
        /// @return Session image ID or zero on invalid extent.
        std::uint32_t CreateImage(Extent size);
        /// @param image Live ID returned by CreateImage.
        /// @param texels Full image data in row order.
        /// @param pitch Bytes between row starts, including padding.
        void UpdateImage(std::uint32_t image, std::span<const std::byte> texels, std::uint32_t pitch);
        /// @param image Image ID to retire after prior draws.
        void DestroyImage(std::uint32_t image);
        /// Draw interface or debug triangles over the active frame.
        /// @param image Texture ID, ignored after destruction.
        /// @param triangles Vertices in the logical 640 by 480 canvas.
        /// @param clip Visible canvas rectangle.
        /// @param depthMode Depth access relative to the scene.
        void DrawImage(std::uint32_t image, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode);

    private:
        Renderer& renderer;                               ///< Recording destination.
        std::atomic<std::uint32_t> height = 0;            ///< Requested height sampled once per frame.
        std::atomic<std::uint32_t> submitted = 0;         ///< Frame boundaries published to title pool owners.
        DisplayCurve curve;                               ///< Current display settings on the recording thread.
        TargetHandle color;                               ///< Current scene colour target.
        TargetHandle depth;                               ///< Depth and stencil at the same extent.
        Extent size;                                      ///< Allocated size of both attachments.
        ShaderHandle imageVertex;                         ///< Native canvas vertex shader.
        ShaderHandle imageFragment;                       ///< Native canvas fragment shader.
        std::unordered_map<std::uint32_t, Extent> images; ///< Live overlay textures keyed by renderer handle.
        bool active = false;                              ///< Attachments have been cleared for this frame.
        bool repeat = false;                              ///< Keep the preceding image on screen.
    };
}
