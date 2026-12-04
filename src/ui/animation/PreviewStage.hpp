#pragma once
#include <blackout/FlashClip.hpp>
#include <blackout/MenuDraw.hpp>
#include <blackout/MenuFrame.hpp>
#include <chrono>
#include <optional>
#include <unordered_map>
#include <vector>

namespace ui
{
    // Widens the opening of a pause menu options page to preview the settings on the game's own world: the two
    // curtains move apart and darken, and what stands beside the opening moves over with it. Options keep their size
    // and their values their place, so the selector narrows instead. While one page gives way to another the curtains
    // stand still and only the options slide. Only the drawn pose changes; the menu itself keeps its own. Used on the
    // game thread.
    class PreviewStage
    {
    public:
        static PreviewStage& instance();

        // whether the page shown wants the window; it opens over the paused world only, over a moment
        void request(bool shown)
        {
            m_Wanted = shown && m_WorldBehind;
        }

        bool requested() const
        {
            return m_Wanted;
        }

        // whether the menu stands over the paused game's world, which the window shows
        void setWorldBehind(bool behind)
        {
            m_WorldBehind = behind;
            m_Wanted = m_Wanted && behind;
        }

        bool worldBehind() const
        {
            return m_WorldBehind;
        }

        // the page has gone, so nothing is left to close
        void clear();

        // the menu leaves for a page without the window: it closes over the page going, which keeps its own curtains
        void close()
        {
            m_Wanted = m_Held = false;
        }

        // once a menu step, of an options page whose right curtain stands at that depth, whose rows hang from the holder
        // and whose value clips stay where they are
        void bind(const blackout::MenuFrame& frame, int curtainDepth, std::uint32_t holder, std::vector<std::uint32_t> values);
        // around the draw of a menu movie
        void present(const blackout::MenuDraw& draw);
        void restore();
        // how far to the right of its own place a clip of the page is drawn, in stage units
        float offset(std::uint32_t clip) const;

    private:
        using ClipHandle = blackout::movie::ClipHandle;
        using Clock = std::chrono::steady_clock;

        // where the two curtains stand across their page
        struct Curtains
        {
            float Left, Right;
            bool closeTo(const Curtains& other, float within) const;
        };

        struct Page
        {
            ClipHandle Main, Left, Right;
        };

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
        // the bound page among the movie's clips or, while the curtains are held, the page about to be bound
        Page find(ClipHandle root) const;
        // follows how the page's own curtains stand, learning their resting place and deciding whether to hold them
        void hold(const Curtains& pose, bool bound, float seconds);
        void arrange(const Page& page, const Curtains& base, float open);
        void keep(ClipHandle clip);
        void move(ClipHandle clip, float distance);
        void narrow(ClipHandle selector, float distance);
        void darken(ClipHandle curtain, float open);

        std::vector<Change> m_Changes;
        std::uint32_t m_Main{}, m_Holder{};
        std::vector<std::uint32_t> m_Values;
        // from a curtain's own place, scaled by its page, to the edge of the opening in stage units
        float m_LeftEdge{}, m_RightEdge{};
        float m_Inset{}, m_Time{};
        // how far what stands beside the opening was last drawn from its own place, in stage units
        float m_Shift{};
        // where the curtains of each layout, by the depth of the right one, stand once a page has settled
        std::unordered_map<int, Curtains> m_Rests;
        const Curtains* rest() const;
        Curtains m_Seen{};
        float m_Still{}, m_Unwanted{};
        int m_CurtainDepth{};
        bool m_Wanted{}, m_WorldBehind{}, m_Held{};
        Clock::time_point m_Last{};
    };
}
