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

        /// @param enabled Request 16-bit colour when supported. Takes effect on the next new picture.
        /// @note May be called from the window thread.
        void SetDeepColor(bool enabled) noexcept
        {
            deepColor.store(enabled, std::memory_order_relaxed);
        }

        /// @return Colour storage of the current picture. Read on the recording thread after Begin or BeginInterface.
        Format GetColorFormat() const noexcept
        {
            return colorFormat;
        }

        /// @param pixels Drawable window extent before fitting the picture. Zero keeps the scene resolution.
        /// @note May be called by the window thread.
        void SetOutputSize(Extent pixels) noexcept
        {
            output.store(pixels, std::memory_order_relaxed);
        }

        /// @param required Whether an installed colour graph reads motion on the next picture.
        void SetFilterVelocity(bool required) noexcept
        {
            filterVelocity = required;
        }

        /// @param size Exact raster dimensions for an intermediate colour image.
        /// @param divisor Resolution class, distinct even when rounding produces equal dimensions.
        /// @param index Simultaneously live image within that class.
        /// @return Colour scratch borrowed until the next graph starts recording. Never retain between runs.
        TargetHandle GetTransient(Extent size, std::uint32_t divisor, std::size_t index);

        /// @param reads Sampled images for a full overwrite of the scene colour.
        /// @return Whether an independent colour pass was opened. Call Begin to restore scene attachments.
        bool BeginReplacement(std::array<TargetHandle, binding::TextureSlots> reads);

        /// Begin or resume drawing with scene depth, at the current picture resolution.
        /// @return Actual render extent, or zero if playback has no slot for this picture.
        /// @note A rejected picture remains rejected until the next Present, including overlay draws.
        Extent Begin();

        /// Start drawing the foreground. Only call this when the scene is complete.
        /// @return Current picture size, at least the fitted output resolution when available, or zero on rejection.
        /// @note Subsequent calls resume the same foreground until Present.
        Extent BeginInterface();

        /// @param fragment Borrowed depth resampling program.
        void SetDepthShader(ShaderHandle fragment) noexcept
        {
            depthShader = fragment;
        }

        /// @return Borrowed nearest-depth fragment program shared with reduced views.
        ShaderHandle GetDepthShader() const noexcept
        {
            return depthShader;
        }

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

        /// @return Index of the current picture on the recording thread, excluding rejected and repeated presents.
        std::uint64_t GetPictureIndex() const noexcept
        {
            return picture;
        }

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

        /// Draw an overlay with a custom fragment program and an immutable parameter snapshot.
        /// @param material Borrowed sampled image, program and constants.
        /// @param triangles Vertices in the logical canvas.
        /// @param clip Visible canvas rectangle.
        /// @param depthMode Depth access relative to the scene.
        void DrawMaterial(const CanvasMaterial& material, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode = NativeDepth::Overlay);

    private:
        /// Reusable targets for one raster density.
        struct Attachments
        {
            Extent Size;            ///< Allocated extent.
            TargetHandle Color;     ///< Current colour.
            TargetHandle Depth;     ///< Optional depth and stencil.
            TargetHandle Alternate; ///< Allocated on first filter.
        };

        /// @param targets Attachments to retire in recording order.
        void Release(Attachments& targets);
        /// @param targets Reusable attachments for the requested pass.
        /// @param requested Required dimensions.
        /// @return Whether the colour target is available.
        bool Prepare(Attachments& targets, Extent requested);
        /// @param overlay Start directly at output resolution for interface-only pictures.
        /// @return Actual dimensions, empty on rejection.
        Extent Start(bool overlay);
        /// Reopen the current attachments if another pass intervened.
        void Resume();
        /// Publish the completed motion and depth images once, before the interface or presentation.
        /// @return Scene available to the default upscale pass.
        SceneInfo Publish();
        /// Record the default scene upscale in a pass that an observer can replace.
        void Resolve();
        /// Decide once per title picture, including repeats and pictures without draws.
        /// @return True when the recorder reserved space for this frame.
        bool Admit();
        Renderer& renderer;                       ///< Recording destination.
        std::atomic<bool> deepColor = false;      ///< Request sampled on the first draw of a new picture.
        Format colorFormat = Format::BGRA8;       ///< Storage retained across repeat presentations.
        std::atomic<std::uint32_t> height = 0;    ///< Requested height sampled once per frame.
        std::atomic<std::uint32_t> submitted = 0; ///< Frame boundaries published to title pool owners.
        DisplayCurve curve;                       ///< Current display settings on the recording thread.
        std::atomic<Extent> output = {};          ///< Drawable size on the window thread.
        Extent fitted;                            ///< Picture size captured on the first draw.
        std::uint64_t picture = 0;                ///< Sequence of admitted new pictures.
        TargetHandle motion;                      ///< Reusable velocity image at scene resolution.
        TargetHandle velocity;                    ///< Bound from the first world draw to the foreground boundary.
        Attachments scene;                        ///< World rendering at the configured render scale.
        Attachments foreground;                   ///< Interface drawing at the fitted resolution.
        Attachments* current = &scene;            ///< Output retained across repeats.
        TargetHandle depth;                       ///< Bound only when initialized for this picture.
        TargetHandle sourceDepth;                 ///< Scene depth available to late foreground draws.
        ShaderHandle depthShader;                 ///< Shared depth resampling program.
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
        bool filterVelocity = false;                     ///< Additional motion demand latched at frame admission.
        bool reserved = false;                           ///< Uploads can reserve the frame before its first pass.
        std::atomic<std::uint32_t> skipped = 0;          ///< Rejected pictures since startup.
        bool rejected = false;                           ///< Keep the admission decision until the title closes the picture.
        bool active = false;                             ///< Attachments have been cleared for this frame.
        bool repeat = false;                             ///< Keep the preceding image on screen.

        /// Scratch reserved by non-overlapping graphs on this recording stream.
        struct Transient
        {
            Extent Size;           ///< Current image dimensions.
            Format Color;          ///< Allocated precision.
            std::uint32_t Divisor; ///< Logical resolution class.
            std::size_t Index;     ///< Distinct simultaneous allocation.
            TargetHandle Image;    ///< Owned image.
            std::uint64_t Last;    ///< Most recent picture borrowing this slot.
        };

        std::vector<Transient> transients; ///< Matching colour images shared by ordered graph executions.
        ShaderHandle filterVertex;         ///< Shared triangle program.
    };
}
