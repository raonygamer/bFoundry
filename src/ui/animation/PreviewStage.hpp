#pragma once
#include <blackout/FlashClip.hpp>
#include <blackout/MenuDraw.hpp>
#include <blackout/MenuFrame.hpp>
#include <chrono>
#include <vector>

namespace ui
{
    // Arranges an options page around the preview: the two curtains of the opening move apart and darken, and what
    // stands beside the opening moves over with it. Options keep their size and their values their place, so the
    // selector narrows instead. Only the drawn pose changes; the menu itself keeps its own. Used on the game thread.
    class PreviewStage
    {
    public:
        static PreviewStage& instance();

        // whether the page shown wants the preview; the stage opens and closes over a moment
        void request(bool shown)
        {
            m_Wanted = shown;
        }

        bool requested() const
        {
            return m_Wanted;
        }

        // whether the menu stands over the game's world, which the window then shows
        void setWorldBehind(bool behind)
        {
            m_WorldBehind = behind;
        }

        // the page has gone, so nothing is left to close
        void clear();
        // once a menu step, of an options page whose right curtain stands at that depth, whose rows hang from the
        // holder and whose value clips stay where they are
        void bind(const blackout::MenuFrame& frame, int curtainDepth, std::uint32_t holder, std::vector<std::uint32_t> values);
        // around the draw of a menu movie
        void present(const blackout::MenuDraw& draw);
        void restore();
        // how far to the right of its own place a clip of the page is drawn, in stage units
        float offset(std::uint32_t clip) const;

    private:
        using ClipHandle = blackout::movie::ClipHandle;
        using Clock = std::chrono::steady_clock;

        struct Change
        {
            ClipHandle Clip;
            blackout::ClipTransform Transform;
            std::uint32_t Alpha;
        };

        // how far the stage is open, eased
        float openness() const;
        // whether a clip stays while what is around it moves over
        bool stays(std::uint32_t clip) const;
        void arrange(ClipHandle main, float open);
        void keep(ClipHandle clip);
        void move(ClipHandle clip, float distance);
        void narrow(ClipHandle selector, float distance);
        void darken(ClipHandle curtain, float open);

        std::vector<Change> m_Changes;
        std::uint32_t m_Main{}, m_Holder{};
        std::vector<std::uint32_t> m_Values;
        // the opening's edges in stage units: the menu's own, and where they stand once open
        float m_Left{}, m_Right{}, m_OpenLeft{}, m_OpenRight{};
        float m_Inset{}, m_Time{};
        int m_CurtainDepth{};
        bool m_Wanted{}, m_WorldBehind{};
        Clock::time_point m_Last{};
    };
}
