#pragma once

#include <foundry/Export.hpp>
#include <foundry/display/CanvasFilters.hpp>

#include <cstdint>
#include <future>
#include <mutex>

namespace foundry::interface
{
    class PromptAtlas;

    /// SMOOTH ICONS: the prompts' artwork drawn filtered at any size. Once the atlas's texture is made, its
    /// images are built into a chain of levels on a worker, the largest from the artwork's 128-pixel masks, and
    /// attached to the texture as a material, which bRunner draws each pixel of an icon through: the mean of a
    /// few taps over the pixel's footprint in the images, at the level their spacing asks for. AA STRENGTH widens
    /// or narrows the footprint, 0% sampling the largest level at the pixel's centre; SHARPNESS STRENGTH steepens
    /// the masks' partial edges. From any thread.
    class FOUNDRY_API IconFiltering
    {
    public:
        static constexpr std::int32_t PercentStep = 25; ///< Increment shared by both percentage settings.
        /// Largest allowed width of the sampling footprint in percent.
        static constexpr std::int32_t MostAAStrength = 200;
        static constexpr std::int32_t MostSharpness = 100; ///< Maximum mix of the sharpened alpha in percent.
        /// Initial sampling width relative to the pixel footprint.
        static constexpr std::int32_t DefaultAAStrength = 150;
        static constexpr std::int32_t DefaultSharpness = 0; ///< Initial edge sharpening percentage.

        /// Subscribes to texture creation and requests filtering once the texture exists.
        ///
        /// @note Both services must outlive this object.
        /// @param promptAtlas Atlas supplying the texture address and source masks.
        /// @param registry Recorder-owned canvas materials.
        /// @param program Icon sampling shader retained by the registry.
        IconFiltering(PromptAtlas& promptAtlas, display::CanvasFilters& registry, host::render::ShaderHandle program);
        /// Removes the atlas callback, waits for outstanding level generation and detaches the material.
        ~IconFiltering();
        /// Keeps the worker and its material registration under one owner.
        IconFiltering(const IconFiltering&) = delete;
        /// Keeps the worker and its material registration under one owner.
        IconFiltering& operator=(const IconFiltering&) = delete;

        /// Reads the requested setting under the lock.
        ///
        /// @return True when filtering is requested, including while its material is pending.
        bool IsEnabled() const noexcept
        {
            const std::lock_guard lock(mutex);
            return enabled;
        }

        /// Reads the stored sampling width.
        ///
        /// @return Percentage rounded to PercentStep.
        std::int32_t GetAAStrength() const noexcept
        {
            const std::lock_guard lock(mutex);
            return aaStrength;
        }

        /// Reads the alpha sharpening mix.
        ///
        /// @return Percentage rounded to PercentStep.
        std::int32_t GetSharpness() const noexcept
        {
            const std::lock_guard lock(mutex);
            return sharpness;
        }

        /// Requests filtering or detaches the current material for subsequent draws.
        ///
        /// @param on True to build the material once the atlas exists.
        void SetEnabled(bool on);
        /// Updates sampling width for subsequent draws without rebuilding the levels.
        ///
        /// @param percent Percentage clamped to zero through MostAAStrength and rounded to PercentStep.
        void SetAAStrength(std::int32_t percent);
        /// Updates the blend toward steeper alpha edges for subsequent draws.
        ///
        /// @param percent Percentage clamped to zero through MostSharpness and rounded to PercentStep.
        void SetSharpness(std::int32_t percent);

    private:
        /// With mutex held: builds and attaches the material where it is wanted and not attached or building, or
        /// detaches it where it is not wanted.
        void Update();
        /// Sends the current footprint and sharpening factors if a material is attached.
        ///
        /// @note Requires mutex to be held.
        void ApplyParameters();

        PromptAtlas& atlas;                          ///< Source of the texture notification and mip data, borrowed by the worker.
        display::CanvasFilters& filters;             ///< Canvas image registrations.
        host::render::ShaderHandle shader;           ///< Static footprint filter.
        mutable std::mutex mutex;                    ///< Protects settings, worker state and material attachment.
        bool enabled = true;                         ///< Whether the user requests the filtered material.
        std::int32_t aaStrength = DefaultAAStrength; ///< Pixel footprint width in percent.
        std::int32_t sharpness = DefaultSharpness;   ///< Contribution of the steepened edge in percent.
        /// The atlas's texels' physical address once made, and the material's number.
        std::uint32_t texture = 0;
        std::uint32_t material = 0; ///< Attachment identifier, zero while unavailable or detached.
        /// The worker building the levels and attaching them.
        std::future<void> work;
        bool building = false; ///< Prevents concurrent builds while the worker decodes the atlas.
    };
}
