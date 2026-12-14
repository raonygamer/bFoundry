#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>
#include <foundry/ui/screens/ProfileKeyboard.hpp>

namespace foundry::ui::screens
{
    /// Published before building the operator name keyboard.
    struct KeyboardBuilding final : events::EventOf<KeyboardBuilding>
    {
        static constexpr std::string_view Name = "foundry.keyboard.building"; ///< Event bus key.
        std::string Initial;                                                  ///< UTF-8 name supplied by the profile group.
        std::size_t Focus = ProfileKeyboard::Done;                            ///< Preferred initial key.
    };

    /// Reports a change to the name, caret or keyboard layer.
    struct KeyboardEdited final : events::EventOf<KeyboardEdited>
    {
        static constexpr std::string_view Name = "foundry.keyboard.edited"; ///< Event bus key.

        /// @param keyboard Live editor borrowed for this callback.
        /// @param key Key responsible for the change.
        KeyboardEdited(const ProfileKeyboard& keyboard, std::size_t key) :
            Keyboard(keyboard),
            Key(key)
        {
        }

        const ProfileKeyboard& Keyboard; ///< State after the edit.
        std::size_t Key;                 ///< Key index, including Backspace for the back action.
    };

    /// Allows a mod to decline submission before the original game validates a name.
    struct KeyboardSubmitting final : events::EventOf<KeyboardSubmitting>
    {
        static constexpr std::string_view Name = "foundry.keyboard.submitting"; ///< Event bus key.
        std::string_view Text;                                                  ///< Borrowed UTF-8 name for FE_KeyBoardDone.
        bool Cancel = false;                                                    ///< Leave the keyboard open.
    };

    /// Profile name input using the full VirtualKeyboard grid and the menu's rail and command clocks.
    class FOUNDRY_API VirtualKeyboardScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "VirtualKeyboard"; ///< Original movie name.

        /// Checks that the active storage group can accept or cancel keyboard input.
        ///
        /// @param loaded Loaded movie name.
        /// @return Keyboard scene, or null for an unavailable group.
        static std::unique_ptr<PageScene> Make(GPointer<const char> loaded);

        /// Maps pointer gestures and controller commands onto the focused key.
        ///
        /// @param frontEnd Active page state.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    private:
        /// Layout nodes for one key.
        struct Button
        {
            scene::NodeID Edge;  ///< Key border and hit area.
            scene::NodeID Label; ///< Glyph or localized command.
        };

        /// Creates the board inside the aperture.
        ///
        /// @param setup Initial text and active key after mod contributions.
        explicit VirtualKeyboardScene(const KeyboardBuilding& setup);

        /// Builds the key rows and localized prompts.
        ///
        /// @param canvas Scaled aperture content.
        void Build(scene::NodeID canvas);

        /// Refreshes the character labels and layer commands.
        void ShowLayer();
        /// Updates the name, caret prefix and Back prompt after an edit.
        void ShowName();

        /// Changes the selected key and publishes a focus event.
        ///
        /// @param index Key under the pointer or at the next directional link.
        void Select(std::size_t index);

        /// Applies an edit, then updates the affected controls.
        ///
        /// @param key Editable key.
        /// @return Whether the editor changed.
        bool Edit(std::size_t key);

        /// Handles arrows through the keyboard's directional links.
        ///
        /// @param frontEnd Active front end.
        /// @param input Direction or button.
        /// @param shortcut Unused footer shortcut.
        /// @return True for directions.
        bool HandleInput(black::FrontEnd& frontEnd, black::MenuInput input, std::optional<std::size_t> shortcut) override;

        /// Activates the focused key or sends the name to the game's validation routine.
        ///
        /// @param frontEnd Game state.
        /// @param row Unused linear menu row.
        /// @return Whether the input was accepted.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Deletes a character, or cancels from an empty field.
        ///
        /// @param frontEnd Game state.
        /// @return Whether an edit or cancellation was accepted.
        bool GoBack(black::FrontEnd& frontEnd) override;

        /// Advances the rails, key fade and caret blink.
        ///
        /// @param time Scene time.
        /// @param input Unconsumed pointer gestures.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        ProfileKeyboard editor;                          ///< Name and layer for this visit.
        std::size_t selected;                            ///< Index into keys.
        scene::NodeID window;                            ///< Aperture between the moving rulers.
        scene::NodeID panel;                             ///< Board and prompts within the scaled window.
        scene::NodeID field;                             ///< Operator name.
        scene::NodeID caret;                             ///< Blinking insertion point.
        std::array<Button, ProfileKeyboard::Count> keys; ///< Reading order used by ProfileKeyboard.
        std::array<scene::NodeID, 3> footer;             ///< Select, confirm and back hit areas.
        GameStringText accents;                          ///< Accents or alphabet label.
        GameStringText symbols;                          ///< Symbols or alphabet label.
        GameStringText back;                             ///< Backspace while a name is present.
        std::string prefix;                              ///< UTF-8 name through the insertion point.
        scene::Surface measuredOn = {};                  ///< Surface used to measure the current prefix.
        scene::TextFont measuredFont;                    ///< Face that provided the cursor advance.
        float advance = 0.f;                             ///< Prefix width for the current text and surface.
        float blink = 0.f;                               ///< Elapsed blink cycle in seconds.
    };
}
