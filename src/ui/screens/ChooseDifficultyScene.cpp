#include <foundry/ui/screens/ChooseDifficultyScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/Navigation.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/MenuEvents.hpp>

namespace foundry::ui::screens
{
    namespace
    {
        using namespace scene;
        using black::MenuInput;
        using options::NativeOption;
        /// Phase of a difficulty change reported to mods.
        using Step = DifficultySettingChanged::Stage;

        constexpr float PanelWidth = 384.f;             ///< Common.PopUp on the 640-unit stage.
        constexpr float ButtonWidth = PanelWidth - 4.f; ///< Span inside the border.

        /// Maps Easy to the Normal point as ChooseDifficulty.SetDifficultyPoint does.
        /// @param value Game difficulty.
        /// @return Display point, preserving a value without a matching button.
        int PointFor(int value)
        {
            return value == 0 ? 1 : value;
        }
    }

    std::unique_ptr<PageScene> ChooseDifficultyScene::Make(GPointer<const char>)
    {
        const auto current = NativeOption::Integer(game::NameHash("FEDifficulty"));
        const auto hard = NativeOption::Integer(game::NameHash("FEDifficultyHard"));
        if (!current || !hard || !NativeOption("ChangeDifficulty").Available() || !NativeOption("LeaveDifficultyMenu").Available())
        {
            return nullptr;
        }
        DifficultySettingBuilding setting;
        setting.HardAvailable = *hard == 1;
        GetRuntime().GetEvents().Publish(setting);
        return std::unique_ptr<PageScene>(new ChooseDifficultyScene(*current, setting));
    }

