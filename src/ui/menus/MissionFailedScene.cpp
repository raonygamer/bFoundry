#include <foundry/ui/menus/MissionFailedScene.hpp>

#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie, in InGameOn.bin.
        constexpr std::string_view MovieName = "missionfailed";
        constexpr std::string_view AllowContinue = "FE_LevelAllowContinue";
        // Main's frames whose scripts call the page's ScreenShake and SetupButtons.
        constexpr std::uint32_t ShakeFrame = 39;
        constexpr std::uint32_t ButtonsFrame = 60;
    }

    MissionFailedScene::MissionFailedScene(PageScripts& scripts, Confirmation& confirmation) :
        MenuScene(scripts, std::string(MovieName)),
        m_Confirmation(confirmation)
    {
        clip().onFrame(std::string(Main), ShakeFrame, [this]
        {
            this->scripts().call("Shake");
        });
        clip().onFrame(std::string(Main), ButtonsFrame, [this]
        {
            setUpButtons();
        });
    }

    void MissionFailedScene::prepare()
    {
        m_Continue = &addButton("Main.Continue");
        m_Restart = &addButton("Main.Restart");
        m_Quit = &addButton("Main.Quit");
        const std::optional<PageScripts::Value> allowed = scripts().variable(AllowContinue);
        const auto* const flag = allowed ? std::get_if<std::int32_t>(&*allowed) : nullptr;
        if (flag && *flag != 0)
        {
            clip().setVisible("Main.Continue.Continue_Disabled", false);
            setFocus(*m_Continue);
            m_Continue->Up = m_Quit;
            m_Continue->Down = m_Restart;
            m_Restart->Up = m_Continue;
            m_Restart->Down = m_Quit;
            m_Quit->Up = m_Restart;
            m_Quit->Down = m_Continue;
        }
        else
        {
            clip().setVisible("Main.Continue.Continue", false);
            setFocus(*m_Restart);
            m_Restart->Up = m_Quit;
            m_Restart->Down = m_Quit;
            m_Quit->Up = m_Restart;
            m_Quit->Down = m_Restart;
        }
    }

    void MissionFailedScene::setUpButtons()
    {
        if (!m_Continue)
        {
            return;
        }
        m_Continue->SelectNative = "ContinueMission";
        const auto confirm = [this](std::string yes, std::string_view setup)
        {
            ConfirmWarningScene::ask(scripts(), m_Confirmation, { .YesNative = std::move(yes), .Yes = {}, .NoPage = std::string(Movie) }, setup);
        };
        m_Restart->SelectFunction = [confirm]
        {
            confirm("RestartMission", "RestartConfirm");
        };
        m_Quit->SelectFunction = [confirm]
        {
            confirm("QuitFromMissionFailed", "QuitConfirm");
        };
    }
}
