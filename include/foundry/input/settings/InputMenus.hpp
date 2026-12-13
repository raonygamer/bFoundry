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

    // The input's options: INPUT, the pause menu's entry and the title menu's CONTROLLER
    // SETUP rows, which the game's CONTROLLER SETUP is renamed to; under it MOUSE AND
    // KEYBOARD and CONTROLLER, their settings, and the keys and buttons bound, which a press
    // then the key or button wanted binds. Runs on the title's thread, from the options
    // menu; must outlive it.
    class FOUNDRY_API InputMenus
    {
    public:
        InputMenus(Controls& inputControls, Settings& store) noexcept :
            controls(inputControls),
            settings(store)
        {
        }

        InputMenus(const InputMenus&) = delete;
        InputMenus& operator=(const InputMenus&) = delete;

        // Adds the pages to options, and renames the game's CONTROLLER SETUP through text.
        void Add(ui::options::OptionCatalog& options, i18n::GameText& text);

    private:
        // Where a key's capture is: waiting for the keys held as it began to be let go, for
        // a key, or for the key bound to be let go.
        enum class Capture
        {
            Idle,
            Release,
            Listen,
            Finish
        };

        std::shared_ptr<ui::options::OptionPage> MousePage();
        std::shared_ptr<ui::options::OptionPage> KeyboardPage();
        std::shared_ptr<ui::options::OptionPage> GeneralPage();
        std::shared_ptr<ui::options::OptionPage> TriggerPage();
        std::shared_ptr<ui::options::OptionPage> BindingPage();
        std::shared_ptr<ui::options::OptionPage> GyroPage();

        // The keys bound to the keyboard's action, as the KEYBOARD page shows them.
        std::string KeyLabel(std::size_t action) const;

        bool KeyboardCommand(std::size_t row, black::MenuInput input);
        bool BindingCommand();
        void Release();
        void ResetKeyboard();
        void ResetController();

        Controls& controls;
        Settings& settings;
        // The keyboard's action whose key is captured.
        std::size_t key = 0;
        Capture capture = Capture::Idle;
        bool deleteHeld = false;
        // The game's action whose button is captured, or -1.
        std::int32_t button = -1;
        GamepadCapture buttonCapture;
    };
}