    ChooseDifficultyScene::ChooseDifficultyScene(int initial, const DifficultySettingBuilding& setting) :
        MenuPageScene({
            .Title = MenuLabel::GameString("$FE_DIFFICULTY"),
            .TitleField = { ValueWidth, HeadingPitch },
            .Body = std::nullopt,
            .Rows = { {} },
            .TextAnim = MenuTextAnim::Difficulty,
            .MarkersTraceTitle = true,
            .Rulers = MenuRulers::ChangeDifficulty,
            .Values = true,
            .Prompts = {
                { ButtonPromptBlueprint::Select({}), MenuLabel::GameString("$FE_SELECT") },
                { ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") },
                { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") },
            },
        }),
        original(initial),
        current(initial),
        hardAvailable(setting.HardAvailable)
    {
        auto& tree = GetNodes();
        const auto points = AddRowChoices(0);
        tree.Add<Stack>(points, Stack{ .Direction = Stack::Axis::Horizontal });
        for (std::size_t index = 0; index < choices.size(); ++index)
        {
            const auto slot = Box(tree, points, "choice", { (ValueWidth - ValueInset) * 0.5f, 23.f });
            choices[index] = AddCaption(slot, index == 0 ? setting.Normal : setting.Hard);
            tree.EditLayout(choices[index]).Align.Y = 0.5f;
        }

        popup = tree.Create(tree.GetRoot(), "warning");
        tree.Add<Fill>(popup, Fill{ .Tint = ShadedFromARGB(0x80000000) });
        const auto edge = Box(tree, popup, "box", { PanelWidth, 192.f });
        tree.EditLayout(edge).Align = { 0.5f, 0.5f };
        tree.EditLayout(edge).Padding = { 2.f, 2.f, 2.f, 2.f };
        tree.Add<Fill>(edge, Fill{ .Tint = Shaded });
        const auto inside = tree.Create(edge, "panel");
        tree.Add<Fill>(inside, Fill{ .Tint = ShadedFromARGB(0xFF000000) });
        tree.Add<Stack>(inside, Stack{});
        const auto question = Box(tree, inside, "question", { ButtonWidth, 128.f });
        const auto warning = AddCaption(question, setting.Warning, Shaded, 324.f);
        tree.Edit<Text>(warning)->Align.X = 0.5f;
        tree.EditLayout(warning).Align = { 0.5f, 0.5f };
        for (std::size_t index = 0; index < answers.size(); ++index)
        {
            const auto slot = Box(tree, inside, "answer", { ButtonWidth, 23.f });
            selectors[index] = tree.Create(slot, "selector");
            tree.Add<ButtonSelector>(selectors[index], ButtonSelector{ .Movie = ButtonSelector::Clip::Menu, .Lines = Shaded, .BoxWidth = ButtonWidth - 48.f, .BoxLeft = 24.f });
            answers[index] = AddCaption(slot, MenuLabel::GameString(index == 0 ? "$FE_YES" : "$FE_NO"));
            tree.EditLayout(answers[index]).Align = { 0.5f, 0.5f };
        }
        Refresh();
    }

    void ChooseDifficultyScene::Refresh()
    {
        auto& tree = GetNodes();
        tree.EditTransform(popup).Visible = asking;
        for (std::size_t index = 0; index < choices.size(); ++index)
        {
            tree.Edit<Text>(choices[index])->Tint = PointFor(current) == static_cast<int>(index + 1) ? Shaded : RowTint;
            tree.EditTransform(choices[index]).Opacity = index == 1 && !hardAvailable ? 0.45f : 1.f;
            tree.Edit<Text>(answers[index])->Tint = answer == index ? Shaded : RowTint;
            tree.EditTransform(selectors[index]).Visible = answer == index;
        }
    }

    void ChooseDifficultyScene::FocusWarning(std::size_t index)
    {
        if (index != answer)
        {
            MenuFocusChanged event(Movie, *this, answer, index);
            answer = index;
            Refresh();
            Play(black::FrontEnd::Sound::Scroll);
            GetRuntime().GetEvents().Publish(event);
        }
    }

    void ChooseDifficultyScene::Notify(Step step) const
    {
        DifficultySettingChanged event;
        event.Step = step;
        event.Original = original;
        event.Current = current;
        GetRuntime().GetEvents().Publish(event);
    }

    void ChooseDifficultyScene::FrontEndUpdate(black::FrontEnd& frontEnd)
    {
        auto command = frontEnd.Input;
        const auto gesture = TakePointer();
        if (gesture && command == MenuInput::None && frontEnd.PageState == black::FrontEnd::RunningPage)
        {
            if (gesture->Wheel)
            {
                command = gesture->Wheel > 0 ? MenuInput::Up : MenuInput::Down;
            }
            else if (asking)
            {
                for (std::size_t index = 0; index < answers.size(); ++index)
                {
                    if (HitTest(GetNodes(), GetNodes().Parent(answers[index]), gesture->Position))
                    {
                        FocusWarning(index);
                        if (gesture->Clicked)
                        {
                            command = MenuInput::Confirm;
                        }
                    }
                }
            }
            else if (gesture->Clicked)
            {
                PointAt(*gesture, command);
                for (std::size_t index = 0; index < choices.size(); ++index)
                {
                    if (HitTest(GetNodes(), GetNodes().Parent(choices[index]), gesture->Position))
                    {
                        command = index == 0 ? MenuInput::Left : MenuInput::Right;
                    }
                }
            }
        }
        DispatchInput(frontEnd, command, asking ? answer : 0);
    }

    bool ChooseDifficultyScene::HandleInput(black::FrontEnd&, MenuInput input, std::optional<std::size_t>)
    {
        if (asking)
        {
            if (input == MenuInput::Up || input == MenuInput::Down)
            {
                FocusWarning(input == MenuInput::Up ? 0 : 1);
            }
            return input != MenuInput::Confirm;
        }
        if (input < MenuInput::Up || input > MenuInput::Right)
        {
            return false;
        }
        const int value = input == MenuInput::Left || input == MenuInput::Up ? 1 : 2;
        if ((value == 1 || hardAvailable) && PointFor(current) != value && NativeOption("ChangeDifficulty").Call(value))
        {
            current = value;
            Play(black::FrontEnd::Sound::Scroll);
            Refresh();
            Notify(Step::Preview);
        }
        return true;
    }

    bool ChooseDifficultyScene::Confirm(black::FrontEnd&, std::size_t)
    {
        if (!asking && original != current)
        {
            asking = true;
            answer = 1;
            Refresh();
            Notify(Step::Warning);
            return true;
        }
        if (asking && answer == 1)
        {
            if (!NativeOption("ChangeDifficulty").Call(original))
            {
                return false;
            }
            current = original;
            asking = false;
            Refresh();
            Notify(Step::Reverted);
            return true;
        }
        if (!NativeOption::Queue("LeaveDifficultyMenu"))
        {
            return false;
        }
        Notify(Step::Accepted);
        return true;
    }

    bool ChooseDifficultyScene::GoBack(black::FrontEnd& frontEnd)
    {
        return Confirm(frontEnd, 0);
    }
}
