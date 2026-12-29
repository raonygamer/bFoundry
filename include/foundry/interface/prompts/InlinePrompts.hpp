#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/controls/GamepadLayout.hpp>

#include <foundry/GPointer.hpp>

#include <foundry/host/Input.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::i18n
{
    class Catalog;
    class GameText;
}

namespace foundry::input
{
    class Controls;
}

namespace foundry::interface
{
    class PromptAtlas;

    /// The buttons the game's text names as it asks for one, shown as bound: the front end's hints, "PRESS X :",
    /// and the pickups' prompts on the HUD, as the key bound or the controller's button, as artwork where the
    /// atlas has it. The game's own prompts are made again as the bindings or the device in use change.
    class FOUNDRY_API InlinePrompts
    {
    public:
        /// Connects pickup and hint substitution to borrowed services that outlive all registered callbacks.
        ///
        /// @param promptAtlas Icon source for controller and keyboard prompts.
        /// @param playerControls Active mappings and device selection.
        /// @param textCatalog Provider for localized hint wording.
        InlinePrompts(const PromptAtlas& promptAtlas, input::Controls& playerControls, const i18n::Catalog& textCatalog) noexcept :
            atlas(promptAtlas),
            controls(playerControls),
            catalog(textCatalog)
        {
        }

        /// Keeps substitution callbacks bound to one owner of the pickup slots.
        InlinePrompts(const InlinePrompts&) = delete;
        /// Keeps substitution callbacks bound to one owner of the pickup slots.
        InlinePrompts& operator=(const InlinePrompts&) = delete;

        /// Registers the hint text substitutions.
        ///
        /// @note The callbacks borrow this object and must stop before destruction.
        /// @param text Game text service retaining the substitutions.
        /// @return False if the game cannot rebuild its text or any hint is already bound.
        bool Bind(i18n::GameText& text);

        /// Refreshes changed bindings while preserving slots the game replaced and restoring originals for
        /// missing or oversized labels.
        ///
        /// @note Run on the title thread each front-end update. A failed guest allocation leaves the update
        ///       pending for retry.
        void Update();

    private:
        /// What the prompts are written for.
        struct FOUNDRY_API Bindings
        {
            bool Keyboard = false; ///< Whether prompts should use desktop key bindings.
            /// Controller layout whose artwork was selected.
            foundry::host::ControllerFamily Family = foundry::host::ControllerFamily::Generic;
            std::uint64_t Revision = 0; ///< Last observed version of this device’s mapping.
            input::GamepadLayout Pad;   ///< Physical mapping used for controller prompts.

            /// Compares only the settings affecting the selected device.
            ///
            /// @param other Snapshot to compare.
            /// @return True for identical input modes with equal keyboard revisions or equal controller families
            ///         and mappings.
            bool operator==(const Bindings& other) const noexcept;
        };

        /// Replacement string and its required padding convention.
        struct ButtonText
        {
            std::string Label; ///< UTF-8 icon character or readable button name.
            /// Whether Label is the atlas's character, not a name.
            bool Glyph = false;
        };

        /// Captures the values affecting prompt selection.
        ///
        /// @param keyboard Capture keyboard bindings when true and controller bindings otherwise.
        /// @return A snapshot for comparing consecutive updates.
        Bindings GetBindings(bool keyboard) const;
        /// Chooses artwork for a bound action, trying a generic keycap before plain text.
        ///
        /// @param action Gamepad action index.
        /// @param bindings Input mode and controller mapping to use.
        /// @return The glyph or fallback name, empty for an unbound input.
        ButtonText Button(std::int32_t action, const Bindings& bindings) const;
        /// Resolves the live assignment for a localized hint.
        ///
        /// @param id Game string identifier.
        /// @return A thread-local view until this thread next requests that hint, empty for an unknown or unbound
        ///         action.
        std::string_view HintButton(std::uint32_t id) const;
        /// Formats a localized press instruction with the chosen button.
        ///
        /// @param gameHint Original title text.
        /// @param button Key name or inline icon.
        /// @return The replacement when it fits in fewer than 32 bytes, or the original hint.
        std::string HintText(std::string_view gameHint, std::string_view button) const;

        const PromptAtlas& atlas;     ///< Borrowed icon lookup used by Button.
        input::Controls& controls;    ///< Current device and binding source.
        const i18n::Catalog& catalog; ///< Localization source for the press instruction.
        std::optional<Bindings> last; ///< Bindings for which the guest slots were last written.
        /// The pickups' prompts, a slot each, in the game's memory, kept for the process.
        GPointer<char> storage;
        /// Initial title pointers restored when replacements cannot fit.
        std::array<GPointer<const char>, 4> original = {};
    };
}
