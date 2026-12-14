#include <foundry/ui/screens/BriefingScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/LoadingScene.hpp>

namespace foundry::ui::screens
{
    namespace
    {
        using namespace scene;
        using options::NativeOption;

        constexpr float Width = 530.f;                     ///< Width of the header and loading rules.
        constexpr auto Green = ShadedFromARGB(0xFF6F917C); ///< Difficulty and objective headings.

        /// Resolves a localizable label at the time the game selects the overlay.
        /// @param name Game string key.
        /// @return Current language's text.
        std::string Caption(std::string_view name)
        {
            const auto text = GameStringText::Lookup(GameStringText::GetID(name));
            return text ? std::string(text.Get()) : std::string();
        }
    }

    void BriefingScene::Install(FrontEndPageRegistry& pages)
    {
        for (const auto& [name, kind] : { std::pair{ "LoadOverlayEasy", BriefingPage::Easy }, std::pair{ "LoadOverlayHard", BriefingPage::Hard }, std::pair{ "LoadOverlayBlack", BriefingPage::Black } })
        {
            pages.Replace(name, [kind](GPointer<const char>)
            {
                return Make(kind);
            });
        }
    }

    std::unique_ptr<PageScene> BriefingScene::Make(BriefingPage kind)
    {
        BriefingBuilding briefing;
        briefing.Page = kind;
        briefing.Title = Caption("$FE_MISSIONBRIEFING");
        briefing.Level = NativeOption::Text(game::NameHash("FE_LOADINGLEVELNAME"));
        briefing.Difficulty = NativeOption::Text(game::NameHash("FE_LOADINGDIFFICULTY"));
        briefing.Objective = Caption("$FE_OBJECTIVETARGET");
        briefing.Primary = Caption("$FE_COMPLETEALL");
        if (kind != BriefingPage::Easy)
        {
            briefing.Secondary = NativeOption::Text(game::NameHash("FE_SECONDARYOBJECTIVETARGET"));
        }
        briefing.Hint = NativeOption::Text(game::NameHash("FE_HINT_TEXT"));
        GetRuntime().GetEvents().Publish(briefing);
        return std::unique_ptr<PageScene>(new BriefingScene(briefing));
    }

    BriefingScene::BriefingScene(const BriefingBuilding& briefing)
    {
        SetInteractive(false);
        auto& tree = GetNodes();
        const auto root = LoadingScene::AddContent(tree);
        const auto big = GetBigFont().GetAddress();
        const auto small = GetMenuFont().GetAddress();

        const auto group = tree.Create(root, "briefing");
        auto& bounds = tree.EditLayout(group);
        bounds.Width = Length::Fixed(Width);
        bounds.Height = Length::Fraction(356.f / Stage.Y);
        bounds.Minimum.Y = 356.f;
        bounds.Align = { 0.5f, 0.5f };
        tree.Add<Stack>(group, Stack{});
        const auto header = Box(tree, group, "header", { Width, 22.f });
        tree.Add<Text>(header, Text{ .Value = briefing.Title, .Size = 20.f, .Tint = Shaded, .Font = big });
        const auto level = tree.Create(header, "level");
        tree.Add<Text>(level, Text{ .Value = briefing.Level, .Size = 20.f, .Tint = Shaded, .Align = { 1.f, 0.f }, .Font = big });
        const auto rule = Box(tree, group, "line", { Width, 2.f });
        tree.Add<Fill>(rule, Fill{ .Tint = Shaded });
        const auto difficulty = Box(tree, group, "difficulty", { Width, 70.f });
        tree.EditLayout(difficulty).Margin.Top = 6.f;
        tree.Add<Text>(difficulty, Text{ .Value = briefing.Difficulty, .Size = 25.f, .Tint = Green, .Font = big });
        const auto objective = Box(tree, group, "target", { Width, 18.f });
        tree.Add<Text>(objective, Text{ .Value = briefing.Objective, .Size = 15.f, .Tint = Green, .Font = small });
        for (const auto* line : { &briefing.Primary, &briefing.Secondary })
        {
            if (!line->empty())
            {
                const auto field = Box(tree, group, "objective", { Width, 66.f });
                tree.Add<Text>(field, Text{ .Value = *line, .Size = 25.f, .Tint = Shaded, .Font = big, .WrapWidth = Width, .MaxHeight = 66.f });
            }
        }

        const auto bar = LoadingScene::AddBar(tree, root);
        const auto tip = Box(tree, bar, "hint", { Width, 60.f });
        tree.EditLayout(tip).Margin.Top = tree.GetLayout(bar).Height.Value + 2.f;
        tree.Add<Text>(tip, Text{ .Value = briefing.Hint, .Size = 15.f, .Tint = Shaded, .Font = small, .WrapWidth = Width, .MaxHeight = 60.f });
    }
}
