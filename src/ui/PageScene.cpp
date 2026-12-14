#include <foundry/ui/PageScene.hpp>

#include <foundry/interface/MenuTiming.hpp>

#include <algorithm>
#include <cstdint>
#include <utility>

namespace foundry::ui
{
    namespace
    {
        /// Maximum elapsed milliseconds per frame receiving the title opening boost, matching MenuTiming.
        constexpr float MostBoosted = 50.f;
    }

    PageScene::PageScene()
    {
        // The game's input reaches it through the front end; the stack's goes on below.
        SetModal(false);
    }

    void PageScene::SamplePointer(scene::SceneInput& input)
    {
        const auto position = input.GetPointer();
        if (!position || !input.IsKeyboard() || nextScene)
        {
            pointer.reset();
            return;
        }
        if (input.IsClicked() || input.GetWheel() || input.IsPointerMoved())
        {
            pointer = Pointer{ *position, input.GetWheel(), input.IsClicked() };
        }
        input.ConsumePointer();
    }

    std::optional<PageScene::Pointer> PageScene::TakePointer()
    {
        return std::exchange(pointer, std::nullopt);
    }

    bool PageScene::Follow(std::unique_ptr<PageScene> replacement)
    {
        if (!replacement || nextScene)
        {
            return false;
        }
        nextScene = std::move(replacement);
        playingOut = Release();
        return true;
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
