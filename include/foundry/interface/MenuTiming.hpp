#pragma once

#include <foundry/Export.hpp>

#include <foundry/fixes/FrontEndLayout.hpp>

#include <foundry/GFunction.hpp>

#include <cstdint>

namespace foundry::interface
{
    // How fast the menus' movies play, as the interface's settings ask: the title screen's
    // opening sped up, every animation at a multiple of its speed, or none at all, each
    // page's opening and closing run through at once with their actions and sounds. On
    // the title's thread, from the front end's update, before Apt advances.
    class FOUNDRY_API MenuTiming
    {
    public:
        static constexpr std::int32_t LeastSpeed = 1;
        static constexpr std::int32_t MostSpeed = 5;
        // The title screen's opening plays at up to this many times more.
        static constexpr std::uint32_t TitleBoost = 5;
        // The most frames run through at once with animations off.
        static constexpr std::uint32_t MostSteps = 150;

        static void setAnimations(bool playing) noexcept;
        static bool animations() noexcept;
        static void setSpeed(std::int32_t speed) noexcept;
        static std::int32_t speed() noexcept;

        // The milliseconds Apt is to advance by, for the elapsed that passed; with
        // animations off, advances it through the page's opening or closing first.
        std::uint32_t advance(const fixes::layout::FrontEnd& frontEnd, std::uint32_t elapsed, const GFunction<void(std::uint32_t)>& aptAdvance);

    private:
        // Whether the page's opening plays: its Main, or Main's TextAnim.
        static bool openingPlays();
        // Whether a page that goes out has played out.
        static bool playedOut();

        bool m_OpeningDone = false;
    };
}
