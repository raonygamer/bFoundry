#include <foundry/ui/screens/MissionSelectScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using options::NativeOption;
        using namespace scene;

        /// Builds the shared chrome without a vertical button list or a logo.
        ///
        /// @return Map page geometry and standard command prompts.
        MenuPageDesign MapDesign()
        {
            auto design = OptionsMenuScene::Design(options::OptionMenus::Title, {});
            design.Logo = false;
            design.Title.reset();
            design.TextAnim = MenuTextAnim::None;
            design.Rulers = MenuRulers::Mission;
            return design;
        }
    }

    std::unique_ptr<PageScene> MissionSelectScene::Make(GPointer<const char>)
    {
        const auto map = MissionMap::Load();
        if (!map || !NativeOption("LevelSelect").Available())
        {
            return nullptr;
        }
        MissionSelectBuilding menu;
        for (unsigned index = 0; index < MissionMap::Count; ++index)
        {
            const auto flag = NativeOption::Integer(game::NameHash("FELevelUnlocked" + std::to_string(index + 1)));
            if (!flag)
            {
                return nullptr;
            }
            // SetupLinks ignores locked points. PagePrepare prefers the last point marked current.
            if (*flag == 2)
            {
                menu.Level = index;
            }
            if (index == 0 || *flag >= 1)
            {
                menu.Choices.push_back({ index, OpenPage{ "Difficulty" } });
            }
        }
        GetRuntime().GetEvents().Publish(menu);
        std::erase_if(menu.Choices, [](const MissionChoice& choice)
        {
            return choice.Level >= MissionMap::Count;
        });
        return std::unique_ptr<PageScene>(new MissionSelectScene(*map, std::move(menu)));
    }

    MissionSelectScene::MissionSelectScene(const MissionMap& map, MissionSelectBuilding menu) :
        MenuPageScene(MapDesign()),
        choices(std::move(menu.Choices))
    {
        const auto found = std::ranges::find(choices, menu.Level, &MissionChoice::Level);
        if (found != choices.end())
        {
            current = static_cast<std::size_t>(found - choices.begin());
        }
        auto& tree = GetNodes();
        window = AddWindowContent();
        tree.Add<MissionMap>(window, map);
        const auto section = AddSection(Section::Heading);
        tree.EditLayout(section).Margin.Top = HeadingPitch;
        title = AddHeading(section, MenuLabel::GameString("$FE_MISSIONMODESELECTSTATUSSCREEN"));
        level = AddHeading(section, {});
        for (const auto& line : { title, level })
        {
            auto& field = tree.EditLayout(tree.Parent(line.Text));
            field.Width = Length::Fixed(266.f);
            field.Height = Length::Fit();
            field.Minimum.Y = HeadingPitch;
            field.Margin.Bottom = SectionGap;
            tree.EditLayout(line.Text).Height = Length::Fit();
            tree.Edit<Text>(line.Text)->WrapWidth = 262.f;
        }
        if (choices.empty())
        {
            tree.EditTransform(window).Visible = false;
            SetPrompt(0, false, {});
            SetPrompt(1, false, {});
        }
    }

    void MissionSelectScene::Prepare(black::FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        if (auto* state = black::FrontEndState::Get())
        {
            state->Film = 2;
            state->LoopFilm = 1;
        }
        if (!choices.empty())
        {
            Select(current);
        }
    }

    void MissionSelectScene::Select(std::size_t index)
    {
        const unsigned next = choices[index].Level;
        if (!NativeOption("LevelSelect").Call(static_cast<int>(next)))
        {
            return;
        }
        MissionPreview event;
        if (selected)
        {
            event.Previous = choices[current].Level;
        }
        event.Level = next;
        event.Caption = NativeOption::Text(game::NameHash("FE_LEVEL_AND_RATING"));
        GetRuntime().GetEvents().Publish(event);
        auto& tree = GetNodes();
        tree.Edit<Text>(level.Text)->Value = std::move(event.Caption);
        tree.Edit<MissionMap>(window)->Select(next, selected && interface::MenuTiming::HasAnimations());
        selected = true;
        current = index;
    }

    void MissionSelectScene::Update(const FrameTime& time, SceneInput& input)
    {
        ShowHeading(title, 0.f);
        ShowHeading(level, 0.f);
        MenuPageScene::Update(time, input);
        ClipWindowContent(window);
        GetNodes().Edit<MissionMap>(window)->Advance(MovieMilliseconds(time.Delta) / (1000.f * FrameSeconds), interface::MenuTiming::HasAnimations());
    }

    bool MissionSelectScene::HandleInput(black::FrontEnd&, black::MenuInput input, std::optional<std::size_t>)
    {
        switch (input)
        {
        case black::MenuInput::Up:
        case black::MenuInput::Left:
            if (current > 0)
            {
                Select(current - 1);
            }
            return true;
        case black::MenuInput::Down:
        case black::MenuInput::Right:
            if (current + 1 < choices.size())
            {
                Select(current + 1);
            }
            return true;
        default:
            return false;
        }
    }

    bool MissionSelectScene::Confirm(black::FrontEnd& frontEnd, std::size_t)
    {
        return selected && Activate(frontEnd, choices[current].Action);
    }

    bool MissionSelectScene::GoBack(black::FrontEnd& frontEnd)
    {
        return frontEnd.Open("blacktitlemenu");
    }
}
