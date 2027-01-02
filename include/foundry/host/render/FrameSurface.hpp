#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/render/NativeImage.hpp>
#include <foundry/host/render/Renderer.hpp>

#include <atomic>
#include <unordered_map>
#include <vector>

namespace foundry::host::render
{
    /// Application-owned scene attachments and overlay images. All recording is serialized with presentation.
    class FOUNDRY_API FrameSurface
    {
    public:
        /// Logical drawing units shared by native interface layout and overlay submission.
        static constexpr Extent Canvas = { 640, 480 };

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
        /// @return Actual render extent, or zero if playback has no slot for this picture.
        /// @note A rejected picture remains rejected until the next Present, including overlay draws.
        Extent Begin();

        /// Install the session's shared full-screen triangle program before recording starts.
        /// @param vertex Borrowed vertex module also used by presentation.
        void SetFilterVertex(ShaderHandle vertex) noexcept
        {
            filterVertex = vertex;
        }

        /// @return Borrowed full-screen triangle program for passes targeting custom attachments.
        ShaderHandle GetFilterVertex() const noexcept
        {
            return filterVertex;
        }

        /// Replace scene colour with a full-screen pass, retaining scene depth for subsequent draws.
        /// @param fragment Program writing every pixel. Set 0 binding 2 samples the previous scene colour.
        /// @param parameters Fragment block at set 1 binding 1, copied during recording.
        /// @param inputs Optional extra images starting at set 0 binding 3.
        /// @return False on invalid inputs, missing shaders or a dropped frame.
        /// @note Record under the same lock as Begin(). Do not sample the active depth attachment.
        bool ApplyFilter(ShaderHandle fragment, UniformData parameters = {}, std::span<const TextureBinding> inputs = {});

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

        /// @return Pictures omitted at admission because earlier frames were still in flight.
        std::uint32_t GetSkippedFrames() const noexcept
        {
            return skipped.load(std::memory_order_relaxed);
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
        /// @param clip Visible rectangle in logical 640 by 480 pixels.
        /// @param target Actual attachment size.
        /// @return Scissor clamped to the attachment, empty for a collapsed rectangle.
        static Rect CanvasScissor(NativeClip clip, Extent target) noexcept;

        /// Draw interface or debug triangles over the active frame.
        /// @param image Texture ID, ignored after destruction.
        /// @param triangles Vertices in the logical 640 by 480 canvas.
        /// @param clip Visible canvas rectangle.
        /// @param depthMode Depth access relative to the scene.
        void DrawImage(std::uint32_t image, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode);

        /// Draw from a resident two-dimensional image with linear, clamped sampling.
        /// @param texture Borrowed device texture. The caller schedules retirement after the draw.
        /// @param triangles Vertices in the logical 640 by 480 canvas, consumed before return.
        /// @param clip Visible canvas rectangle.
        /// @param depthMode Depth access relative to the scene.
        void DrawTexture(TextureHandle texture, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode = NativeDepth::Overlay);

    private:
        /// Decide once per title picture, including repeats and pictures without draws.
        /// @return True when the recorder reserved space for this frame.
        bool Admit();
        Renderer& renderer;                       ///< Recording destination.
        std::atomic<std::uint32_t> height = 0;    ///< Requested height sampled once per frame.
        std::atomic<std::uint32_t> submitted = 0; ///< Frame boundaries published to title pool owners.
        DisplayCurve curve;                       ///< Current display settings on the recording thread.
        TargetHandle color;                       ///< Current scene colour target.
        TargetHandle depth;                       ///< Depth and stencil at the same extent.
        Extent size;                              ///< Allocated size of both attachments.
        ShaderHandle imageVertex;                 ///< Native canvas vertex shader.
        ShaderHandle imageFragment;               ///< Native canvas fragment shader.

        /// A live overlay occupies a device texture only after an admitted update.
        struct Image
        {
            Extent Size;                    ///< Logical texture extent.
            TextureHandle Texture;          ///< Allocated on first upload.
            std::vector<std::byte> Pending; ///< Latest tightly packed update while playback is saturated.
        };

        std::uint32_t nextImage = 1;                     ///< Image IDs are independent of backend resources.
        std::unordered_map<std::uint32_t, Image> images; ///< Live overlays keyed by session ID.
        bool reserved = false;                           ///< Uploads can reserve the frame before its first pass.
        std::atomic<std::uint32_t> skipped = 0;          ///< Rejected pictures since startup.
        bool rejected = false;                           ///< Keep the admission decision until the title closes the picture.
        bool active = false;                             ///< Attachments have been cleared for this frame.
        bool repeat = false;                             ///< Keep the preceding image on screen.
        ShaderHandle filterVertex;                       ///< Shared triangle program.
        TargetHandle alternate;                          ///< Second colour target, allocated on first filter and recycled on every exchange.
    };
}
