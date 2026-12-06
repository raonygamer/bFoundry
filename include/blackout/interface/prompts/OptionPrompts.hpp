#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/desktop/DesktopKeys.hpp>
#include <blackout/ui/options/FullscreenScenes.hpp>
#include <blackout/ui/options/OptionFooter.hpp>

#include <array>

namespace blackout
{
    class Settings;
}

namespace blackout::input
{
    class Controls;
}

namespace blackout::interface
{
    class MenuLegends;

    // The options pages' commands as the player presses them: APPLY on the key the settings
    // name, F unless they name another, or the button the controller's X action is on;
    // DEFAULTS on R or Y's. Their glyphs show through legends, as full-screen scenes'
    // commands do. On the title's thread.
    class BLACKOUT_API OptionPrompts final : public ui::options::FooterControls, public ui::options::SceneControls
    {
    public:
        // controls and legends must outlive the prompts.
        OptionPrompts(input::Controls& controls, MenuLegends& legends, Settings& settings);

        bool held(ui::options::OptionCommand command) const override;
        void showGlyph(GPointer<apt::CIH> text, ui::options::OptionCommand command) override;
        void hideGlyph(GPointer<apt::CIH> text) override;

        bool held(std::string_view key, std::int32_t button) const override;
        void showGlyph(GPointer<apt::CIH> text, std::int32_t button, std::string label) override;

    private:
        // The controller's button command is on, as bound.
        std::int32_t button(ui::options::OptionCommand command) const;

        input::Controls& m_Controls;
        MenuLegends& m_Legends;
        std::array<input::KeyCode, 2> m_Keys{};
    };
}
