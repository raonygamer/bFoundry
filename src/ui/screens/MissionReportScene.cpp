#include <foundry/ui/screens/MissionReportScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/PageEvents.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <array>

namespace foundry::ui::screens
{
    namespace
    {
        using options::NativeOption;
        using namespace scene;

        /// Fields indexed by SetupResults in its SetObjectiveAppearance calls.
        enum Score : std::size_t
        {
            Secondary,
            Blackmail,
            Intel,
            Recon,
            Armament,
            Enemies,
            Time,
            Total,
            Status,
            Count
        };

        /// Appearance of every score on this visit.
        using Assessments = std::array<ReportMark, Score::Count>;

        /// Checks the two unlock movies.
        /// @param kind Report type.
        /// @return Whether FESetupRewardScreen supplies the data.
        bool IsReward(MissionReport kind)
        {
            return kind == MissionReport::Unlocks || kind == MissionReport::UnlockWeapons;
        }

        /// Copies a wide result before another front end action can reuse its storage.
        /// @param key BLACK's field name.
        /// @return Localized field text.
        MenuLabel Field(std::string_view key)
        {
            return MenuLabel::Literal(NativeOption::Text(game::NameHash(key)));
        }

        /// Configures report navigation. Only the pre-mission page can go back.
        /// @param kind Report type.
        /// @return Page presentation.
        MenuPageDesign Design(MissionReport kind)
        {
            MenuPageDesign design;
            design.TextAnim = MenuTextAnim::Report;
            design.Rulers = IsReward(kind) ? MenuRulers::Rewards : MenuRulers::Results;
            design.Values = true;
            design.Prompts.push_back({ ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") });
            if (kind == MissionReport::Information)
            {
                design.Prompts.push_back({ ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") });
            }
            return design;
        }

        /// Reads a reward after the game consumes its next entry.
        /// @param report Destination snapshot.
        void Reward(MissionReportBuilding& report)
        {
            report.Title = Field("FE_CONGRATULATIONS");
            report.TitleAt = 14.f;
            report.Lines = {
                { "achievement", Field("FE_WHATYOUHAVEDONE"), {}, ReportStyle::Message, ReportMark::Complete, 43.f, 32.f },
                { "level", Field(report.Page == MissionReport::Unlocks ? "FE_CURRENTUNLOCKLEVEL" : "FE_LEVELNAME"), {}, ReportStyle::Message, ReportMark::Complete, 46.f },
                { "unlocked", MenuLabel::GameString("$FE_UNLOCKED"), {}, ReportStyle::Highlight, ReportMark::Complete, 85.f, 40.f },
                { "reward", Field("FE_YOUHAVEUNLOCKED"), {}, ReportStyle::Message, ReportMark::Complete, 85.f }
            };
        }

        /// Orders the five objective classes and supporting totals for this results movie.
        /// @param report Destination snapshot.
        /// @param marks Per-objective appearance sent by BLACK while filling the fields.
        void Scores(MissionReportBuilding& report, const Assessments& marks)
        {
            const bool preview = report.Page == MissionReport::Information;
            const auto difficulty = Field("FE_CURRENTDIFFICULTY");
            report.Title = Field("FE_RESULTSLEVELNAME");
            auto& lines = report.Lines;
            if (preview)
            {
                lines.push_back({ "info", MenuLabel::GameString("$FE_MISSIONINFO"), {}, ReportStyle::Highlight });
            }
            else
            {
                lines.push_back({ "difficulty", difficulty, {}, ReportStyle::Highlight });
                lines.push_back({ "target", MenuLabel::GameString("$FE_OBJECTIVESTARGET"), Field("FE_OBJECTIVESTARGETTOTAL"), ReportStyle::Highlight });
            }
            const auto first = lines.size();
            lines.push_back({ "secondary", MenuLabel::GameString("$FE_SECONDARYOBJECTIVES"), Field("FE_SECONDARYSCORE"), ReportStyle::Statistic, marks[Secondary] });
            lines.push_back({ "blackmail", MenuLabel::GameString("$FE_BLACKMAILOBJECTIVES"), Field("FE_BLACKMAILSCORE"), ReportStyle::Statistic, marks[Blackmail] });
            lines.push_back({ "intel", MenuLabel::GameString("$FE_INTELOBJECTIVES"), Field("FE_INTELSCORE"), ReportStyle::Statistic, marks[Intel] });
            lines.push_back({ "recon", MenuLabel::GameString("$FE_RECONOBJECTIVE"), Field("FE_RECONRATING"), ReportStyle::Statistic, marks[Recon] });
            lines.push_back({ "armament", MenuLabel::GameString("$FE_ARMAMENTOBJECTIVE"), Field("FE_ARMAMENTRATING"), ReportStyle::Statistic, marks[Armament] });
            if (preview)
            {
                lines.push_back({ "rating", MenuLabel::GameString("$FE_LEVELRATING"), Field("FE_OVERALLRATING"), ReportStyle::Rating });
            }
            else
            {
                std::rotate(lines.begin() + first, lines.begin() + first + 1, lines.end());
                lines.push_back({ "total", MenuLabel::GameString("$FE_OBJECTIVESTOTAL"), Field("FE_OBJECTIVESTOTAL"), ReportStyle::Highlight, marks[Total] });
                lines.push_back({ "status", Field("FE_MISSIONSTATUS"), {}, ReportStyle::Rating, marks[Status], 0.f, 0.f, true });
            }
            lines.push_back({ "enemies", MenuLabel::GameString("$FE_ENEMYCOUNT"), Field("FE_BODYCOUNT"), ReportStyle::Highlight, marks[Enemies] });
            lines.push_back({ "time", MenuLabel::GameString("$FE_MISSIONTIME"), Field("FE_MISSIONTIME"), ReportStyle::Highlight, marks[Time] });
            if (preview)
            {
                lines.push_back({ "difficulty", difficulty, {}, ReportStyle::Caption });
            }
            // TextAnim places the heading first, then each pair of fields.
            static constexpr std::array Full = { 19, 29, 62, 93, 124, 155, 187, 219, 251, 321, 364, 375 };
            static constexpr std::array Easy = { 14, 44, 47, 50, 53, 56, 59, 62, 65, 83, 115, 118 };
            static constexpr std::array Information = { 19, 55, 58, 61, 64, 67, 70, 80, 83, 86, 169 };
            std::span<const int> times = report.Page == MissionReport::Easy ? Easy : Full;
            if (preview)
            {
                times = Information;
            }
            report.TitleAt = static_cast<float>(times.front());
            for (std::size_t index = 0; index < lines.size(); ++index)
            {
                lines[index].At = static_cast<float>(times[index + 1]);
            }
        }
    }

    void MissionReportScene::Install(FrontEndPageRegistry& pages)
    {
        for (const auto& [name, kind] : { std::pair{ "ResultsEasy", MissionReport::Easy }, std::pair{ "ResultsScreen", MissionReport::Results }, std::pair{ "MissionModeSelect2", MissionReport::Information }, std::pair{ "Unlocks", MissionReport::Unlocks }, std::pair{ "UnlockWeapons", MissionReport::UnlockWeapons } })
        {
            pages.Replace(name, [kind](GPointer<const char>) -> std::unique_ptr<PageScene>
            {
                if (!NativeOption(IsReward(kind) ? "FESetupRewardScreen" : "SetupResults").Available())
                {
                    return nullptr;
                }
                return std::unique_ptr<PageScene>(new MissionReportScene(kind));
            });
        }
    }

    MissionReportScene::MissionReportScene(MissionReport kind) :
        MenuPageScene(Design(kind)),
        pageKind(kind)
    {
    }

    void MissionReportScene::Prepare(black::FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        if (auto* state = black::FrontEndState::Get())
        {
            state->Film = 2;
            state->LoopFilm = 1;
        }
        MissionReportBuilding report;
        report.Page = pageKind;
        if (IsReward(pageKind))
        {
            NativeOption("FESetupRewardScreen").Call();
            Reward(report);
        }
        else
        {
            Assessments marks;
            marks.fill(ReportMark::Complete);
            const auto observe = GetRuntime().GetEvents().Subscribe<PageIntegerCall>([this, &marks](const PageIntegerCall& event)
            {
                if (event.Scene == this && event.Method == "SetObjectiveAppearance" && event.First >= 0 && static_cast<std::size_t>(event.First) < marks.size() && event.Second >= 0 && event.Second <= static_cast<int>(ReportMark::Invisible))
                {
                    marks[event.First] = static_cast<ReportMark>(event.Second);
                }
            });
            const NativeOption setup("SetupResults");
            if (pageKind == MissionReport::Information)
            {
                setup.Call();
            }
            else
            {
                setup.Call("current");
            }
            Scores(report, marks);
        }
        GetRuntime().GetEvents().Publish(report);
        LayoutReport(report);
    }

    void MissionReportScene::LayoutReport(const MissionReportBuilding& report)
    {
        auto& tree = GetNodes();
        const auto top = AddSection(Section::Heading);
        heading = AddHeading(top, report.Title);
        headingAt = report.TitleAt;
        tree.EditLayout(top).Margin.Bottom = HeadingPitch - SectionGap;
        const auto section = AddSection(Section::AboveRows);
        for (const auto& line : report.Lines)
        {
            if (line.Mark == ReportMark::Invisible)
            {
                continue;
            }
            const bool large = line.Style == ReportStyle::Rating;
            const bool message = line.Style == ReportStyle::Message;
            const auto pair = Box(tree, section, line.ID, { 312.f, large ? 36.f : 23.f });
            tree.EditLayout(pair).Margin.Top = line.Gap;
            const auto ink = line.Mark == ReportMark::Incomplete ? ShadedFromARGB(0xFFBB1308) : Shaded;
            const bool muted = line.Style == ReportStyle::Statistic || line.Style == ReportStyle::Caption;
            const auto caption = AddCaption(pair, line.Label, muted && line.Mark != ReportMark::Incomplete ? RowTint : ink, message ? 312.f : 0.f, large);
            if (large)
            {
                tree.Edit<Text>(caption)->Size = 30.f;
            }
            if (message)
            {
                tree.EditLayout(pair).Height = Length::Fit();
                tree.EditLayout(pair).Minimum.Y = HeadingPitch;
            }
            if (line.Value.ID || !line.Value.Value.empty())
            {
                const auto value = AddCaption(pair, line.Value, line.Mark == ReportMark::Unavailable ? RowTint : ink, 0.f, large);
                tree.EditLayout(value).Align.X = 1.f;
                if (large)
                {
                    tree.Edit<Text>(value)->Size = 30.f;
                }
            }
            if (line.Divider)
            {
                const auto rule = Box(tree, pair, "divider", { 312.f, 1.f });
                tree.EditLayout(rule).Align.Y = 1.f;
                tree.Add<Fill>(rule, Fill{ .Tint = Shaded });
                tree.EditLayout(pair).Margin.Bottom = SectionGap;
            }
            tree.EditTransform(pair).Visible = false;
            reveals.push_back({ pair, line.At });
        }
        std::ranges::stable_sort(reveals, {}, &Reveal::At);
    }

    void MissionReportScene::Update(const FrameTime& time, SceneInput& input)
    {
        MenuPageScene::Update(time, input);
        ShowHeading(heading, headingAt);
        while (next < reveals.size() && reveals[next].At <= GetTextFrame())
        {
            GetNodes().EditTransform(reveals[next++].Field).Visible = true;
        }
    }

    bool MissionReportScene::Confirm(black::FrontEnd& frontEnd, std::size_t)
    {
        MissionReportLeaving event;
        event.Page = pageKind;
        if (pageKind == MissionReport::Information)
        {
            event.Action = MenuCallback([](black::FrontEnd&)
            {
                return NativeOption::Queue("StartGame");
            });
        }
        else
        {
            const auto reward = NativeOption::Integer(game::NameHash("FENextRewardType"));
            event.NextReward = reward ? *reward : -1;
            if (event.NextReward >= 0 && event.NextReward <= 4)
            {
                event.Action = OpenPage{ pageKind != MissionReport::Unlocks && event.NextReward <= 2 ? "UnlockWeapons" : "Unlocks" };
            }
            else
            {
                event.Action = MenuCallback([](black::FrontEnd&)
                {
                    return NativeOption::Queue("StartAutosaveProfile");
                });
            }
        }
        GetRuntime().GetEvents().Publish(event);
        return Activate(frontEnd, event.Action);
    }

    bool MissionReportScene::GoBack(black::FrontEnd& frontEnd)
    {
        if (pageKind != MissionReport::Information)
        {
            return false;
        }
        MissionReportLeaving event;
        event.Page = pageKind;
        event.Back = true;
        event.Action = OpenPage{ "Difficulty" };
        GetRuntime().GetEvents().Publish(event);
        return Activate(frontEnd, event.Action);
    }
}
