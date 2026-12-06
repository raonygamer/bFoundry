#include <foundry/ui/menus/LoadingScene.hpp>

#include <foundry/ui/widgets/MovieClip.hpp>
#include <foundry/ui/widgets/Widget.hpp>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie, in Loading.bin.
        constexpr std::string_view MovieName = "loading_screen";
        // The movie's stage, centred in the 4:3 area as the front end shows it.
        constexpr scene::Point Stage = { 640.f, 480.f };
    }

    LoadingScene::LoadingScene()
    {
        setModal(false);
        widgets::Widget& stage = root().addChild("stage").place({ 0.5f, 0.5f }, Stage);
        // Its frame 69's script goes back to "loop", which MovieClip runs.
        m_Clip = &stage.addComponent<widgets::MovieClip>(std::string(MovieName));
    }

    bool LoadingScene::ready() const noexcept
    {
        return m_Clip && m_Clip->loaded();
    }
}
