#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

namespace foundry::ui
{
    class FrontEndPageRegistry;
}

namespace foundry::ui::screens
{
    /// The five campaign reports share the heading, two-column layout and movie clock.
    enum class MissionReport
    {
        Information,   ///< MissionModeSelect2 before starting a mission.
        Easy,          ///< Short results sequence.
        Results,       ///< Full results sequence.
        Unlocks,       ///< Level and special rewards.
        UnlockWeapons, ///< Other completion rewards.
    };

    /// Formatting of a data row.
    enum class ReportStyle
    {
        Statistic, ///< Subdued caption and white value.
        Highlight, ///< White caption and value.
        Caption,   ///< Subdued caption on its own.
        Rating,    ///< Large rating or mission outcome.
        Message,   ///< Multiline reward explanation.
    };

    /// Appearance requested by BLACK through SetObjectiveAppearance.
    enum class ReportMark
    {
        Unavailable,
        Complete,
        Incomplete,
        Invisible,
    };

    /// A single report line with its reveal time on the page's clock.
    struct ReportLine
    {
        std::string ID;                             ///< Stable name scoped to this report.
        MenuLabel Label;                            ///< Left caption.
        MenuLabel Value;                            ///< Right-aligned score.
        ReportStyle Style = ReportStyle::Statistic; ///< Typography.
        ReportMark Mark = ReportMark::Complete;     ///< Game assessment.
        float At = 0.f;                             ///< Reveal frame.
        float Gap = 0.f;                            ///< Space above this line in stage units.
        bool Divider = false;                       ///< Horizontal rule below the line.
    };

    /// Editable report after the game has formatted all values and before layout.
    struct MissionReportBuilding final : events::EventOf<MissionReportBuilding>
    {
        static constexpr std::string_view Name = "foundry.mission-report.building"; ///< Event bus key.

        MissionReport Page = MissionReport::Results; ///< Source of the data.
        MenuLabel Title;                             ///< Level name or congratulations.
        float TitleAt = 0.f;                         ///< Frame of the heading flash.
        std::vector<ReportLine> Lines;               ///< Ordered rows. Prefix new IDs with the contributor's mod ID.
    };

    /// Sent before leaving a report. Replace Action to insert a page or run a callback.
    struct MissionReportLeaving final : events::EventOf<MissionReportLeaving>
    {
        static constexpr std::string_view Name = "foundry.mission-report.leaving"; ///< Event bus key.

        MissionReport Page = MissionReport::Results; ///< Report being acknowledged.
        bool Back = false;                           ///< Returning from mission information.
        int NextReward = -1;                         ///< BLACK's pending reward type, if any.
        MenuAction Action;                           ///< Destination or game action.
    };

    /// Replays BLACK's results and reward sequences using values from the front end.
    class FOUNDRY_API MissionReportScene final : public MenuPageScene
    {
    public:
        /// Registers each movie by its original name.
        /// @param pages Runtime page registry.
        static void Install(FrontEndPageRegistry& pages);

        /// Formats this visit's report and starts the front end film.
        /// @param frontEnd Active game front end.
        void Prepare(black::FrontEnd& frontEnd) override;

    private:
        /// Field group revealed together by the movie.
        struct Reveal
        {
            scene::NodeID Field; ///< Row containing the label and value.
            float At;            ///< First visible frame.
        };

        /// Configures the rulers and footer for the requested page.
        /// @param kind Original movie.
        explicit MissionReportScene(MissionReport kind);

        /// Builds the stable report group and its per-row reveal schedule.
        /// @param report Editable content after mod dispatch.
        void LayoutReport(const MissionReportBuilding& report);

        /// Shows the heading flash and reveals scores on the shared menu clock.
        /// @param time Presentation timing.
        /// @param input Unclaimed scene input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        /// Starts a mission, advances rewards or asks the game to save.
        /// @param frontEnd Active game front end.
        /// @param row Unused on reports.
        /// @return Whether the action ran.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Returns to difficulty selection from mission information.
        /// @param frontEnd Active game front end.
        /// @return Whether the action ran.
        bool GoBack(black::FrontEnd& frontEnd) override;

        MissionReport pageKind;      ///< Movie this visit replaces.
        Heading heading;             ///< Title with its flash.
        float headingAt = 0.f;       ///< First frame of the flash.
        std::vector<Reveal> reveals; ///< Fields in reveal order.
        std::size_t next = 0;        ///< First pending reveal.
    };
}
