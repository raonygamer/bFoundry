#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

#include <optional>
#include <vector>

namespace foundry::ui::screens
{
    /// A mission difficulty or an additional action supplied by a mod.
    struct DifficultyChoice
    {
        MenuButton Button;                  ///< Stable ID, caption and action on confirmation.
        std::optional<unsigned> Difficulty; ///< Original game index from Easy (0) to Black Ops (3), if applicable.
        bool Available = true;              ///< Exclude locked choices from keyboard, gamepad and pointer input.
        bool Completed = false;             ///< Fill the centre of the mission completion marker.
        /// Draw the mission completion marker without a game index, for a difficulty a mod adds.
        ///
        /// @note Choices with a game index always draw it.
        bool Marked = false;
    };

    /// Published before building the difficulty list for the selected mission.
    struct DifficultyMenuBuilding final : events::EventOf<DifficultyMenuBuilding>
    {
        static constexpr std::string_view Name = "foundry.difficulty.building"; ///< Event bus key.

        std::vector<DifficultyChoice> Choices; ///< Reorder or extend with mod-prefixed button IDs.
        std::string Focus;                     ///< ID to select, falling back to the first available choice.
    };

    /// Published on entry and after each focus change, once BLACK has formatted the preview.
    struct DifficultyPreview final : events::EventOf<DifficultyPreview>
    {
        static constexpr std::string_view Name = "foundry.difficulty.preview"; ///< Event bus key.

        /// Borrows a row for the duration of the event.
        ///
        /// @param choice Current button and mission progress.
        explicit DifficultyPreview(const DifficultyChoice& choice) noexcept :
            Choice(choice)
        {
        }

        const DifficultyChoice& Choice; ///< Entry receiving focus.
        std::string Description;        ///< Localized text for the area below the list. Mods may replace it.
    };

    /// The campaign difficulty page. BLACK remains responsible for starting the selected level.
    class FOUNDRY_API DifficultyScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "Difficulty"; ///< FEMain movie name.

        /// Reads the selected mission's progress and publishes DifficultyMenuBuilding.
        ///
        /// @param movie Registered movie name.
        /// @return The page, or null to keep Apt when the group lacks its native bindings.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Starts the reveal and requests the initial description.
        ///
        /// @param frontEnd Current title front end.
        void Prepare(black::FrontEnd& frontEnd) override;

        /// Synchronizes the preview after navigating by any supported device.
        ///
        /// @param frontEnd Current title front end.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    private:
        /// Lays out the final choices after subscribers have edited the list.
        ///
        /// @param design Heading, captions, focus and footer.
        /// @param entries Choices in display order.
        DifficultyScene(const MenuPageDesign& design, std::vector<DifficultyChoice> entries);

        /// Plays the final caption reveal after the four row flashes.
        ///
        /// @param time Scene clock.
        /// @param input Remaining pointer input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        /// Refreshes the active description through the game's UpdateDificulty binding at 0x11B7F0.
        void Preview();

        /// Dispatches the selected choice once, leaving any page unload to the game.
        ///
        /// @param frontEnd Active front end.
        /// @param row Display index of the confirmed choice.
        /// @return Whether the action was accepted.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Lets DifficultyBack choose between the new profile menu and the map.
        ///
        /// @param frontEnd Active front end.
        /// @return Whether the request was queued.
        bool GoBack(black::FrontEnd& frontEnd) override;

        std::vector<DifficultyChoice> choices; ///< One per visible or scrolling row.
        std::optional<std::size_t> preview;    ///< Row whose text is displayed.
        scene::NodeID description;             ///< Wrapped game or mod description.
    };
}
