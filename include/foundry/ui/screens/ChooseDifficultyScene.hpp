#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

namespace foundry::ui::screens
{
    /// Editable labels for the separate Normal/Hard difficulty setting.
    struct DifficultySettingBuilding final : events::EventOf<DifficultySettingBuilding>
    {
        static constexpr std::string_view Name = "foundry.difficulty-setting.building"; ///< Event bus key.

        MenuLabel Normal = MenuLabel::GameString("$FE_NORMAL");             ///< First choice.
        MenuLabel Hard = MenuLabel::GameString("$FE_HARD");                 ///< Second choice.
        MenuLabel Warning = MenuLabel::GameString("$FE_DIFFICULTYWARNING"); ///< Progress warning.
        bool HardAvailable = false;                                         ///< Whether Hard can be selected.
    };

    /// A change to the live setting, including its confirmation or reversal.
    struct DifficultySettingChanged final : events::EventOf<DifficultySettingChanged>
    {
        static constexpr std::string_view Name = "foundry.difficulty-setting.changed"; ///< Event bus key.

        /// Operation that changed the setting or its pending state.
        enum class Stage
        {
            Preview,
            Warning,
            Accepted,
            Reverted,
        };

        Stage Step = Stage::Preview; ///< Current operation.
        int Original = 0;            ///< Game setting at entry.
        int Current = 0;             ///< Game setting after this step.
    };

    /// The standalone ChooseDifficulty setting, separate from the campaign difficulty list.
    class FOUNDRY_API ChooseDifficultyScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "ChooseDifficulty"; ///< FEMain movie name.

        /// Reads the current difficulty and whether Hard is available.
        /// @param movie Name supplied by the registry.
        /// @return Page when the game exposes the difficulty bindings.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Routes mouse and game input to the active pair of choices.
        /// @param frontEnd Active game front end.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    private:
        /// Creates the horizontal choice and the movie's centered warning.
        /// @param original Difficulty before previewing changes.
        /// @param setting Text and availability for this visit.
        ChooseDifficultyScene(int original, const DifficultySettingBuilding& setting);

        /// Updates the modal selector and the choice highlights.
        void Refresh();

        /// Selects one of the warning buttons.
        /// @param index Zero for Yes or one for No.
        void FocusWarning(std::size_t index);

        /// Sends the game state after a successful change.
        /// @param step Change just applied.
        void Notify(DifficultySettingChanged::Stage step) const;

        /// Handles directions on either the setting or its confirmation.
        /// @param frontEnd Active game front end.
        /// @param input Requested action.
        /// @param shortcut Footer position.
        /// @return Whether input was handled.
        bool HandleInput(black::FrontEnd& frontEnd, black::MenuInput input, std::optional<std::size_t> shortcut) override;

        /// Opens the warning, keeps a change or restores the original value.
        /// @param frontEnd Active game front end.
        /// @param row Single setting row.
        /// @return Whether the action succeeded.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Requests the same confirmation on leaving with a change.
        /// @param frontEnd Active game front end.
        /// @return Whether the action succeeded.
        bool GoBack(black::FrontEnd& frontEnd) override;

        int original;                           ///< Original value, including Easy or Black Ops.
        int current;                            ///< Most recent successful preview.
        bool hardAvailable;                     ///< Second choice can be focused.
        bool asking = false;                    ///< Warning owns input.
        std::size_t answer = 1;                 ///< No by default.
        scene::NodeID popup;                    ///< Centered warning layer.
        std::array<scene::NodeID, 2> choices;   ///< Horizontal labels.
        std::array<scene::NodeID, 2> answers;   ///< Yes and No labels.
        std::array<scene::NodeID, 2> selectors; ///< Warning bars behind each answer.
    };
}
