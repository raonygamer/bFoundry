#include <foundry/ui/screens/MissionReportScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/PageEvents.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/ReportSweep.hpp>

#include <algorithm>
#include <array>
#include <cmath>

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
                lines.back().FlashLead = 10.f;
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
                constexpr float GroupGap = 4.f;
                lines[first].Gap = GroupGap;
                lines.push_back({ "total", MenuLabel::GameString("$FE_OBJECTIVESTOTAL"), Field("FE_OBJECTIVESTOTAL"), ReportStyle::Highlight, marks[Total] });
                lines.back().Gap = GroupGap;
                lines.push_back({ "status", Field("FE_MISSIONSTATUS"), {}, ReportStyle::Rating, marks[Status], 0.f, 0.f, true });
            }
            lines.push_back({ "enemies", MenuLabel::GameString("$FE_ENEMYCOUNT"), Field("FE_BODYCOUNT"), ReportStyle::Highlight, marks[Enemies] });
            lines.push_back({ "time", MenuLabel::GameString("$FE_MISSIONTIME"), Field("FE_MISSIONTIME"), ReportStyle::Highlight, marks[Time] });
            if (preview)
            {
                lines.push_back({ "difficulty", difficulty, {}, ReportStyle::Caption });
            }
            // ScoreNames starts with Main. ScoreTotals starts when Main stops at frame 29.
            static constexpr std::array FullScores = { 0, 13, 49, 83, 115, 145, 175, 205, 0, 323, 336 };
            static constexpr std::array EasyScores = { 0, 14, 17, 20, 23, 26, 29, 32, 0, 77, 80 };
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
                if (!preview)
                {
                    const auto start = report.Page == MissionReport::Easy ? EasyScores[index] : FullScores[index];
                    if (start)
                    {
                        lines[index].ValueLead = lines[index].At - static_cast<float>(29 + start);
                    }
                }
            }
        }

        /// Applies a single reveal pose without invalidating resting scene nodes.
        /// @param tree Report tree.
        /// @param field Caption, value, rule or flash.
        /// @param opacity Alpha relative to the field's ink.
        /// @param scale Stretch about the field's anchored pivot.
        void Pose(NodeTree& tree, NodeID field, float opacity, Point scale = { 1.f, 1.f })
        {
            const auto& previous = tree.GetTransform(field);
            if (previous.Opacity != opacity || previous.Scale != scale)
            {
                auto& transform = tree.EditTransform(field);
                transform.Opacity = opacity;
                transform.Scale = scale;
            }
        }

        /// The 19-frame zoom and double blink shared by the value and outcome clips.
        /// @param tree Report tree.
        /// @param field Text whose pivot faces its column edge.
        /// @param age Fractional frames from the play command.
        /// @param start Scale of the first transparent key.
        /// @param alpha Current objective or outcome modulation.
        void Impact(NodeTree& tree, NodeID field, float age, float start, float alpha)
        {
            const float approach = std::clamp(age / 14.f, 0.f, 1.f);
            const float zoom = std::lerp(start, 1.f, approach);
            const bool blink = (age >= 15.f && age < 16.f) || (age >= 17.f && age < 18.f);
            Pose(tree, field, alpha * (blink ? 0.3f : approach), { zoom, zoom });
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
        auto section = top;
        constexpr float Width = 312.f;
        constexpr float Indent = 20.f;
        const bool easy = pageKind == MissionReport::Easy;
        if (pageKind == MissionReport::Results || easy)
        {
            sheet = top;
            tree.EditLayout(sheet).Width = Length::Fixed(Width + Indent);
            auto& titleField = tree.EditLayout(tree.Parent(heading.Text));
            titleField.Width = Length::Fill();
            constexpr float ResultsGap = 50.f;
            titleField.Margin.Bottom = ResultsGap;
            tree.Add<ReportSweep>(sheet, ReportSweep{ .Easy = easy, .Frame = GetTextFrame() });
        }
        else
        {
            tree.EditLayout(top).Margin.Bottom = HeadingPitch - SectionGap;
            section = AddSection(Section::AboveRows);
        }
        for (const auto& line : report.Lines)
        {
            if (line.Mark == ReportMark::Invisible)
            {
                continue;
            }
            const bool large = line.Style == ReportStyle::Rating;
            const bool message = line.Style == ReportStyle::Message;
            const auto pair = Box(tree, section, line.ID, { Width, large ? 36.f : 23.f });
            tree.EditLayout(pair).Margin.Top = line.Gap;
            if (sheet)
            {
                tree.EditLayout(pair).Margin.Left = Indent;
            }
            auto& row = reveals.emplace_back();
            row.At = line.At;
            row.FlashLead = line.FlashLead;
            row.ValueLead = line.ValueLead;
            row.Outcome = sheet && large;
            if (row.Outcome)
            {
                tree.EditLayout(pair).Height = Length::Fixed(30.f);
                outcomeAt = row.At + 14.f;
            }
            row.Muted = sheet && line.Mark == ReportMark::Unavailable;
            const auto ink = line.Mark == ReportMark::Incomplete ? ShadedFromARGB(0xFFBB1308) : Shaded;
            const bool subdued = line.Style == ReportStyle::Statistic || line.Style == ReportStyle::Caption;
            row.Caption = AddCaption(pair, line.Label, subdued && line.Mark != ReportMark::Incomplete ? RowTint : ink, message ? Width : 0.f, large);
            tree.EditTransform(row.Caption).Pivot = { 0.f, 0.5f };
            if (large)
            {
                tree.Edit<Text>(row.Caption)->Size = 30.f;
            }
            if (message)
            {
                tree.EditLayout(pair).Height = Length::Fit();
                tree.EditLayout(pair).Minimum.Y = HeadingPitch;
            }
            if (line.Value.ID || !line.Value.Value.empty())
            {
                row.Value = AddCaption(pair, line.Value, !sheet && line.Mark == ReportMark::Unavailable ? RowTint : ink, 0.f, large);
                tree.EditLayout(row.Value).Align.X = 1.f;
                tree.EditTransform(row.Value).Pivot = { 1.f, 0.5f };
                if (large)
                {
                    tree.Edit<Text>(row.Value)->Size = 30.f;
                }
            }
            if (line.Divider)
            {
                row.Divider = Box(tree, pair, "divider", { Width, sheet ? 2.f : 1.f });
                tree.EditLayout(row.Divider).Align.Y = 1.f;
                tree.EditTransform(row.Divider).Pivot.X = easy ? 1.f : 0.f;
                tree.Add<Fill>(row.Divider, Fill{ .Tint = Shaded });
                tree.EditLayout(pair).Margin.Bottom = SectionGap;
            }
            constexpr float RowOverhang = 4.f;
            constexpr float OutcomeOverhang = 5.f;
            if (easy && !large)
            {
                row.Blink = tree.Create(pair, "blink");
                tree.EditLayout(row.Blink).Height = Length::Fixed(19.f);
                tree.EditLayout(row.Blink).Margin.Top = -RowOverhang;
                tree.EditLayout(row.Blink).Width = Length::Fraction(270.f / Width);
                tree.Add<Fill>(row.Blink, Fill{ .Tint = Shaded });
            }
            else if (sheet)
            {
                row.Wipe = MakeHeading(pair, row.Caption);
                auto& wipe = tree.EditLayout(row.Wipe.Flash);
                wipe.Height = Length::Fixed(large ? 32.f : 19.f);
                wipe.Margin.Top = large ? -OutcomeOverhang : -RowOverhang;
                if (!large)
                {
                    wipe.Width = Length::Fraction(0.77f);
                }
            }
        }
    }

    void MissionReportScene::ShowResult(const Reveal& row, float frame)
    {
        auto& tree = GetNodes();
        const float age = frame - row.At;
        const float ink = row.Muted ? 0.5f : 1.f;
        const bool easy = pageKind == MissionReport::Easy;
        if (row.Outcome)
        {
            const float shimmer = 1.f - 0.7f * std::min(pulse / 23.f, (45.f - pulse) / 22.f);
            Impact(tree, row.Caption, age, 3.f, ink * shimmer);
        }
        else
        {
            Pose(tree, row.Caption, age >= 0.f ? ink : 0.f);
        }
        if (row.Value)
        {
            if (sheet)
            {
                Impact(tree, row.Value, age + row.ValueLead, 3.5f, ink);
            }
            else
            {
                Pose(tree, row.Value, age >= 0.f ? ink : 0.f);
            }
        }
        if (row.Divider)
        {
            float length = 1.f;
            if (row.Outcome)
            {
                length = easy ? Eased(Curve::EaseIn, (age - 15.f) / 16.f) : Eased(Curve::EaseOut, (age - 3.f) / 12.f);
            }
            Pose(tree, row.Divider, age >= 0.f ? 1.f : 0.f, { length, 1.f });
        }
        if (row.Wipe.Flash)
        {
            // ScoreNames starts an ordinary wipe before its text. The rating flashes on impact.
            ShowFlash(row.Wipe, row.Outcome ? age - 15.f : age + row.FlashLead);
        }
        if (row.Blink)
        {
            Pose(tree, row.Blink, RowFlashOpacity(age));
        }
    }

    void MissionReportScene::Update(const FrameTime& time, SceneInput& input)
    {
        const float previous = GetTextFrame();
        MenuPageScene::Update(time, input);
        const float frame = GetTextFrame();
        float lead = 0.f;
        if (sheet)
        {
            lead = pageKind == MissionReport::Easy ? 5.f : 10.f;
            if (frame != previous)
            {
                GetNodes().Edit<ReportSweep>(sheet)->Frame = frame;
            }
            if (!interface::MenuTiming::HasAnimations())
            {
                pulse = 0.f;
            }
            else if (frame >= outcomeAt)
            {
                pulse = std::fmod(pulse + std::min(GetFrameStep(), frame - outcomeAt), 45.f);
            }
        }
        ShowHeading(heading, headingAt, lead);
        for (const auto& row : reveals)
        {
            ShowResult(row, frame);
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
