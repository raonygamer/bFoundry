#pragma once

#include <foundry/graphics/Shader.hpp>

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

namespace foundry::display
{
    /// Static fragment program and an immutable BGRA8 mip chain matched to a BLACK canvas image.
    struct CanvasFilter
    {
        std::uint32_t Texture = 0;                                ///< Physical texel offset from the title texture header.
        host::render::ShaderHandle Fragment;                      ///< Borrowed until the filter is detached.
        host::render::Extent Size;                                ///< Dimensions of the first level.
        std::uint32_t Levels = 1;                                 ///< Tightly packed levels, largest first.
        std::shared_ptr<const std::vector<std::uint32_t>> Texels; ///< Retained up to the first upload.
        std::array<float, 4> Parameters = {};                     ///< Fragment constants for this registration.
    };

    /// Workers publish completed atlases. Only the recording thread touches the renderer.
    class FOUNDRY_API CanvasFilters
    {
    public:
        /// @param recorder Renderer that outlives this collection.
        explicit CanvasFilters(host::render::Renderer& recorder) noexcept;
        /// Schedule all remaining resources for retirement in recording order.
        ~CanvasFilters();
        /// @param file Static fragment module to load on the recording thread at startup.
        /// @return Shader owned by this collection, empty if unavailable.
        host::render::ShaderHandle Load(const runner::package::Path& file);
        /// @param filter Completed material. A newer registration replaces the same texel offset.
        /// @return Registration number, or zero for an invalid atlas or missing program.
        std::uint32_t Attach(CanvasFilter filter);
        /// @param id Registration to remove, ignored after replacement.
        void Detach(std::uint32_t id);
        /// @param id Registration to adjust without uploading the atlas again.
        /// @param values New parameters for subsequent draws.
        void SetParameters(std::uint32_t id, std::array<float, 4> values);
        /// @param texture Physical texel offset in the image header.
        /// @return Filtered image, empty for normal sampling. Call while recording an admitted draw.
        host::render::CanvasMaterial Resolve(std::uint32_t texture);

    private:
        /// Current registration and the texture it allocated on first use.
        struct Entry
        {
            std::uint32_t ID;                  ///< Registration number.
            CanvasFilter Filter;               ///< CPU payload until the first use.
            host::render::TextureHandle Image; ///< Device storage after upload.
        };

        /// One publication, parameter update or detachment in registration order.
        struct Change
        {
            std::uint32_t ID;    ///< Attachment affected.
            CanvasFilter Filter; ///< Nonempty on registration.
            bool Remove = false; ///< Retire instead of changing parameters.
        };

        /// Apply changes without holding the publication lock across renderer operations.
        void Synchronize();
        host::render::Renderer& renderer;                 ///< Recording destination.
        const std::uint32_t maxSide;                      ///< Immutable size limit available to atlas workers.
        std::vector<host::render::ShaderHandle> programs; ///< Owned packaged programs.
        std::vector<Entry> active;                        ///< Small recording-thread list of current atlases.
        std::uint32_t next = 1;                           ///< Unique registration within the session.
        std::atomic<bool> pending = false;                ///< Uncontended draw path skips the lock.
        std::mutex mutex;                                 ///< Serializes registry updates from workers and settings.
        std::vector<Change> changes;                      ///< Ordered updates awaiting the recording thread.
        std::vector<Change> processing;                   ///< Reusable batch consumed on the recording thread.
    };
}
