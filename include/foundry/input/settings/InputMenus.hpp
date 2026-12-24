#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/controls/ModAction.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace foundry
{
    class Settings;
}

namespace foundry::i18n
{
    class GameText;
}

namespace foundry::ui::options
{
    class OptionCatalog;
    struct OptionPage;
}

namespace foundry::input
{
    class Controls;

    /// Builds INPUT in place of CONTROLLER SETUP in the title and pause menus, including device settings and
    /// binding capture.
    ///
    /// @note Used on the title thread. Keep the controller alive until all page callbacks are gone.
    class FOUNDRY_API InputMenus
    {
    public:
        /// Connects page actions to live controls and persistence.
        ///
        /// @param inputControls Borrowed input services.
        /// @param store Settings saved on page close.
        InputMenus(Controls& inputControls, Settings& store) noexcept :
            controls(inputControls),
            settings(store)
        {
        }

        /// Keeps page callbacks tied to the original capture state.
        InputMenus(const InputMenus&) = delete;
        /// Keeps page callbacks tied to the original capture state.
        InputMenus& operator=(const InputMenus&) = delete;

        /// Registers the input pages and relabels the game's CONTROLLER SETUP entry.
        ///
        /// @param options Catalog retaining the pages.
        /// @param text Game string replacements used for the title menu.
        void Add(ui::options::OptionCatalog& options, i18n::GameText& text);

        /// Snapshot the registered actions on entry. Indices remain stable while the menu is open.
        void Refresh();

        /// @param keyboard Whether to use desktop action order.
        /// @return Number of title and mod actions.
        std::size_t Count(bool keyboard) const noexcept;

        /// @param keyboard Whether to use desktop action order.
        /// @param index Action in that order.
        /// @return Caption key, including the mod's own localization domain.
        std::string_view Label(bool keyboard, std::size_t index) const noexcept;

        /// @param index Desktop action.
        /// @param slot First or alternate binding.
        /// @return Saved key chord.
        KeyChord Keys(std::size_t index, unsigned slot) const;

        /// @param index Controller action.
        /// @return Saved physical buttons.
        ButtonMask Buttons(std::size_t index) const;

        /// @param index Desktop action.
        /// @param slot First or alternate binding.
        /// @param keys Chord to store, or empty to clear.
        /// @return Whether the assignment is valid for this action.
        bool SetKeys(std::size_t index, unsigned slot, KeyChord keys);

        /// @param index Controller action.
        /// @param buttons Chord to store, or zero to clear.
        /// @return Whether the assignment was accepted.
        bool SetButtons(std::size_t index, ButtonMask buttons);

        /// @param gesture Index relative to the first touch gesture.
        /// @return Controller action or an empty result for an unassigned or absent target.
        std::optional<std::size_t> GetGesture(std::size_t gesture) const;

        /// @param gesture Index relative to the first touch gesture.
        /// @param index Target action, or an empty result to clear.
        void SetGesture(std::size_t gesture, std::optional<std::size_t> index);

        /// @param keyboard Restore the desktop or controller assignments, retaining calibration.
        void Reset(bool keyboard);

    private:
        /// @return Mouse and movement settings.
        std::shared_ptr<ui::options::OptionPage> MousePage();
        /// @return Controller axes and feedback.
        std::shared_ptr<ui::options::OptionPage> GeneralPage();
        /// @return DualSense trigger configuration.
        std::shared_ptr<ui::options::OptionPage> TriggerPage();
        /// @return Gyroscope calibration and sensitivity.
        std::shared_ptr<ui::options::OptionPage> GyroPage();

        Controls& controls;                   ///< Devices and physical assignments.
        Settings& settings;                   ///< Persisted by the enclosing options page.
        std::vector<ModAction::Binding> mods; ///< Mod labels in registration order.
    };
}
