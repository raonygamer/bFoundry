#include <blackout/interface/MenuTiming.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/apt/NameTable.hpp>
#include <blackout/ui/MenuScript.hpp>

#include <algorithm>
#include <atomic>
#include <limits>

namespace blackout::interface
{
    namespace
    {
        // The title screen's page, whose opening plays at up to six times its speed.
        constexpr std::string_view TitlePage = "PressStart";
        constexpr std::uint32_t TitleBoost = 5;
        constexpr std::uint32_t MostBoosted = 50;
        // The most frames run through at once with animations off.
        constexpr std::uint32_t MostSteps = 150;

        std::atomic<bool> s_Animations = { true };
        std::atomic<std::int32_t> s_Speed = { MenuTiming::LeastSpeed };

        GPointer<apt::CIH> mainClip()
        {
            const GPointer<apt::CIH> root = ui::MenuScript::root();
            return root ? root->child("Main") : nullptr;
        }

        // The length of a frame of the levels' movies, or 0.
        std::uint32_t frameMilliseconds()
        {
            const GPointer<apt::AnimationPool> pool = apt::AnimationPool::current();
            const GPointer<apt::CIH> head = pool && pool->Levels ? *pool->Levels : nullptr;
            const GPointer<apt::CIH> first = head ? GPointer<apt::CIH>(head->Next) : nullptr;
            const GPointer<const apt::Character> character = first ? first->character() : nullptr;
            return character ? character->FrameMilliseconds : 0;
        }
    }

    void MenuTiming::setAnimations(bool playing) noexcept
    {
        s_Animations = playing;
    }

    bool MenuTiming::animations() noexcept
    {
        return s_Animations;
    }

    void MenuTiming::setSpeed(std::int32_t speed) noexcept
    {
        s_Speed = std::clamp(speed, LeastSpeed, MostSpeed);
    }

    std::int32_t MenuTiming::speed() noexcept
    {
        return s_Speed;
    }

    bool MenuTiming::openingPlays()
    {
        const GPointer<apt::CIH> main = mainClip();
        if (!main)
        {
            return false;
        }
        const GPointer<apt::CIH> text = main->child("TextAnim");
        return main->playing() || (text && text->playing());
    }

    bool MenuTiming::playedOut()
    {
        const GPointer<apt::CIH> main = mainClip();
        const GPointer<apt::SpriteInst> data = main ? main->sprite() : nullptr;
        const GPointer<const apt::Character> character = main ? main->character() : nullptr;
        return !data || !character || data->Frame + 1 >= character->Count;
    }

    std::uint32_t MenuTiming::advance(const fixes::layout::FrontEnd& frontEnd, std::uint32_t elapsed, const GFunction<void(std::uint32_t)>& aptAdvance)
    {
        using fixes::layout::FrontEnd;
        if (frontEnd.PageState != FrontEnd::RunningPage || !ui::MenuScript::root())
        {
            m_OpeningDone = false;
            return elapsed;
        }
        if (animations())
        {
            const std::uint64_t scaled = static_cast<std::uint64_t>(elapsed) * static_cast<std::uint64_t>(speed());
            elapsed = static_cast<std::uint32_t>(std::min<std::uint64_t>(scaled, std::numeric_limits<std::uint32_t>::max()));
            if (apt::sameName(frontEnd.page(), TitlePage) && frontEnd.Leaving == 0 && frontEnd.requested().empty() && openingPlays())
            {
                return elapsed + TitleBoost * std::min(elapsed, MostBoosted);
            }
            return elapsed;
        }
        const std::uint32_t frame = frameMilliseconds();
        if (frame == 0 || !aptAdvance)
        {
            return elapsed;
        }
        // Each frame still runs its actions and plays its sounds.
        std::uint32_t steps = 0;
        for (; steps < MostSteps; ++steps)
        {
            if (frontEnd.Leaving == FrontEnd::PlayingOut)
            {
                if (playedOut())
                {
                    break;
                }
            }
            else if (frontEnd.Leaving != 0 || m_OpeningDone || !openingPlays())
            {
                break;
            }
            aptAdvance(frame);
        }
        if (frontEnd.Leaving != 0)
        {
            m_OpeningDone = false;
        }
        else if (!openingPlays())
        {
            m_OpeningDone = true;
        }
        return steps != 0 ? 0 : elapsed;
    }
}
