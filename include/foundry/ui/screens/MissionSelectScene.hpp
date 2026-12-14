#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>
#include <foundry/ui/screens/MissionMap.hpp>

namespace foundry::ui::screens
{
    /// A selectable mission on the campaign map.
    struct MissionChoice
    {
        unsigned Level;    ///< Zero-based campaign index accepted by LevelSelect.
        MenuAction Action; ///< Confirm destination, normally Difficulty.
    };

    /// Published once per visit with the missions the profile has unlocked.
    struct MissionSelectBuilding final : events::EventOf<MissionSelectBuilding>
    {
        static constexpr std::string_view Name = "foundry.mission-select.building"; ///< Event bus key.
        std::vector<MissionChoice> Choices;                                         ///< In navigation order. Only existing campaign indices are valid.
        unsigned Level = 0;                                                         ///< Initial level, falling back to the first choice still present.
    };

    /// Published after LevelSelect has updated mission progress, before the caption is displayed.
    struct MissionPreview final : events::EventOf<MissionPreview>
    {
        static constexpr std::string_view Name = "foundry.mission-select.preview"; ///< Event bus key.
        std::optional<unsigned> Previous;                                          ///< Previous campaign index, empty for the opening selection.
        unsigned Level = 0;                                                        ///< Current campaign index, independent of navigation order.
        std::string Caption;                                                       ///< Editable copy of BLACK's level name and rating.
    };

    /// MissionModeSelect with a movable map and a two-line game heading.
    class FOUNDRY_API MissionSelectScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "MissionModeSelect"; ///< Campaign movie name.

        /// Reads the unlock links and loads the map for this visit.
        ///
        /// @param movie Registered movie name.
        /// @return New scene or null to retain the movie when its resources are unavailable.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Starts the front end's looping film and selects the profile's active level.
        ///
        /// @param frontEnd Front end owning the map.
        void Prepare(black::FrontEnd& frontEnd) override;

    private:
        /// Builds the map and the heading stack with the shared prompts and rulers.
        ///
        /// @param map Photos and scan artwork borrowed for this visit.
        /// @param menu Entries after mod contributions.
        MissionSelectScene(const MissionMap& map, MissionSelectBuilding menu);

        /// Updates the map surface, matching the clipping aperture to the animated rails.
        ///
        /// @param time Current scene clock.
        /// @param input Unconsumed pointer input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        /// Handles the movie's horizontal directions and the equivalent vertical and wheel input.
        ///
        /// @param frontEnd Front end supplying the command.
        /// @param input Normalized press.
        /// @param shortcut Optional footer action.
        /// @return Whether the map handled this press.
        bool HandleInput(black::FrontEnd& frontEnd, black::MenuInput input, std::optional<std::size_t> shortcut) override;

        /// Calls LevelSelect at 0x11B890 once per selection and publishes MissionPreview.
        ///
        /// @param index Valid position in the navigation order.
        void Select(std::size_t index);

        /// Follows the selected mission's action.
        ///
        /// @param frontEnd Front end accepting the destination.
        /// @param row Unused on the map.
        /// @return Whether a destination accepted the mission.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Returns to the continuing profile's title menu.
        ///
        /// @param frontEnd Front end accepting the page.
        /// @return Whether the game accepted navigation.
        bool GoBack(black::FrontEnd& frontEnd) override;

        std::vector<MissionChoice> choices; ///< Navigable missions in display order.
        std::size_t current = 0;            ///< Current index in choices.
        bool selected = false;              ///< LevelSelect has populated the game's variables.
        scene::NodeID window;               ///< The map between the rails.
        Heading title;                      ///< Mission Select in the title face.
        Heading level;                      ///< Name and rating supplied by the game.
    };
}
