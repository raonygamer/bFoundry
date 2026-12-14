#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/PageScene.hpp>

namespace foundry::ui
{
    class FrontEndPageRegistry;
}

namespace foundry::ui::screens
{
    /// Loading variants selected by the title at 0x122E89.
    enum class BriefingPage
    {
        Easy,  ///< Only the primary objective.
        Hard,  ///< Target count on Normal and Hard.
        Black, ///< Black Ops completion target.
    };

    /// Editable localized text for a single mission load.
    struct BriefingBuilding final : events::EventOf<BriefingBuilding>
    {
        static constexpr std::string_view Name = "foundry.briefing.building"; ///< Event bus key.

        BriefingPage Page = BriefingPage::Easy; ///< Selected variant.
        std::string Title;                      ///< Mission briefing heading.
        std::string Level;                      ///< Name of the level being loaded.
        std::string Difficulty;                 ///< Current difficulty caption.
        std::string Objective;                  ///< Objective target heading.
        std::string Primary;                    ///< Primary completion requirement.
        std::string Secondary;                  ///< Optional secondary target.
        std::string Hint;                       ///< Loading tip.
    };

    /// Mission information above the animated loading screen.
    class FOUNDRY_API BriefingScene final : public PageScene
    {
    public:
        /// Registers all three loading overlays.
        /// @param pages Front end registry.
        static void Install(FrontEndPageRegistry& pages);

    private:
        /// Reads the current loading strings and publishes them before layout.
        /// @param kind Requested game overlay.
        /// @return A scene for this load.
        static std::unique_ptr<PageScene> Make(BriefingPage kind);

        /// Builds a report scaled with the loading bar.
        /// @param briefing Text for this visit.
        explicit BriefingScene(const BriefingBuilding& briefing);
    };
}
