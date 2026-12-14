#pragma once

#include <foundry/ui/screens/MenuPageScene.hpp>

/// In-mission pages in BLACK's front end.
namespace foundry::ui::screens
{
    /// PauseMenuObjectives in PseMenu, displaying BLACK's counters and the focused objective's hint.
    ///
    /// @note The movie focuses Blackmail first and links Armament down to Destruction. Unrated categories
    ///       remain selectable for their hints.
    class FOUNDRY_API ObjectiveStatusScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "PauseMenuObjectives"; ///< Objectives Status destination.

        /// Builds the status page for the active pause group.
        ///
        /// @return Native page or null to retain the movie without its mission bindings.
        static std::unique_ptr<PageScene> Make();

        /// Reads totals and ratings after BLACK has refreshed the mission's objective strings.
        ///
        /// @param frontEnd Active pause group.
        void Prepare(black::FrontEnd& frontEnd) override;
        /// Updates the hint when keyboard, controller or pointer navigation changes focus.
        ///
        /// @param frontEnd Owner of the current input.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    protected:
        /// Returns to the pause menu in response to Confirm.
        ///
        /// @param frontEnd Active pause group.
        /// @param row Selected category.
        /// @return Whether the page request succeeded.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;
        /// Returns to the pause menu.
        ///
        /// @param frontEnd Active pause group.
        /// @return Whether the page request succeeded.
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        /// Lays out the totals and hint around the list.
        ///
        /// @param design Menu design containing the category labels.
        explicit ObjectiveStatusScene(const MenuPageDesign& design);

        /// Adds a label and its right-aligned mission counter.
        ///
        /// @param parent Section above or below the list.
        /// @param label Localized name of the total.
        /// @return Text node for the number.
        scene::NodeID AddTotal(scene::NodeID parent, const MenuLabel& label);

        scene::NodeID target;             ///< Target for the mission and difficulty.
        scene::NodeID total;              ///< Progress across the applicable categories.
        scene::NodeID hint;               ///< Localized explanation of the focused category.
        std::optional<std::size_t> shown; ///< Row whose hint is currently displayed.
    };
}
