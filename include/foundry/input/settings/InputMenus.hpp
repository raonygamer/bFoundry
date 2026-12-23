#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/FrontEnd.hpp>
#include <foundry/input/controls/GamepadLayout.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>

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

    private:
        /// Where a key's capture is: waiting for the keys held as it began to be let go, for a key, or for the
        /// key bound to be let go.
        enum class Capture
        {
            Idle,    ///< Normal page navigation.
            Release, ///< Wait for controls held at entry to be released.
            Listen,  ///< Accept the next named key or Escape to cancel.
            Finish   ///< Wait for release before resuming navigation.
        };

        /// Builds sensitivity, inversion and hold-to-aim rows.
        ///
        /// @return New mouse options page.
        std::shared_ptr<ui::options::OptionPage> MousePage();
        /// Builds key assignments, capture handling and walking speed.
        ///
        /// @return New keyboard options page.
        std::shared_ptr<ui::options::OptionPage> KeyboardPage();
        /// Builds controller sensitivity, dead zone and vibration controls.
        ///
        /// @return New general controller page.
        std::shared_ptr<ui::options::OptionPage> GeneralPage();
        /// Builds adaptive controller effect controls.
        ///
        /// @return New page for global and per-profile settings.
        std::shared_ptr<ui::options::OptionPage> TriggerPage();
        /// Builds physical controller assignments and capture handling.
        ///
        /// @return New button bindings page.
        std::shared_ptr<ui::options::OptionPage> BindingPage();
        /// Builds motion control and calibration options.
        ///
        /// @return New gyroscope settings page.
        std::shared_ptr<ui::options::OptionPage> GyroPage();

        /// Formats the user's layout labels for one action.
        ///
        /// @param action Index in KeyboardLayout::Actions.
        /// @return Uppercase labels separated by slashes or empty when unbound.
        std::string KeyLabel(std::size_t action) const;

        /// Handles Delete and advances or cancels key capture.
        ///
        /// @param row Highlighted row index.
        /// @param input Menu command, including Back to cancel.
        /// @return True if clearing a binding or consuming input during capture.
        bool KeyboardCommand(std::size_t row, black::MenuInput input);
        /// Polls for a controller assignment and reserves input until release.
        ///
        /// @param row Highlighted row index.
        /// @return True while capturing or clearing a binding.
        bool BindingCommand(std::size_t row);
        /// Cancels both captures and returns input to ordinary navigation.
        void Release();
        /// Restores and saves desktop preferences and key assignments.
        void ResetKeyboard();
        /// Restores and saves controller, motion, trigger and button defaults.
        void ResetController();

        Controls& controls; ///< Services supplying page values and binding changes.
        Settings& settings; ///< Document saved on reset or page close.
        /// The keyboard's action whose key is captured.
        std::size_t key = 0;
        Capture capture = Capture::Idle; ///< Current keyboard assignment phase.
        bool deleteHeld = false;         ///< Previous Delete state used to recognize a fresh press.
        /// The game's action whose button is captured, or -1.
        std::int32_t button = -1;
        GamepadCapture buttonCapture; ///< Release and press state shared across button polls.
    };
}
