#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/scene/NodeBlueprint.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

#include <memory>
#include <string>
#include <vector>

/// Operator statistics supplied by BLACK and extended by mods.
namespace foundry::ui::screens
{
    /// One line of the profile, with its value aligned to the right.
    struct OperatorStatistic
    {
        std::string ID;          ///< Stable row name. Prefix additions with the contributing mod's ID.
        MenuLabel Label;         ///< Localized caption on the left.
        MenuLabel Value;         ///< Formatted statistic on the right.
        bool Emphasized = false; ///< White caption matching the value.
        /// Optional symbol after the value, as a rank's stars, sharing its highlight, reveal and clip.
        std::shared_ptr<const scene::NodeBlueprint> Suffix = nullptr;
        float SuffixWidth = 0.f; ///< Room Suffix takes after the value, including the gap.
    };

    /// Mutable profile snapshot, published after BLACK formats its statistics and before layout.
    ///
    /// @note Edit, add or reorder rows synchronously. The scene copies their labels on return.
    struct OperatorProfileBuilding final : events::EventOf<OperatorProfileBuilding>
    {
        static constexpr std::string_view Name = "foundry.operator-profile.building"; ///< Event bus key.

        MenuLabel Player;                     ///< Operator name under the title.
        std::vector<OperatorStatistic> Stats; ///< Lines in display order.
    };

    /// Read-only Operator Profile with the title movie's two exit prompts.
    class FOUNDRY_API OperatorProfileScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "OperatorProfile"; ///< FEMain movie name.

        /// Creates a page only when its profile group is available.
        ///
        /// @param movie Name supplied by the page registry.
        /// @return Replacement or null to let the original movie handle the visit.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Reads this profile's name, rank and lifetime totals.
        ///
        /// @note OperatorProfile.PagePrepare loops film 2 and invokes SetupOperatorProfileStrings
        ///       (0x11C480) to refresh the eight wide fields in FEMain.
        /// @param frontEnd Active title front end.
        void Prepare(black::FrontEnd& frontEnd) override;

    private:
        /// Reveals the player name with the second heading flash.
        ///
        /// @param time Presentation timing.
        /// @param input Unclaimed input from the scene stack.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        /// Creates the title and footer before profile data is available.
        OperatorProfileScene();

        /// Returns to the existing profile's title menu.
        ///
        /// @param frontEnd Owner of page navigation.
        /// @param row Unused on a page without selectable rows.
        /// @return Whether BLACK accepted the request.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;
        /// Leaves through the same page as Confirm.
        ///
        /// @param frontEnd Owner of page navigation.
        /// @return Whether BLACK accepted the request.
        bool GoBack(black::FrontEnd& frontEnd) override;

        Heading player; ///< Second heading in OperatorProfile.TextAnim.
    };
}
