#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/Script.hpp>
#include <blackout/hooks/OwnedHookGroup.hpp>
#include <blackout/interface/ControlSurface.hpp>
#include <blackout/interface/GameCanvas.hpp>
#include <blackout/interface/HUDPlacement.hpp>
#include <blackout/interface/MenuTiming.hpp>
#include <blackout/interface/artwork/InlineRenderer.hpp>
#include <blackout/interface/prompts/MenuArtwork.hpp>
#include <blackout/interface/prompts/MenuLegends.hpp>
#include <blackout/ui/ClipGeometry.hpp>
#include <blackout/ui/animation/MenuAnimation.hpp>
#include <blackout/ui/animation/MovieInterpolation.hpp>
#include <blackout/ui/options/OptionsMenu.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GSymbol.hpp>

#include <chrono>

namespace blackout::interface
{
    // The game's interface on bRunner's display: the menus' movies timed as the settings
    // ask, laid out for the widened screen, their openings played over the rows they show
    // and their motion drawn between Apt's frames; the HUD kept in proportion on a
    // widescreen TV. Each part is placed where the game's code is as it expects, as the
    // interface is made, before the title runs, and removed as it is destroyed.
    class BLACKOUT_API Interface
    {
    public:
        // atlas is the prompts' artwork, which text shows; it must outlive the interface.
        Interface(bjit::Recompiler& recompiler, const GSymbolTable& symbols, PromptAtlas& atlas);

        // Whether the menus' timing was placed, which its settings change.
        bool timed() const noexcept
        {
            return m_Timed;
        }

        // Whether the player hid the HUD; before the title runs, and outliving the interface.
        void setHUDHidden(std::function<bool()> hidden)
        {
            m_HUD.setHidden(std::move(hidden));
        }

        // The player's input, which the menus' footers and the controls beside the HUD show,
        // and the captions their labels show in; before the title runs, and outliving the
        // interface.
        void setInput(input::Controls& controls, const i18n::Captions& captions) noexcept;

        // The options menus, whose rows the menus' layout places, and whose full-screen
        // scenes it fades and lays out while one shows; before the title runs, and outliving
        // the interface.
        void setOptions(ui::options::OptionsMenu* options) noexcept
        {
            m_Options = options;
        }

        // The menus' footers' glyphs.
        MenuLegends& legends() noexcept
        {
            return m_Legends;
        }

        // The menus' selector, as laid out for the display.
        const ui::animation::SelectorLayout& selector() const noexcept
        {
            return m_Animation.selector();
        }

    private:
        void installMenus(const GSymbolTable& symbols);
        void installDrawing(const GSymbolTable& symbols);
        // Keeps the frame shown before while a menu is between two pages, as menu shows and
        // page draws or not.
        void bridge(bool menu, bool page);
        // After Apt advances the menus.
        void layOut();
        // Around Apt's drawing of the front end's movies.
        void draw(bjit::CallFrame& frame);

        apt::Script m_Script;
        ui::ClipGeometry m_Geometry;
        GFunction<void(std::uint32_t)> m_AptAdvance;
        MenuTiming m_Timing;
        ui::animation::MenuAnimation m_Animation;
        ui::animation::MovieInterpolation m_Interpolation;
        HUDPlacement m_HUD;
        InlineRenderer m_Inline;
        GameCanvas m_Canvas;
        MenuArtwork m_MenuArtwork;
        MenuLegends m_Legends;
        ControlSurface m_Surface;
        bool m_Timed = false;
        // When a menu page last drew, for the frames between two pages.
        std::chrono::steady_clock::time_point m_PageShown;
        ui::options::OptionsMenu* m_Options = nullptr;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
