#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/apt/Script.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::ui
{
    /// Accesses the ActionScript objects used by the front end's buttons.
    ///
    /// @note Use on the title's thread during the front end update. The level 4 movies keep mFocusButton on
    ///       MyMenu, link neighbours through buttonUp and buttonDown, and highlight each button's movieClip.
    class FOUNDRY_API MenuScript
    {
    public:
        /// Starts with an empty cache of guest strings.
        MenuScript() = default;

        /// Provides access to the Apt calls used for this menu.
        ///
        /// @return A reference owned by this adapter.
        apt::Script& GetScript() noexcept
        {
            return script;
        }

        /// Finds the current _level4 movie.
        ///
        /// @return Borrowed clip, or null when the animation pool or menu is unavailable.
        static GPointer<apt::CIH> GetRoot() noexcept;

        /// Looks up a defined member on an ActionScript value.
        ///
        /// @param object Object to search.
        /// @param name ActionScript member name.
        /// @return Borrowed member, or null for a missing object, absent member or undefined value.
        static GPointer<apt::Value> Member(GPointer<apt::Value> object, std::string_view name);

        /// Looks up a defined member on a clip.
        ///
        /// @param clip Clip to search.
        /// @param name ActionScript member name.
        /// @return Borrowed member, or null for a missing clip, absent member or undefined value.
        static GPointer<apt::Value> Member(GPointer<apt::CIH> clip, std::string_view name)
        {
            return Member(clip.As<apt::Value>(), name);
        }

        /// Looks up a character instance by its ActionScript name.
        ///
        /// @param object Object containing the clip.
        /// @param name Member to inspect.
        /// @return Borrowed instance or null for a missing or non-character member.
        static GPointer<apt::CIH> Clip(GPointer<apt::Value> object, std::string_view name);

        /// Looks up MyMenu on the active page.
        ///
        /// @return Borrowed menu object or null when absent.
        static GPointer<apt::Value> GetMenu() noexcept;
        /// Reads MyMenu's mFocusButton.
        ///
        /// @return Borrowed button or null when no focus is available.
        static GPointer<apt::Value> Focus() noexcept;

        /// Reuses a named clip or duplicates the source, stopping its timeline so it keeps the runtime's edits.
        ///
        /// @param parent Container receiving the clip.
        /// @param source Path from level zero to duplicate if needed.
        /// @param name Child name to look up or create.
        /// @param depth Display depth for a new copy.
        /// @return Borrowed clip, or null if duplication failed or the clip lacks a sprite.
        GPointer<apt::CIH> CopyClip(GPointer<apt::CIH> parent, std::string_view source, std::string_view name, std::int32_t depth);

        /// Copies a button's highlight handlers and frame so the new button highlights itself.
        ///
        /// @param clip Clip to turn into a button.
        /// @param model Existing button that supplies HighlightFrame, HighLight and UnHighLight.
        /// @return False if the model lacks a required member or a write failed. Earlier writes may remain.
        bool MakeButton(GPointer<apt::CIH> clip, GPointer<apt::Value> model);

        /// Wires two buttons through buttonDown and buttonUp if both exist.
        ///
        /// @param above Preceding button.
        /// @param below Following button.
        void Link(GPointer<apt::Value> above, GPointer<apt::Value> below);

        /// Invokes MyMenu.SetFocusButton with one Apt value.
        ///
        /// @param button Button to receive focus.
        /// @return True if dispatched, false for a null button or unavailable function or name.
        bool SetFocus(GPointer<apt::Value> button);

        /// Requests MyMenu's sound for moving focus or changing a choice.
        void PlayChange();
        /// Requests MyMenu's sound for a rejected action.
        void PlayError();
        /// Requests MyMenu's sound for leaving the page.
        void PlayBack();

        /// Drains queued Apt actions when available so duplicated clips finish frame setup before use.
        void RunActions();

    private:
        apt::Script script;   ///< Calls made against the active movie.
        apt::NameTable texts; ///< Interned guest strings for the focus call.
    };
}
