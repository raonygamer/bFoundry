#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/ui/animation/MenuFrame.hpp>

#include <blackout/GPointer.hpp>

#include <chrono>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace blackout::ui::animation
{
    // Widens the opening of a pause menu options page to preview the settings on the game's
    // own world: the two curtains move apart and darken, and what stands beside the opening
    // moves over with it. The options keep their size and their values their place, so the
    // selector narrows instead. While one page gives way to another the curtains stand still
    // and only the options slide. Only the drawn pose changes: the menu keeps its own, put
    // back once the movie is drawn. On the title's thread.
    class BLACKOUT_API PreviewStage
    {
    public:
        // Whether the page shown wants the window; it opens over the paused world only, over
        // a moment.
        void request(bool shown) noexcept
        {
            m_Wanted = shown && m_WorldBehind;
        }

        // Whether the menu stands over the paused game's world, which the window shows.
        void setWorldBehind(bool behind) noexcept
        {
            m_WorldBehind = behind;
            m_Wanted = m_Wanted && behind;
        }

        // The page has gone, so nothing is left to close.
        void clear() noexcept;

        // The menu leaves for a page without the window: it closes over the page going,
        // which keeps its own curtains.
        void close() noexcept
        {
            m_Wanted = m_Held = false;
        }

        // Each time the movie advances, for an options page whose right curtain stands at
        // curtainDepth in Main, whose rows hang from holder, and whose values stay where
        // they are.
        void bind(const MenuFrame& frame, std::int32_t curtainDepth, GPointer<apt::CIH> holder, std::vector<bjit::Address> values);
        // Before the menus' movie in root is drawn: poses the page as the window opens.
        void present(GPointer<apt::CIH> root);
        // Once it is drawn: the page's own pose again.
        void restore();
        // How far right of its own place clip is drawn, in stage units.
        float offset(GPointer<const apt::CIH> clip) const noexcept;

    private:
        using Clock = std::chrono::steady_clock;

        // Where the two curtains stand across their page.
        struct Curtains
        {
            float Left = 0.f, Right = 0.f;

            bool closeTo(const Curtains& other, float within) const noexcept;
        };

        struct Page
        {
            GPointer<apt::CIH> Main, Left, Right;
        };

        struct Change
        {
            GPointer<apt::CIH> Clip;
            apt::Matrix Matrix;
            std::uint32_t Alpha;
        };

        // How far the stage is open, eased.
        float openness() const noexcept;
        // Whether a clip stays while what is around it moves over.
        bool stays(bjit::Address clip) const noexcept;
        // The bound page among the movie's clips or, while the curtains are held, the page
        // about to be bound.
        Page find(GPointer<apt::CIH> root) const;
        // Follows how the page's own curtains stand, learning their resting place and
        // deciding whether to hold them.
        void hold(const Curtains& pose, bool bound, float seconds);
        void arrange(const Page& page, const Curtains& curtains, float open);
        void keep(GPointer<apt::CIH> clip);
        void move(GPointer<apt::CIH> clip, float distance);
        void narrow(GPointer<apt::CIH> selector, float distance);
        void darken(GPointer<apt::CIH> curtain, float open);
        const Curtains* rest() const;

        std::vector<Change> m_Changes;
        GPointer<apt::CIH> m_Main;
        GPointer<apt::CIH> m_Holder;
        std::vector<bjit::Address> m_Values;
        // From a curtain's own place, scaled by its page, to the edge of the opening, in
        // stage units.
        float m_LeftEdge = 0.f, m_RightEdge = 0.f;
        float m_Inset = 0.f;
        float m_Time = 0.f;
        // How far what stands beside the opening was last drawn from its own place, in
        // stage units.
        float m_Shift = 0.f;
        // Where the curtains of each layout, by the depth of the right one, stand once a
        // page has settled.
        std::unordered_map<std::int32_t, Curtains> m_Rests;
        Curtains m_Seen;
        float m_Still = 0.f;
        float m_Unwanted = 0.f;
        std::int32_t m_CurtainDepth = 0;
        bool m_Wanted = false;
        bool m_WorldBehind = false;
        bool m_Held = false;
        Clock::time_point m_Last;
    };
}
