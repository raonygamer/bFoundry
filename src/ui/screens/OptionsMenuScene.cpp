#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using scene::ButtonPromptBlueprint;

        // What PagePrepare asks of the front end: its second film, looped.
        constexpr std::uint32_t Film = 2;

        // As the movie has it: $FE_OPTIONS in its title field (297.5 across, down to the
        // rows), the rows' labels by the pages they open, and FEMain's options Main and
        // TextAnim, its markers tracing the title and the rows.
        MenuPageDesign GetDesign()
        {
            return {
                .Logo = true,
                .Title = MenuLabel::GameString("$FE_OPTIONS"),
                .TitleField = { 297.5f, 62.8f },
                .Body = std::nullopt,
                .Rows = {
                    MenuLabel::GameString("$FE_CONTROLLERSETUP"),
                    MenuLabel::GameString("$FE_SOUNDSETUP"),
                    MenuLabel::GameString("$FE_PICTURESETUP"),
                    MenuLabel::GameString("$FE_PLAYERPROFILE"),
                },
                .Focus = 0,
                .TextAnim = MenuTextAnim::Options,
                .MarkersTraceTitle = true,
                .LeftRuler = scene::RulerType::RollingBar,
                .Rulers = MenuRulers::Options,
                .Prompts = {
                    { ButtonPromptBlueprint::Select({}), MenuLabel::GameString("$FE_SELECT") },
                    { ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") },
                    { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") },
                },
            };
        }
    }

    std::unique_ptr<PageScene> OptionsMenuScene::Make()
    {
        return std::make_unique<OptionsMenuScene>();
    }

    OptionsMenuScene::OptionsMenuScene() :
        MenuPageScene(GetDesign())
    {
    }

    void OptionsMenuScene::Prepare(FrontEnd& frontEnd)
    {
        if (black::FrontEndState* const state = black::FrontEndState::Get())
        {
            state->Film = Film;
            state->LoopFilm = 1;
        }
        MenuPageScene::Prepare(frontEnd);
    }

    bool OptionsMenuScene::Confirm(FrontEnd& frontEnd, std::size_t row)
    {
        if (row >= Pages.size())
        {
            return false;
        }
        Logger::Info("ui: options: -> {}", Pages[row]);
        return frontEnd.Open(Pages[row]);
    }

    bool OptionsMenuScene::GoBack(FrontEnd& frontEnd)
    {
        const GPointer<const char> zero = NativeParameters(frontEnd);
        if (!zero || !black::FrontEnd::StartAutosaveSettings)
        {
            return false;
        }
        Logger::Info("ui: options: back");
        black::FrontEnd::StartAutosaveSettings(zero);
        return true;
    }
}
