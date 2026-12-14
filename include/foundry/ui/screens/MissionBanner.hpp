#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

namespace foundry::ui::screens
{
    /// Fired once when the large mission status text reaches its resting scale.
    struct MissionBannerShown final : events::EventOf<MissionBannerShown>
    {
        static constexpr std::string_view Name = "foundry.mission-banner.shown"; ///< Event bus key.
        bool Complete = false;                                                   ///< True on the demo completion screen, false on mission failure.
        bool Shake = false;                                                      ///< Suppress or request the game's screen shake at impact.
    };

    /// Shared large status announcement from the InGameOn movies.
    class FOUNDRY_API MissionBanner
    {
    public:
        /// Builds the backdrop and centred announcement below the menu layers.
        ///
        /// @param tree Page receiving the announcement.
        /// @param success True for the demo completion message and logo.
        MissionBanner(scene::NodeTree& tree, bool success);

        /// Shows the movie frame, including the settling pulse and backdrop fade.
        ///
        /// @param tree Original page nodes.
        /// @param frame Time in movie frames since the page opened.
        /// @param animate Whether to run the approach and impact effects.
        void Show(scene::NodeTree& tree, float frame, bool animate);

        /// Consumes the pending impact request on the front end update.
        ///
        /// @return Whether to queue the game's shake callback.
        bool TakeShake();

    private:
        scene::NodeID backdrop; ///< Full display curtain.
        scene::NodeID logo;     ///< Demo logo, which echoes the caption impact one frame later.
        scene::NodeID caption;  ///< Text in the game's title face.
        GameStringText label;   ///< Current localized content.
        bool complete;          ///< Demo message stays on screen.
        bool shake = false;     ///< Impact waiting for a front end update.
        bool landed = false;    ///< Impact event dispatched.
    };
}
