#include <foundry/ui/PageScene.hpp>

#include <foundry/interface/MenuTiming.hpp>

#include <algorithm>
#include <cstdint>

namespace foundry::ui
{
    namespace
    {
        // The most milliseconds of a frame the title screen's boost multiplies, as
        // MenuTiming's.
        constexpr float MostBoosted = 50.f;
    }

    PageScene::PageScene()
    {
        // The game's input reaches it through the front end; the stack's goes on below.
        SetModal(false);
    }

    void PageScene::Play(black::FrontEnd::Sound sound)
    {
        if (black::FrontEnd::PlaySound)
        {
            black::FrontEnd::PlaySound(static_cast<std::uint32_t>(sound));
        }
    }

    float PageScene::MovieMilliseconds(float delta, bool boosted)
    {
        const float elapsed = delta * 1000.f;
        const float played = elapsed * static_cast<float>(interface::MenuTiming::GetSpeed());
        return boosted ? played + static_cast<float>(interface::MenuTiming::TitleBoost) * std::min(elapsed, MostBoosted) : played;
    }
}
