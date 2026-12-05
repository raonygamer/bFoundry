#pragma once

#include <blackout/Export.hpp>

#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/input/controls/GamepadLayout.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>

namespace blackout
{
    class Settings;
}

namespace blackout::i18n
{
    class GameText;
}

namespace blackout::ui::options
{
    class OptionCatalog;
    struct OptionPage;
}

namespace blackout::input
{
    class Controls;

    // The input's options: INPUT, the pause menu's entry and the title menu's CONTROLLER
    // SETUP rows, which the game's CONTROLLER SETUP is renamed to; under it MOUSE AND
    // KEYBOARD and CONTROLLER, their settings, and the keys and buttons bound, which a press
    // then the key or button wanted binds. Runs on the title's thread, from the options
    // menu; must outlive it.
    class BLACKOUT_API InputMenus
    {
    public:
        InputMenus(Controls& controls, Settings& settings) noexcept :
            m_Controls(controls),
            m_Settings(settings)
        {
        }

        InputMenus(const InputMenus&) = delete;
        InputMenus& operator=(const InputMenus&) = delete;

        // Adds the pages to options, and renames the game's CONTROLLER SETUP through text.
        void add(ui::options::OptionCatalog& options, i18n::GameText& text);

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

        std::shared_ptr<ui::options::OptionPage> mousePage();
        std::shared_ptr<ui::options::OptionPage> keyboardPage();
        std::shared_ptr<ui::options::OptionPage> generalPage();
        std::shared_ptr<ui::options::OptionPage> triggerPage();
        std::shared_ptr<ui::options::OptionPage> bindingPage();
        std::shared_ptr<ui::options::OptionPage> gyroPage();

        // The keys bound to the keyboard's action, as the KEYBOARD page shows them.
        std::string keyLabel(std::size_t action) const;

        bool keyboardCommand(std::size_t row, fixes::layout::MenuInput input);
        bool bindingCommand();
        void release();
        void resetKeyboard();
        void resetController();

        Controls& m_Controls;
        Settings& m_Settings;
        // The keyboard's action whose key is captured.
        std::size_t m_Key = 0;
        Capture m_Capture = Capture::Idle;
        bool m_DeleteHeld = false;
        // The game's action whose button is captured, or -1.
        std::int32_t m_Button = -1;
        GamepadCapture m_ButtonCapture;
    };
}
