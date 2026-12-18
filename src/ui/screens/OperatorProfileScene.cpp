#include <foundry/ui/screens/OperatorProfileScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/screens/TitleMenuScene.hpp>

namespace foundry::ui::screens
{
    namespace
    {
        using options::NativeOption;
        using namespace scene;

        /// Copies a value before the game reuses its string buffers.
        ///
        /// @param field Name following the movie's ampersand.
        /// @return Formatted text for the active profile.
        MenuLabel Statistic(std::string_view field)
        {
            return MenuLabel::Literal(NativeOption::Text(game::NameHash(field)));
        }
    }

    std::unique_ptr<PageScene> OperatorProfileScene::Make(GPointer<const char>)
    {
        if (!NativeOption("SetupOperatorProfileStrings").Available())
        {
            return nullptr;
        }
        return std::unique_ptr<PageScene>(new OperatorProfileScene());
    }

    OperatorProfileScene::OperatorProfileScene() :
        MenuPageScene({
            .Title = MenuLabel::GameString("$FE_OPERATORPROFILE"),
            .TitleField = { ValueWidth, 32.f },
            .Body = std::nullopt,
            .Rows = {},
            .TextAnim = MenuTextAnim::Statistics,
            .MarkersTraceTitle = true,
            .Values = true,
            .Prompts = {
                { ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") },
                { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") },
            },
        })
    {
    }

    void OperatorProfileScene::Prepare(black::FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        if (auto* state = black::FrontEndState::Get())
        {
            state->Film = 2;
            state->LoopFilm = 1;
        }
        if (!NativeOption("SetupOperatorProfileStrings").Call())
        {
            return;
        }

        OperatorProfileBuilding profile;
        profile.Player = Statistic("FE_PLAYERNAME");
        profile.Stats = {
            { "rank", MenuLabel::GameString("$FE_CURRENTRANK"), Statistic("FE_RANK"), true },
            { "completion", MenuLabel::GameString("$FE_TOTALGAMECOMPLETION"), Statistic("FE_COMPLETIONRESULTS") },
            { "time", MenuLabel::GameString("$FE_TOTALGAMETIME"), Statistic("FE_GAMETIMERESULTS") },
            { "headshots", MenuLabel::GameString("$FE_TOTALHEADSHOTS"), Statistic("FE_HEADSHOTSRESULTS") },
            { "weapon", MenuLabel::GameString("$FE_WEAPONOFCHOICE"), Statistic("FE_WEAPONOFCHOICERESULTS") },
            { "enemies", MenuLabel::GameString("$FE_TOTALENEMYCOUNT"), Statistic("FE_TOTALENEMYCOUNTRESULTS") },
            { "shots", MenuLabel::GameString("$FE_TOTALBULLETSFIRED"), Statistic("FE_TOTALBULLETSFIREDRESULTS") },
        };
        GetRuntime().GetEvents().Publish(profile);

        auto& tree = GetNodes();
        const auto heading = AddSection(Section::Heading);
        player = AddHeading(heading, profile.Player);
        tree.EditLayout(heading).Margin.Bottom = SectionGap;
        // The page has no other rows, so each statistic's row is its index.
        for (std::size_t index = 0; index < profile.Stats.size(); ++index)
        {
            const auto& stat = profile.Stats[index];
            AddStatistic(stat.Label, stat.Value, stat.Emphasized);
            if (stat.Suffix)
            {
                if (const auto slot = AddRowSuffix(index, stat.SuffixWidth))
                {
                    stat.Suffix->Construct(tree, slot);
                }
            }
        }
    }

    void OperatorProfileScene::Update(const FrameTime& time, SceneInput& input)
    {
        ShowHeading(player, 19.f);
        MenuPageScene::Update(time, input);
    }

    bool OperatorProfileScene::Confirm(black::FrontEnd& frontEnd, std::size_t)
    {
        return GoBack(frontEnd);
    }

    bool OperatorProfileScene::GoBack(black::FrontEnd& frontEnd)
    {
        return frontEnd.Open(TitleMenuScene::ContinueMovie);
    }
}
