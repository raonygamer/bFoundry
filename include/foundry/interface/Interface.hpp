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
        Interface(bjit::guest::Machine& machine, PromptAtlas& atlas, ui::FrameEnd& frameEnd);

        // Whether the menus' timing was placed, which its settings change.
        bool IsTimed() const noexcept
        {
            return timed;
        }

        // Whether the player hid the HUD; before the title runs, and outliving the interface.
        void SetHUDHidden(std::function<bool()> hidden)
        {
            hud.SetHidden(std::move(hidden));
        }

        // The player's input, which the menus' footers and the controls beside the HUD show,
        // and the captions their labels show in; before the title runs, and outliving the
        // interface.
        void SetInput(input::Controls& controls, const i18n::Captions& captions) noexcept;

        // Whether the menus' movies are left undrawn, as while a scene hides them; before the
        // title runs, and outliving the interface.
        void SetMenusHidden(std::function<bool()> hidden)
        {
            menusHidden = std::move(hidden);
        }

        // The canvas the runtime's overlays draw on.
        GameCanvas& GetCanvas() noexcept
        {
            return canvas;
        }

        // The menus' footers' glyphs.
        MenuLegends& GetLegends() noexcept
        {
            return legends;
        }

        // The menus' selector, as laid out for the display.
        const ui::animation::SelectorLayout& GetSelector() const noexcept
        {
            return animation.GetSelector();
        }

    private:
        void InstallMenus();
        void InstallDrawing();
        // Keeps the frame shown before while a menu is between two pages, as menu shows and
        // page draws or not.
        void Bridge(bool menu, bool page);
        // After Apt advances the menus.
        void LayOut();
        // Around Apt's drawing of the front end's movies.
        void Draw(bjit::guest::CallFrame& frame);

        apt::Script script;
        ui::ClipGeometry geometry;
        MenuTiming timing;
        ui::animation::MenuAnimation animation;
        ui::animation::MovieInterpolation interpolation;
        HUDPlacement hud;
        InlineRenderer inlineRenderer;
        GameCanvas canvas;
        MenuArtwork menuArtwork;
        MenuLegends legends;
        ControlSurface surface;
        bool timed = false;
        // When a menu page last drew, for the frames between two pages.
        std::chrono::steady_clock::time_point pageShown;
        std::function<bool()> menusHidden;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup hooks;
    };
}
