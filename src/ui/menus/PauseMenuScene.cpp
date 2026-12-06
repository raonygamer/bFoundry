#include <foundry/ui/menus/PauseMenuScene.hpp>

#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <array>
#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie, in InGameOn.bin.
        constexpr std::string_view MovieName = "pausemenu";
        constexpr std::string_view Close = "ClosePauseMenu";
        constexpr std::string_view Loading = "FELoadingPauseMenus";
        constexpr std::string_view LoadingMessage = "Main.LoadingMessage";
        // What hides with the selector while the message shows.
        constexpr std::array<std::string_view, 3> Hidden = { "Main.SelectPrompt", "Main.ConfirmPrompt", "Main.BackPrompt" };
        // Main's frame where its script stops it open, and plays the selector in once the
        // menus have loaded.
        constexpr std::uint32_t OpenFrame = 29;
    }

    PauseMenuScene::PauseMenuScene(PageScripts& scripts, Confirmation& confirmation) :
        MenuScene(scripts, std::string(MovieName)),
        m_Confirmation(confirmation)
    {
        // The script branches, which the clip does not run: the selector is the scene's own.
        clip().onFrame(std::string(Main), OpenFrame, [this]
        {
            clip().stop(Main);
        });
    }

    void PauseMenuScene::prepare()
    {
        Button& resume = addButton("Main.Continue");
        Button& objectives = addButton("Main.Objectives");
        Button& restart = addButton("Main.Restart");
        Button& options = addButton("Main.Options");
        Button& quit = addButton("Main.Quit");
        setFocus(resume);
        setBackNative(std::string(Close));
        const std::array<Button*, 5> ring = { &resume, &objectives, &restart, &options, &quit };
        for (std::size_t index = 0; index < ring.size(); ++index)
        {
            ring[index]->Down = ring[(index + 1) % ring.size()];
            ring[index]->Up = ring[(index + ring.size() - 1) % ring.size()];
        }
        resume.SelectNative = std::string(Close);
        objectives.SelectPage = "PauseMenuObjectives";
        options.SelectPage = onXbox() ? "PauseMenuOptionXbox" : "PauseMenuOption";
        const auto confirm = [this](std::string yes, std::string_view setup)
        {
            ConfirmWarningScene::ask(scripts(), m_Confirmation, { .YesNative = std::move(yes), .Yes = {}, .NoPage = std::string(Movie) }, setup);
        };
        restart.SelectFunction = [confirm]
        {
            confirm("RestartLevel", "RestartConfirm");
        };
        quit.SelectFunction = [confirm]
        {
            confirm("QuitLevel", "QuitConfirm");
        };

        scripts().call("SetCurrentObjectives");
        const std::optional<PageScripts::Value> loading = scripts().variable(Loading);
        const auto* const flag = loading ? std::get_if<std::int32_t>(&*loading) : nullptr;
        showLoading(flag && *flag == 1);
    }

    void PauseMenuScene::frontEndUpdate(fixes::layout::FrontEnd& frontEnd)
    {
        MenuScene::frontEndUpdate(frontEnd);
        // The game hides it as it has loaded them (0x1209A4), as it clears the flag.
        if (m_Loading)
        {
            const std::optional<PageScripts::Value> loading = scripts().variable(Loading);
            const auto* const flag = loading ? std::get_if<std::int32_t>(&*loading) : nullptr;
            if (!flag || *flag != 1)
            {
                showLoading(false);
            }
        }
    }

    void PauseMenuScene::showLoading(bool shown)
    {
        m_Loading = shown;
        clip().setVisible(LoadingMessage, shown);
        for (const std::string_view path : Hidden)
        {
            clip().setVisible(path, !shown);
        }
        showSelector(!shown);
    }
}
