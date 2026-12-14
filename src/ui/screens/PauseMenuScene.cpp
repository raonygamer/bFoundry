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

        /// Builds one of the two checkpoint warnings with the game's own title and question.
        ///
        /// @note PauseMenu's GoToRestartConfirm and GoToQuitConfirm pair the warning with a Yes native and
        ///       PauseMenu as the No destination. SetupConfirmWarning writes both wide strings at 0x11A660.
        /// @param confirmations Destination of the request consumed by ConfirmScene.
        /// @param warning Argument to SetupConfirmWarning.
        /// @param action Mission native to dispatch only on Yes.
        /// @return Handler for the corresponding menu button.
        MenuCallback Ask(const std::shared_ptr<Confirmations>& confirmations, std::string warning, std::string action)
        {
            return [confirmations, warning = std::move(warning), action = std::move(action)](FrontEnd& frontEnd)
            {
                if (!NativeOption(action).Available() || !NativeOption("SetupConfirmWarning").Call(warning))
                {
                    return false;
                }
                auto title = NativeOption::Text(game::NameHash("FE_CONFIRMTITLE"));
                auto question = NativeOption::Text(game::NameHash("FE_CONFIRMMESSAGE"));
                if (title.empty() || question.empty() || !frontEnd.Open(ConfirmScene::Page))
                {
                    return false;
                }
                confirmations->Ask({
                    .Title = MenuLabel::Literal(std::move(title)),
                    .Body = MenuLabel::Literal(std::move(question)),
                    .Return = std::string(PauseMenuScene::Movie),
                    .Yes = [action](FrontEnd&)
                {
                    return NativeOption::Queue(action);
                },
                });
                return true;
            };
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
        entries.push_back({ "restart-mission", MenuLabel::GameString("$FE_RESTARTMISSION"), Ask(confirmations, "RestartConfirm", "RestartLevel") });
        entries.push_back({ "options", MenuLabel::GameString("$FE_OPTIONS"), OpenPage{ std::string(OptionsMenuScene::PauseMovie) } });
        entries.push_back({ "quit", MenuLabel::GameString("$FE_QUIT"), Ask(confirmations, "QuitConfirm", "QuitLevel") });
        PauseMenuBuilding event(entries);
        GetRuntime().GetEvents().Publish(event);
        auto design = OptionsMenuScene::Design(options::OptionMenus::Pause, MenuLabel::GameString("$FE_PAUSEMENU"));
        design.Logo = true;
        design.TitleField.Y = 44.f;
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
        constexpr float ObjectiveGap = 8.f;
        const auto section = AddSection(Section::AboveRows);
        auto& tree = GetNodes();
        const auto heading = AddCaption(section, MenuLabel::GameString("$FE_CURRENTOBJECTIVES"), RowTint);
        tree.EditLayout(heading).Margin.Bottom = ObjectiveGap;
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
