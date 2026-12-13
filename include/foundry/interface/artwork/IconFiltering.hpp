#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <future>
#include <mutex>

namespace runner
{
    class Presentation;
}

namespace foundry::interface
{
    class PromptAtlas;

    // SMOOTH ICONS: the prompts' artwork drawn filtered at any size. Once the atlas's texture
    // is made, its images are built into a chain of levels on a worker, the largest from the
    // artwork's 128-pixel masks, and attached to the texture as a material, which bRunner
    // draws each pixel of an icon through: the mean of a few taps over the pixel's footprint
    // in the images, at the level their spacing asks for. AA STRENGTH widens or narrows the
    // footprint, 0% sampling the largest level at the pixel's centre; SHARPNESS STRENGTH
    // steepens the masks' partial edges. From any thread.
    class FOUNDRY_API IconFiltering
    {
    public:
        static constexpr std::int32_t PercentStep = 25;
        static constexpr std::int32_t MostAAStrength = 200;
        static constexpr std::int32_t MostSharpness = 100;
        static constexpr std::int32_t DefaultAAStrength = 150;
        static constexpr std::int32_t DefaultSharpness = 0;

        // promptAtlas and display outlive it.
        IconFiltering(PromptAtlas& promptAtlas, runner::Presentation& display);
        ~IconFiltering();
        IconFiltering(const IconFiltering&) = delete;
        IconFiltering& operator=(const IconFiltering&) = delete;

        bool IsEnabled() const noexcept
        {
            const std::lock_guard lock(mutex);
            return enabled;
        }

        std::int32_t GetAAStrength() const noexcept
        {
            const std::lock_guard lock(mutex);
            return aaStrength;
        }

        std::int32_t GetSharpness() const noexcept
        {
            const std::lock_guard lock(mutex);
            return sharpness;
        }

        // Each from the next frame the material is drawn in.
        void SetEnabled(bool on);
        // In percent, in steps of PercentStep up to MostAAStrength or MostSharpness.
        void SetAAStrength(std::int32_t percent);
        void SetSharpness(std::int32_t percent);

    private:
        // With mutex held: builds and attaches the material where it is wanted and not
        // attached or building, or detaches it where it is not wanted.
        void Update();
        void ApplyParameters();

        PromptAtlas& atlas;
        runner::Presentation& presentation;
        mutable std::mutex mutex;
        bool enabled = true;
        std::int32_t aaStrength = DefaultAAStrength;
        std::int32_t sharpness = DefaultSharpness;
        // The atlas's texels' physical address once made, and the material's number.
        std::uint32_t texture = 0;
        std::uint32_t material = 0;
        // The worker building the levels and attaching them.
        std::future<void> work;
        bool building = false;
    };
}
