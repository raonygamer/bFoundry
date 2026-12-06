#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/Script.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/interface/ControlSurface.hpp>
#include <foundry/interface/GameCanvas.hpp>
#include <foundry/interface/HUDPlacement.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/interface/artwork/InlineRenderer.hpp>
#include <foundry/interface/prompts/MenuArtwork.hpp>
#include <foundry/interface/prompts/MenuLegends.hpp>
#include <foundry/ui/ClipGeometry.hpp>
#include <foundry/ui/animation/MenuAnimation.hpp>
#include <foundry/ui/animation/MovieInterpolation.hpp>
#include <foundry/ui/options/OptionsMenu.hpp>

#include <chrono>
#include <functional>

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::interface
{
    // The game's interface on bRunner's display: the menus' movies timed as the settings
    // ask, laid out for the widened screen, their openings played over the rows they show
    // and their motion drawn between Apt's frames; the HUD kept in proportion on a
    // widescreen TV. Each part is placed where the game's code is as it expects, as the
    // interface is made, before the title runs, and removed as it is destroyed.
    class FOUNDRY_API Interface
    {
    public:
        // atlas is the prompts' artwork, which text shows; it and frameEnd must outlive the
        // interface.
        Interface(bjit::Recompiler& recompiler, PromptAtlas& atlas, ui::FrameEnd& frameEnd);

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

        // Whether the menus' movies are left undrawn, as while a scene hides them; before the
        // title runs, and outliving the interface.
        void setMenusHidden(std::function<bool()> hidden)
        {
            m_MenusHidden = std::move(hidden);
        }

        // The canvas the runtime's overlays draw on.
        GameCanvas& canvas() noexcept
        {
            return m_Canvas;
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
        void installMenus();
        void installDrawing();
        // Keeps the frame shown before while a menu is between two pages, as menu shows and
        // page draws or not.
        void bridge(bool menu, bool page);
        // After Apt advances the menus.
        void layOut();
        // Around Apt's drawing of the front end's movies.
        void draw(bjit::CallFrame& frame);

        apt::Script m_Script;
        ui::ClipGeometry m_Geometry;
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
        std::function<bool()> m_MenusHidden;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
