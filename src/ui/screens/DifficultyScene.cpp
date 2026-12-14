#include <foundry/ui/screens/DifficultyScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using options::NativeOption;
        using namespace scene;

        /// The four buttons in Difficulty.PagePrepare, in game index order.
        constexpr std::array IDs = { "easy", "normal", "hard", "black-ops" };
        /// Original game strings indexed by FEDifficulty.
        constexpr std::array Captions = { "$FE_EASY", "$FE_NORMAL", "$FE_HARD", "$FE_BLACKOPS" };

        /// Draws the four selectCorner instances and the optional Square of Difficulty character 23.
        ///
        /// @param tree Page node owner.
        /// @param slot Leading space of a row.
        /// @param completed Whether this difficulty's bit in FE_MissionDone is set.
        void CompletionMark(NodeTree& tree, NodeID slot, bool completed)
        {
            const auto mark = tree.Create(slot, "completion");
            auto& layout = tree.EditLayout(mark);
            layout.Width = Length::Fixed(16.f);
            layout.Height = Length::Fixed(16.f);
            layout.Align.Y = 0.5f;
            const auto stroke = [&](Point align, float width, float height)
            {
                const auto node = tree.Create(mark, "stroke");
                auto& bar = tree.EditLayout(node);
                bar.Align = align;
                bar.Width = Length::Fixed(width);
                bar.Height = Length::Fixed(height);
                tree.Add<Fill>(node, Fill{ .Tint = Shaded });
            };
            for (const float x : { 0.f, 1.f })
            {
                for (const float y : { 0.f, 1.f })
                {
                    stroke({ x, y }, 5.f, 1.5f);
                    stroke({ x, y }, 1.5f, 5.f);
                }
            }
            if (completed)
            {
                stroke({ 0.5f, 0.5f }, 6.f, 6.f);
            }
        }
    }

    std::unique_ptr<PageScene> DifficultyScene::Make(GPointer<const char>)
    {
        const auto unlocked = NativeOption::Integer(game::NameHash("FE_MissionDifficulty"));
        const auto selected = NativeOption::Integer(game::NameHash("FE_DifficultySelection"));
        const auto completed = NativeOption::Integer(game::NameHash("FE_MissionDone"));
        if (!unlocked || !selected || !completed || !NativeOption("UpdateDificulty").Available() || !NativeOption("SelectedDifficulty").Available() || !NativeOption("DifficultyBack").Available())
        {
            return nullptr;
        }

        // LevelSelect writes a count at 0x11BA11. Easy is navigable even before the first mission.
        const auto count = std::clamp(*unlocked, 1, static_cast<int>(IDs.size()));
        DifficultyMenuBuilding menu;
        menu.Focus = IDs[std::clamp(*selected, 0, count - 1)];
        for (unsigned index = 0; index < IDs.size(); ++index)
        {
            MenuButton button = { IDs[index], MenuLabel::GameString(Captions[index]), [index](black::FrontEnd&)
            {
                return NativeOption::Queue("SelectedDifficulty", static_cast<int>(index));
            } };
            menu.Choices.push_back({ std::move(button), index, static_cast<int>(index) < count, (static_cast<unsigned>(*completed) & (1u << index)) != 0 });
        }
        GetRuntime().GetEvents().Publish(menu);

        auto design = OptionsMenuScene::Design(options::OptionMenus::Title, MenuLabel::GameString("$FE_DIFFICULTYSELECT"));
        design.Rulers = MenuRulers::Difficulty;
        design.TitleField = { ValueWidth, 58.f };
        design.RowPitch = 26.f;
        design.Values = true;
        design.TextAnim = MenuTextAnim::Difficulty;
        for (const auto& choice : menu.Choices)
        {
            if (choice.Available && choice.Button.ID == menu.Focus)
            {
                design.Focus = design.Rows.size();
            }
            design.Rows.push_back(choice.Button.Label);
        }
        return std::unique_ptr<PageScene>(new DifficultyScene(design, std::move(menu.Choices)));
    }

    DifficultyScene::DifficultyScene(const MenuPageDesign& design, std::vector<DifficultyChoice> entries) :
        MenuPageScene(design, 484.f),
        choices(std::move(entries))
    {
        auto& tree = GetNodes();
        for (std::size_t index = 0; index < choices.size(); ++index)
        {
            const auto& choice = choices[index];
            SetAvailable(index, choice.Available);
            if (choice.Difficulty)
            {
                CompletionMark(tree, AddRowPrefix(index, 30.f), choice.Completed);
            }
        }
        const auto section = AddSection(Section::BelowRows);
        tree.EditLayout(section).Margin = { FieldInset.X + 2.f, 16.f, 0.f, 0.f };
        description = AddCaption(section, {}, Shaded, 390.f);
    }

    void DifficultyScene::Prepare(black::FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        Preview();
    }

    void DifficultyScene::FrontEndUpdate(black::FrontEnd& frontEnd)
    {
        MenuPageScene::FrontEndUpdate(frontEnd);
        if (preview != GetFocus() && !frontEnd.CallPending && frontEnd.GetRequested().empty())
        {
            Preview();
        }
    }

    void DifficultyScene::Preview()
    {
        const auto row = GetFocus();
        if (row >= choices.size() || !choices[row].Available)
        {
            preview = row;
            return;
        }
        DifficultyPreview event(choices[row]);
        const auto index = event.Choice.Difficulty;
        if (index && *index < IDs.size())
        {
            if (!NativeOption("UpdateDificulty").Call(static_cast<int>(*index)))
            {
                return;
            }
            event.Description = NativeOption::Text(game::NameHash("FE_DIFFICULTYDESC"));
        }
        preview = row;
        GetRuntime().GetEvents().Publish(event);
        GetNodes().Edit<Text>(description)->Value = std::move(event.Description);
    }

    void DifficultyScene::Update(const FrameTime& time, SceneInput& input)
    {
        auto& tree = GetNodes();
        const bool visible = GetTextFrame() >= 56.f;
        if (tree.GetTransform(description).Visible != visible)
        {
            tree.EditTransform(description).Visible = visible;
        }
        MenuPageScene::Update(time, input);
    }

    bool DifficultyScene::Confirm(black::FrontEnd& frontEnd, std::size_t row)
    {
        return row < choices.size() && Activate(frontEnd, choices[row].Button);
    }

    bool DifficultyScene::GoBack(black::FrontEnd&)
    {
        return NativeOption::Queue("DifficultyBack");
    }
}
