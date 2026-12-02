#pragma once
#include <blackout/FlashClip.hpp>
#include <unordered_map>

namespace ui
{
    // Coordinates are in the row's parent space. The simulation and draw pass
    // use the same window, even when they are presenting different poses.
    class ClipViewport
    {
        using Clip = blackout::movie::ClipHandle;

    public:
        struct Range
        {
            float First, Last;
            bool contains(float y) const;
        };

        ClipViewport() = default;
        ClipViewport(ClipViewport&&) = default;
        ClipViewport& operator=(ClipViewport&&) = default;
        ~ClipViewport();
        void bind(Clip holder);
        bool place(Clip clip, Range range);
        static const Range* find(Clip clip);

    private:
        struct Part
        {
            std::uint32_t Data;
            Range Window;
        };

        static ClipViewport* s_Active;
        Clip m_Holder;
        std::unordered_map<std::uint32_t, Part> m_Parts;
    };
}
