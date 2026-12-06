#include <foundry/ui/menus/PressStartScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie, in FEMain.bin.
        constexpr std::string_view MovieName = "pressstart";
        constexpr std::string_view Selector = "Main.ButtonSelector";
        constexpr std::string_view StartButton = "Main.PressStart";
        // Main's frame where its opening ends, whose script gives the press its action.
        constexpr std::uint32_t Opened = 124;
        // What PagePrepare asks of the front end: its second film, looped, and the attract
        // mode.
        constexpr std::int32_t Film = 2;
    }

    PressStartScene::PressStartScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
        setOpeningBoost(static_cast<float>(interface::MenuTiming::TitleBoost));
        clip().onFrame(std::string(Main), Opened, [this]
        {
            opened();
        });
    }

    void PressStartScene::prepare()
    {
        m_Button = &addButton(std::string(StartButton));
        setFocus(*m_Button);
        scripts().setVariable("FECurrentFmv", Film);
        scripts().setVariable("FELoopFmv", 1);
        scripts().setVariable("FEAllowAttractMode", 1);
    }

    void PressStartScene::opened()
    {
        clip().play(Selector);
        if (m_Button && onXbox())
        {
            m_Button->SelectNative = "StartBootCheckProfile";
        }
        else if (m_Button)
        {
            m_Button->SelectPage = "IntroCredits";
        }
        if (!scripts().call("ListenForPlayer", { "0" }))
        {
            Logger::warn("ui: PressStart: ListenForPlayer not registered");
        }
        clip().stop(Main);
    }
}
