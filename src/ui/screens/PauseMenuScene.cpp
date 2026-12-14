#include <foundry/ui/screens/PauseMenuScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/ConfirmScene.hpp>
#include <foundry/ui/screens/ObjectiveStatusScene.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using options::NativeOption;

        /// Queues the movie's Back action, also used by Continue.
        ///
        /// @param frontEnd Active pause group.
        /// @return Whether the game can dispatch the native after this update.
        bool ResumeMission(FrontEnd& frontEnd)
        {
            return frontEnd.GetRequested().empty() && NativeOption::Queue("ClosePauseMenu");
        }

    }

    std::unique_ptr<PageScene> PauseMenuScene::Make(const std::shared_ptr<Confirmations>& confirmations)
    {
        if (!NativeOption("ClosePauseMenu").Available() || !NativeOption("SetCurrentObjectives").Available())
        {
            return nullptr;
        }
        std::vector<MenuButton> entries;
        entries.reserve(5);
        entries.push_back({ "continue", MenuLabel::GameString("$FE_CONTINUE"), ResumeMission });
        entries.push_back({ "objectives", MenuLabel::GameString("$FE_OBJECTIVESSTATUS"), OpenPage{ std::string(ObjectiveStatusScene::Movie) } });
        entries.push_back({ "restart-mission", MenuLabel::GameString("$FE_RESTARTMISSION"), Confirmations::MissionWarning(confirmations, Movie, "RestartConfirm", "RestartLevel") });
        entries.push_back({ "options", MenuLabel::GameString("$FE_OPTIONS"), OpenPage{ std::string(OptionsMenuScene::PauseMovie) } });
        entries.push_back({ "quit", MenuLabel::GameString("$FE_QUIT"), Confirmations::MissionWarning(confirmations, Movie, "QuitConfirm", "QuitLevel") });
        PauseMenuBuilding event(entries);
        GetRuntime().GetEvents().Publish(event);
        auto design = OptionsMenuScene::Design(options::OptionMenus::Pause, MenuLabel::GameString("$FE_PAUSEMENU"));
        design.Logo = true;
        design.TitleField.Y = HeadingPitch;
        design.TextAnim = MenuTextAnim::None;
        design.Focus = event.Focus;
        for (const auto& button : entries)
        {
            design.Rows.push_back(button.Label);
        }
        return std::unique_ptr<PageScene>(new PauseMenuScene(design, std::move(entries)));
    }

    PauseMenuScene::PauseMenuScene(const MenuPageDesign& design, std::vector<MenuButton> entries) :
        MenuPageScene(design),
        buttons(std::move(entries))
    {
        constexpr float ObjectiveWidth = 272.f;
        const auto section = AddSection(Section::AboveRows);
        auto& tree = GetNodes();
        const auto heading = AddCaption(section, MenuLabel::GameString("$FE_CURRENTOBJECTIVES"), RowTint);
        tree.EditLayout(heading).Margin.Bottom = SectionGap;
        const auto message = tree.Create(section, "message");
        tree.EditLayout(message).Height = scene::Length::Fit();
        tree.EditLayout(message).Minimum.Y = design.RowPitch;
        tree.EditLayout(section).Margin.Bottom = design.RowPitch;
        objective = AddCaption(message, MenuLabel::Literal({}), Shaded, ObjectiveWidth);
        loading = AddCaption(message, MenuLabel::GameString("$FE_LOADING"));
        tree.EditTransform(loading).Visible = false;
    }

    void PauseMenuScene::Prepare(FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        ShowControls(false);
    }

    void PauseMenuScene::FrontEndUpdate(FrontEnd& frontEnd)
    {
        if (!ready)
        {
            if (frontEnd.PageState != FrontEnd::RunningPage)
            {
                return;
            }
            const auto pending = NativeOption::Integer(game::NameHash("FELoadingPauseMenus"));
            if ((pending && *pending == 1) || !NativeOption("SetCurrentObjectives").Call())
            {
                GetNodes().EditTransform(loading).Visible = true;
                TakePointer();
                return;
            }
            GetNodes().Edit<scene::Text>(objective)->Value = NativeOption::Text(game::NameHash("FE_CURRENTOBJECTIVE"));
            GetNodes().EditTransform(loading).Visible = false;
            ShowControls(true);
            ready = true;
        }
        MenuPageScene::FrontEndUpdate(frontEnd);
    }

    bool PauseMenuScene::Confirm(FrontEnd& frontEnd, std::size_t row)
    {
        return row < buttons.size() && Activate(frontEnd, buttons[row]);
    }

    bool PauseMenuScene::GoBack(FrontEnd& frontEnd)
    {
        return ResumeMission(frontEnd);
    }
}
