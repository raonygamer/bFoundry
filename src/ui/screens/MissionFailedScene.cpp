#include <foundry/ui/screens/MissionFailedScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/screens/ConfirmScene.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using options::NativeOption;
        constexpr float RailStart = 49.f;    ///< Main starts moving both rulers.
        constexpr float ButtonsReady = 60.f; ///< Main calls SetupButtons.
        constexpr float Open = 78.f;         ///< Selector begins to open as the banner disappears.
    }

    std::unique_ptr<PageScene> MissionFailedScene::Make(const std::shared_ptr<Confirmations>& confirmations)
    {
        const auto allow = NativeOption::Integer(game::NameHash("FE_LevelAllowContinue"));
        if (!allow || !NativeOption("SetupConfirmWarning").Available() || !NativeOption("RestartMission").Available() || !NativeOption("QuitFromMissionFailed").Available())
        {
            return nullptr;
        }

        MissionFailedBuilding menu;
        menu.CanContinue = *allow != 0 && NativeOption("ContinueMission").Available();
        menu.Focus = menu.CanContinue ? "continue" : "restart-mission";
        menu.Buttons = {
            { "continue", MenuLabel::GameString("$FE_CONTINUEMISSION"), [](black::FrontEnd&)
        {
            return NativeOption::Queue("ContinueMission");
        } },
            { "restart-mission", MenuLabel::GameString("$FE_RESTARTMISSION"), Confirmations::MissionWarning(confirmations, Movie, "RestartConfirm", "RestartMission") },
            { "quit", MenuLabel::GameString("$FE_QUIT"), Confirmations::MissionWarning(confirmations, Movie, "QuitConfirm", "QuitFromMissionFailed") },
        };
        GetRuntime().GetEvents().Publish(menu);
        auto design = OptionsMenuScene::Design(options::OptionMenus::Pause, MenuLabel::GameString("$FE_MISSIONFAILED"));
        design.Rulers = MenuRulers::Failure;
        design.LeftRuler = scene::RulerType::PlainBar;
        design.TextAnim = MenuTextAnim::None;
        design.TitleField.Y = HeadingPitch;
        design.Prompts.pop_back();
        for (const auto& button : menu.Buttons)
        {
            if (button.ID == menu.Focus)
            {
                design.Focus = design.Rows.size();
            }
            design.Rows.push_back(button.Label);
        }
        return std::unique_ptr<PageScene>(new MissionFailedScene(design, std::move(menu)));
    }

    MissionFailedScene::MissionFailedScene(const MenuPageDesign& design, MissionFailedBuilding menu) :
        MenuPageScene(design, ValueBoxWidth, HeadingPitch),
        buttons(std::move(menu.Buttons)),
        banner(GetNodes(), false)
    {
        for (std::size_t index = 0; index < buttons.size(); ++index)
        {
            if (buttons[index].ID == "continue" && !menu.CanContinue)
            {
                SetAvailable(index, false);
            }
        }
        ShowMenu(false);
    }

    void MissionFailedScene::FrontEndUpdate(black::FrontEnd& frontEnd)
    {
        if (banner.TakeShake() && NativeOption("Shake").Available())
        {
            NativeOption::Queue("Shake");
        }
        if (frame >= ButtonsReady)
        {
            MenuPageScene::FrontEndUpdate(frontEnd);
        }
        else
        {
            TakePointer();
        }
    }

    void MissionFailedScene::Update(const scene::FrameTime& time, scene::SceneInput& input)
    {
        if (frame >= Open)
        {
            MenuPageScene::Update(time, input);
            return;
        }
        const bool animate = interface::MenuTiming::HasAnimations();
        const float previous = frame;
        frame = animate ? std::min(Open, frame + MovieMilliseconds(time.Delta) / (1000.f * FrameSeconds)) : Open;
        banner.Show(GetNodes(), frame, animate);
        if (frame >= RailStart)
        {
            auto remaining = time;
            if (previous < RailStart)
            {
                ShowMenu(true);
                remaining.Delta *= (frame - RailStart) / (frame - previous);
            }
            MenuPageScene::Update(remaining, input);
        }
    }

    bool MissionFailedScene::Confirm(black::FrontEnd& frontEnd, std::size_t row)
    {
        return row < buttons.size() && Activate(frontEnd, buttons[row]);
    }
}
