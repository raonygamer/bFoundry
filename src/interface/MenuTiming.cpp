#include <foundry/interface/MenuTiming.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/apt/NameTable.hpp>
#include <foundry/ui/MenuScript.hpp>

#include <algorithm>
#include <atomic>
#include <limits>

namespace foundry::interface
{
    /// Playback settings and access to the active Apt timelines.
    namespace
    {
        /// The title screen's page, whose opening plays at up to six times its speed.
        constexpr std::string_view TitlePage = "PressStart";
        /// Maximum scaled milliseconds per update eligible for the title opening bonus.
        constexpr std::uint32_t MostBoosted = 50;

        std::atomic<bool> Animations = { true }; ///< Shared selection of animated or fast-forwarded transitions.
        /// Shared playback multiplier before any title opening bonus.
        std::atomic<std::int32_t> Speed = { MenuTiming::LeastSpeed };

        /// Looks up Main under the current menu root.
        ///
        /// @return Borrowed clip, null without the menu or its Main child.
        GPointer<apt::CIH> GetMainClip()
        {
            const GPointer<apt::CIH> root = ui::MenuScript::GetRoot();
            return root ? root->Child("Main") : nullptr;
        }

        /// Reads the first movie's authored frame interval.
        ///
        /// @return Milliseconds per frame, or zero when that movie has no character.
        std::uint32_t GetFrameMilliseconds()
        {
            const GPointer<apt::AnimationPool> pool = apt::AnimationPool::GetCurrent();
            const GPointer<apt::CIH> head = pool && pool->Levels ? *pool->Levels : nullptr;
            const GPointer<apt::CIH> first = head ? GPointer<apt::CIH>(head->Next) : nullptr;
            const GPointer<const apt::Character> character = first ? first->GetCharacter() : nullptr;
            return character ? character->FrameMilliseconds : 0;
        }
    }

    void MenuTiming::SetAnimations(bool playing) noexcept
    {
        Animations = playing;
    }

    bool MenuTiming::HasAnimations() noexcept
    {
        return Animations;
    }

    void MenuTiming::SetSpeed(std::int32_t speed) noexcept
    {
        Speed = std::clamp(speed, LeastSpeed, MostSpeed);
    }

    std::int32_t MenuTiming::GetSpeed() noexcept
    {
        return Speed;
    }

    std::int32_t MenuTiming::GetFadeSpeed() noexcept
    {
        return HasAnimations() ? GetSpeed() : MostSpeed;
    }

    bool MenuTiming::OpeningPlays()
    {
        const GPointer<apt::CIH> main = GetMainClip();
        if (!main)
        {
            return false;
        }
        const GPointer<apt::CIH> text = main->Child("TextAnim");
        return main->IsPlaying() || (text && text->IsPlaying());
    }

    bool MenuTiming::IsPlayedOut()
    {
        const GPointer<apt::CIH> main = GetMainClip();
        const GPointer<apt::SpriteInst> data = main ? main->GetSprite() : nullptr;
        const GPointer<const apt::Character> character = main ? main->GetCharacter() : nullptr;
        return !data || !character || data->Frame + 1 >= character->Count;
    }

    std::uint32_t MenuTiming::Advance(const black::FrontEnd& frontEnd, std::uint32_t elapsed, const GFunction<void(std::uint32_t)>& aptAdvance)
    {
        using black::FrontEnd;
        if (frontEnd.PageState != FrontEnd::RunningPage || !ui::MenuScript::GetRoot())
        {
            openingDone = false;
            return elapsed;
        }
        if (HasAnimations())
        {
            const std::uint64_t scaled = static_cast<std::uint64_t>(elapsed) * static_cast<std::uint64_t>(GetSpeed());
            elapsed = static_cast<std::uint32_t>(std::min<std::uint64_t>(scaled, std::numeric_limits<std::uint32_t>::max()));
            if (apt::SameName(frontEnd.GetPage(), TitlePage) && frontEnd.Leaving == 0 && frontEnd.GetRequested().empty() && OpeningPlays())
            {
                return elapsed + TitleBoost * std::min(elapsed, MostBoosted);
            }
            return elapsed;
        }
        const std::uint32_t frame = GetFrameMilliseconds();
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
                if (IsPlayedOut())
                {
                    break;
                }
            }
            else if (frontEnd.Leaving != 0 || openingDone || !OpeningPlays())
            {
                break;
            }
            aptAdvance(frame);
        }
        if (frontEnd.Leaving != 0)
        {
            openingDone = false;
        }
        else if (!OpeningPlays())
        {
            openingDone = true;
        }
        return steps != 0 ? 0 : elapsed;
    }
}
