#include <foundry/ui/menus/TitleMenuScene.hpp>

#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <runner/Presentation.hpp>

#include <vector>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's names for the movies, in FEMain.bin.
        constexpr std::string_view ContinueName = "blacktitlemenu";
        constexpr std::string_view StartName = "blacktitlemenu2";
        constexpr std::string_view Rows = "Main.TextAnim";
        // What PagePrepare asks of the front end: its second film, looped, and the attract
        // mode.
        constexpr std::int32_t Film = 2;
        // QUIT: a copy of the last row under it, by the rows' pitch, above the movie's own
        // depths, showing FE_QUIT.
        constexpr std::string_view QuitName = "QuitButton";
        constexpr std::uint32_t QuitDepth = 100;
        constexpr float RowPitch = 25.f;
        constexpr std::string_view QuitText = "$FE_QUIT";
        // FE_QUIT, "quit", and "are you sure you want to quit?".
        constexpr std::uint32_t QuitTitle = 0x4A8272D7;
        constexpr std::uint32_t QuitMessage = 0x50756353;

        std::string row(std::string_view name)
        {
            return std::string(Rows) + "." + std::string(name);
        }
    }

    TitleMenuScene::TitleMenuScene(PageScripts& scripts, Kind kind, Confirmation& confirmation, runner::Presentation* presentation) :
        MenuScene(scripts, std::string(kind == Kind::Continue ? ContinueName : StartName)),
        m_Kind(kind),
        m_Confirmation(confirmation),
        m_Presentation(presentation)
    {
    }

    void TitleMenuScene::askQuit()
    {
        runner::Presentation* const presentation = m_Presentation;
        const Confirmation quit = {
            .YesNative = {},
            .Yes = [presentation]
        {
            presentation->requestExit();
        },
            .NoPage = std::string(m_Kind == Kind::Continue ? ContinueMovie : StartMovie),
            .FrontEndSounds = true,
        };
        if (scripts().open(ConfirmWarningScene::Movie))
        {
            m_Confirmation = quit;
            ConfirmWarningScene::setTexts(QuitTitle, QuitMessage);
        }
    }

    void TitleMenuScene::prepare()
    {
        const std::string options = onXbox() ? "OptionsMenuXbox" : "OptionsMenu";
        std::vector<Button*> rows;
        if (m_Kind == Kind::Continue)
        {
            rows.push_back(&addButton(row("continuemission_text")));
            rows.back()->SelectPage = "MissionModeSelect";
            rows.push_back(&addButton(row("options_text")));
            rows.back()->SelectPage = options;
            rows.push_back(&addButton(row("operatorprofile_text")));
            rows.back()->SelectPage = "OperatorProfile";
        }
        else
        {
            rows.push_back(&addButton(row("startmission_text")));
            rows.back()->SelectPage = "Difficulty";
            rows.push_back(&addButton(row("options_text")));
            rows.back()->SelectPage = options;
        }
        setFocus(*rows.front());

        const std::string last = rows.back()->Clip;
        const std::string quit = row(QuitName);
        if (m_Presentation && clip().duplicate(last, std::string(QuitName), QuitDepth))
        {
            clip().setVariable(quit, std::string(QuitText));
            clip().follow(quit, last, { 0.f, RowPitch });
            rows.push_back(&addButton(quit));
            rows.back()->SelectFunction = [this]
            {
                askQuit();
            };
            setBackFunction([this]
            {
                askQuit();
            });
        }
        // The rows go round, up and down.
        for (std::size_t index = 0; index < rows.size(); ++index)
        {
            rows[index]->Down = rows[(index + 1) % rows.size()];
            rows[index]->Up = rows[(index + rows.size() - 1) % rows.size()];
        }

        scripts().setVariable("FECurrentFmv", Film);
        scripts().setVariable("FELoopFmv", 1);
        scripts().setVariable("FEAllowAttractMode", 1);
    }
}
