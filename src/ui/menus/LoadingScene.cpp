#include <foundry/ui/menus/LoadingScene.hpp>

#include <foundry/ui/widgets/MovieClip.hpp>
#include <foundry/ui/widgets/Widget.hpp>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie, in Loading.bin.
        constexpr std::string_view MovieName = "loading_screen";
        // The frame whose script goes back to the frame labelled LoopLabel: the casings keep
        // falling from there on.
        constexpr std::uint32_t LoopEnd = 69;
        constexpr std::string_view LoopLabel = "loop";
        // The movie's stage, centred in the 4:3 area as the front end shows it.
        constexpr scene::Point Stage = { 640.f, 480.f };
    }

    LoadingScene::LoadingScene()
    {
        setModal(false);
        widgets::Widget& stage = root().addChild("stage").place({ 0.5f, 0.5f }, Stage);
        m_Clip = &stage.addComponent<widgets::MovieClip>(std::string(MovieName));
        if (const std::optional<std::uint32_t> loop = m_Clip->frameOf(LoopLabel))
        {
            m_Clip->loop(LoopEnd, *loop);
        }
    }

    bool LoadingScene::ready() const noexcept
    {
        return m_Clip && m_Clip->loaded();
    }
}
