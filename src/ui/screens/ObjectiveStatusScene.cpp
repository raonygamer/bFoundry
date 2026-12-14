#include <foundry/ui/screens/ObjectiveStatusScene.hpp>

#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>
#include <foundry/ui/screens/PauseMenuScene.hpp>

#include <array>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using options::NativeOption;
        using namespace scene;

        /// Bindings from PauseMenuObjectives.PagePrepare in list order.
        ///
        /// @note Sec has selectValue 1 despite appearing last. The movie uses FEDiffMode 1 for the first
        ///       four ratings and 2 for all five. Normal and Hard share mode 1. Black Ops uses mode 2.
        struct Category
        {
            const char* Label;  ///< Localized name in the game table.
            const char* Rating; ///< String populated by SetCurrentObjectives.
            int Hint;           ///< Parameter for ChangeObjectiveHint.
            int Minimum;        ///< First FEDiffMode with this rating.
        };

        /// Display order from the movie's focus links.
        constexpr std::array<Category, 5> Categories = { {
            { "$FE_BLACKMAIL", "FE_BLACKMAILRATING", 2, 1 },
            { "$FE_INTEL", "FE_INTELRATING", 3, 1 },
            { "$FE_RECON", "FE_RECONRATING", 4, 1 },
            { "$FE_ARMAMENT", "FE_ARMAMENTRATING", 5, 1 },
            { "$FE_SECONDARY", "FE_SECONDARYRATING", 1, 2 },
        } };

        /// Vertical gap between the totals and their rules.
        constexpr float RuleGap = 7.f;

        /// Separates the ratings from a summary line.
        ///
        /// @param tree Page layout.
        /// @param section Fitted summary block.
        void AddRule(NodeTree& tree, NodeID section)
        {
            const auto line = tree.Create(section, "rule");
            auto& layout = tree.EditLayout(line);
            layout.Height = Length::Fixed(1.f);
            layout.Margin = { 0.f, RuleGap, 0.f, RuleGap };
            tree.Add<Fill>(line, Fill{ .Tint = Shaded });
        }
    }

    std::unique_ptr<PageScene> ObjectiveStatusScene::Make()
    {
        if (!NativeOption("SetCurrentObjectives").Available() || !NativeOption("ChangeObjectiveHint").Available())
        {
            return nullptr;
        }
        auto design = OptionsMenuScene::Design(options::OptionMenus::Pause, MenuLabel::GameString("$FE_OBJECTIVESSTATUS"));
        design.Logo = true;
        design.TextAnim = MenuTextAnim::None;
        design.TitleField.Y = HeadingPitch;
        design.Values = true;
        design.Prompts = { { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") } };
        for (const auto& category : Categories)
        {
            design.Rows.push_back(MenuLabel::GameString(category.Label));
        }
        return std::unique_ptr<PageScene>(new ObjectiveStatusScene(design));
    }

    ObjectiveStatusScene::ObjectiveStatusScene(const MenuPageDesign& design) :
        MenuPageScene(design)
    {
        auto& tree = GetNodes();
        const auto header = AddSection(Section::AboveRows);
        tree.EditLayout(header).Width = Length::Fixed(ValueWidth);
        target = AddTotal(header, MenuLabel::GameString("$FE_OBJECTIVESTARGET"));
        AddRule(tree, header);

        const auto summary = AddSection(Section::BelowRows);
        tree.EditLayout(summary).Width = Length::Fixed(ValueWidth);
        AddRule(tree, summary);
        total = AddTotal(summary, MenuLabel::GameString("$FE_CURRENTTOTAL"));
        const auto primary = AddCaption(summary, MenuLabel::GameString("$FE_COMPLETEALL"), RowTint, ValueWidth);
        tree.EditLayout(primary).Margin.Top = RuleGap;
        hint = AddCaption(summary, MenuLabel::Literal({}), Shaded, ValueWidth);
        tree.EditLayout(hint).Margin.Top = design.RowPitch;
    }

    NodeID ObjectiveStatusScene::AddTotal(NodeID parent, const MenuLabel& label)
    {
        auto& tree = GetNodes();
        const auto pair = tree.Create(parent, "total");
        tree.EditLayout(pair).Height = Length::Fit();
        AddCaption(pair, label);
        const auto counter = AddCaption(pair, MenuLabel::Literal({}));
        tree.EditLayout(counter).Align.X = 1.f;
        return counter;
    }

    void ObjectiveStatusScene::Prepare(FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        if (!NativeOption("SetCurrentObjectives").Call())
        {
            return;
        }
        const auto difficulty = NativeOption::Integer(game::NameHash("FEDiffMode"));
        auto& tree = GetNodes();
        tree.Edit<Text>(target)->Value = NativeOption::Text(game::NameHash("FE_OBJECTIVESTARGETTOTAL"));
        tree.Edit<Text>(total)->Value = NativeOption::Text(game::NameHash("FE_OBJECTIVETOTAL"));
        for (std::size_t index = 0; index < Categories.size(); ++index)
        {
            const Category& category = Categories[index];
            const bool counted = difficulty && *difficulty >= category.Minimum && *difficulty <= 2;
            SetMuted(index, !counted);
            SetValue(index, counted ? NativeOption::Text(game::NameHash(category.Rating)) : "-", true);
        }
    }

    void ObjectiveStatusScene::FrontEndUpdate(FrontEnd& frontEnd)
    {
        MenuPageScene::FrontEndUpdate(frontEnd);
        const auto selected = GetFocus();
        if (frontEnd.PageState == FrontEnd::RunningPage && frontEnd.GetRequested().empty() && shown != selected && NativeOption("ChangeObjectiveHint").Call(Categories[selected].Hint))
        {
            GetNodes().Edit<Text>(hint)->Value = NativeOption::Text(game::NameHash("FE_OBJECTIVEHINT"));
            shown = selected;
        }
    }

    bool ObjectiveStatusScene::Confirm(FrontEnd& frontEnd, std::size_t)
    {
        return GoBack(frontEnd);
    }

    bool ObjectiveStatusScene::GoBack(FrontEnd& frontEnd)
    {
        return frontEnd.Open(PauseMenuScene::Movie);
    }
}
