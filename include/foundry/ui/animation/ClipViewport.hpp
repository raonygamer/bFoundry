#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>

#include <unordered_map>

namespace foundry::ui::animation
{
    // A list's window over its rows, for the draws between the movies' frames: a row's clips
    // are shown as their drawn place is in it, and what the layout aligns them by across is
    // kept out of their motion. In the rows' parent's space. One is in use at a time, the
    // last bound; on the title's thread.
    class FOUNDRY_API ClipViewport
    {
    public:
        struct Range
        {
            float First = 0.f, Last = 0.f;

            bool contains(float y) const noexcept;
        };

        struct Part
        {
            bjit::guest::Address Data = 0;
            Range Window;
            // How far across the layout aligns the clip's content.
            float ContentX = 0.f;
        };

        ClipViewport() = default;
        ClipViewport(const ClipViewport&) = delete;
        ClipViewport& operator=(const ClipViewport&) = delete;
        ~ClipViewport();

        // Makes it the one in use, over the clips of holder.
        void bind(GPointer<apt::CIH> holder);
        // Puts clip in range, its content aligned by contentX: whether it is in it now.
        bool place(GPointer<apt::CIH> clip, Range range, float contentX = 0.f);

        // Where clip is a part of the one in use, its part.
        static const Part* find(GPointer<const apt::CIH> clip) noexcept;

    private:
        static ClipViewport* s_Active;

        GPointer<apt::CIH> m_Holder;
        std::unordered_map<bjit::guest::Address, Part> m_Parts;
    };
}
