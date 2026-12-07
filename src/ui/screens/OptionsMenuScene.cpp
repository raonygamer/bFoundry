#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>

namespace foundry::ui::screens
{
    namespace
    {
        using fixes::layout::FrontEnd;
        using scene::ButtonPromptBlueprint;

        // What PagePrepare asks of the front end: its second film, looped.
        constexpr std::uint32_t Film = 2;

        // As the movie has it: $FE_OPTIONS in its title field (297.5 across, down to the
        // rows), the rows' labels by the pages they open, and FEMain's options Main and
        // TextAnim, its markers tracing the title and the rows.
        MenuPageDesign design()
        {
            return {
                .Logo = true,
                .Title = MenuLabel::gameString("$FE_OPTIONS"),
                .TitleField = { 297.5f, 62.8f },
                .Body = std::nullopt,
                .Rows = {
                    MenuLabel::gameString("$FE_CONTROLLERSETUP"),
                    MenuLabel::gameString("$FE_SOUNDSETUP"),
                    MenuLabel::gameString("$FE_PICTURESETUP"),
                    MenuLabel::gameString("$FE_PLAYERPROFILE"),
                },
                .Focus = 0,
                .TextAnim = MenuTextAnim::Options,
                .MarkersTraceTitle = true,
                .LeftRuler = scene::RulerType::RollingBar,
                .Rulers = MenuRulers::Options,
                .Prompts = {
                    { ButtonPromptBlueprint::select({}), MenuLabel::gameString("$FE_SELECT") },
                    { ButtonPromptBlueprint::confirm({}), MenuLabel::gameString("$FE_CONFIRM") },
                    { ButtonPromptBlueprint::back({}), MenuLabel::gameString("$FE_BACK") },
                },
            };
        }
    }

    std::unique_ptr<PageScene> OptionsMenuScene::make()
    {
        return std::make_unique<OptionsMenuScene>();
    }

    OptionsMenuScene::OptionsMenuScene() :
        MenuPageScene(design())
    {
    }

    void OptionsMenuScene::prepare(FrontEnd& frontEnd)
    {
        if (fixes::layout::FrontEndState* const state = fixes::layout::FrontEndState::current())
        {
            state->Film = Film;
            state->LoopFilm = 1;
        }
        MenuPageScene::prepare(frontEnd);
    }

    bool OptionsMenuScene::confirm(FrontEnd& frontEnd, std::size_t row)
    {
        if (row >= Pages.size())
        {
            return false;
        }
        Logger::info("ui: options: -> {}", Pages[row]);
        return frontEnd.open(Pages[row]);
    }

    bool OptionsMenuScene::goBack(FrontEnd& frontEnd)
    {
        const GPointer<const char> zero = nativeParameters(frontEnd);
        if (!zero || !black::FrontEnd::StartAutosaveSettings)
        {
            return false;
        }
        Logger::info("ui: options: back");
        black::FrontEnd::StartAutosaveSettings(zero);
        return true;
    }
}
