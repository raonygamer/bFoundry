#pragma once

#include <blackout/Export.hpp>

#include <cstdint>
#include <future>
#include <mutex>

namespace brunner
{
    class Presentation;
}

namespace blackout::interface
{
    class PromptAtlas;

    // SMOOTH ICONS: the prompts' artwork drawn filtered at any size. Once the atlas's texture
    // is made, its images are built into a chain of levels on a worker, the largest from the
    // artwork's 128-pixel masks, and attached to the texture as a material, which bRunner
    // draws each pixel of an icon through: the mean of a few taps over the pixel's footprint
    // in the images, at the level their spacing asks for. AA STRENGTH widens or narrows the
    // footprint, 0% sampling the largest level at the pixel's centre; SHARPNESS STRENGTH
    // steepens the masks' partial edges. From any thread.
    class BLACKOUT_API IconFiltering
    {
    public:
        static constexpr std::int32_t PercentStep = 25;
        static constexpr std::int32_t MostAAStrength = 200;
        static constexpr std::int32_t MostSharpness = 100;
        static constexpr std::int32_t DefaultAAStrength = 100;
        static constexpr std::int32_t DefaultSharpness = 0;

        // atlas and presentation outlive it.
        IconFiltering(PromptAtlas& atlas, brunner::Presentation& presentation);
        ~IconFiltering();
        IconFiltering(const IconFiltering&) = delete;
        IconFiltering& operator=(const IconFiltering&) = delete;

        bool enabled() const noexcept
        {
            const std::lock_guard lock(m_Mutex);
            return m_Enabled;
        }

        std::int32_t aaStrength() const noexcept
        {
            const std::lock_guard lock(m_Mutex);
            return m_AAStrength;
        }

        std::int32_t sharpness() const noexcept
        {
            const std::lock_guard lock(m_Mutex);
            return m_Sharpness;
        }

        // Each from the next frame the material is drawn in.
        void setEnabled(bool enabled);
        // In percent, in steps of PercentStep up to MostAAStrength or MostSharpness.
        void setAAStrength(std::int32_t percent);
        void setSharpness(std::int32_t percent);

    private:
        // With m_Mutex held: builds and attaches the material where it is wanted and not
        // attached or building, or detaches it where it is not wanted.
        void update();
        void applyParameters();

        PromptAtlas& m_Atlas;
        brunner::Presentation& m_Presentation;
        mutable std::mutex m_Mutex;
        bool m_Enabled = true;
        std::int32_t m_AAStrength = DefaultAAStrength;
        std::int32_t m_Sharpness = DefaultSharpness;
        // The atlas's texels' physical address once made, and the material's number.
        std::uint32_t m_Texture = 0;
        std::uint32_t m_Material = 0;
        // The worker building the levels and attaching them.
        std::future<void> m_Work;
        bool m_Building = false;
    };
}
