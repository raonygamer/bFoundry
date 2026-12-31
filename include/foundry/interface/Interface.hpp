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
#include <foundry/ui/hud/HUDSurface.hpp>

#include <chrono>
#include <functional>

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::interface
{
    /// The game's interface on bRunner's display: the menus' movies timed as the settings ask, laid out for the
    /// widened screen, their openings played over the rows they show and their motion drawn between Apt's frames;
    /// the HUD kept in proportion on a widescreen TV. Each part is placed where the game's code is as it expects,
    /// as the interface is made, before the title runs, and removed as it is destroyed.
    class FOUNDRY_API Interface
    {
    public:
        /// Installs verified menu, HUD and inline drawing hooks before the title runs.
        ///
        /// @note The machine, atlas and frame-end dispatcher must outlive this interface. Stop callbacks before
        ///       destruction.
        /// @param machine Machine owning the loaded executable.
        /// @param atlas Shared button and key artwork.
        /// @param frameEnd Dispatcher for drawing the controls overlay.
        Interface(bjit::guest::Machine& machine, PromptAtlas& atlas, ui::FrameEnd& frameEnd);

        /// Checks installation of the menu playback callbacks.
        ///
        /// @return True if menu timing and layout hooks were placed.
        bool IsTimed() const noexcept
        {
            return timed;
        }

        /// Sets the visibility query for the player's HUD before title startup.
        ///
        /// @param hidden Predicate whose captures remain valid through drawing, true to hide items except the
        ///        fade.
        void SetHUDHidden(std::function<bool()> hidden)
        {
            hud.SetHidden(std::move(hidden));
        }

        /// Connects the same input sources to menu footers and the controls overlay before title startup.
        ///
        /// @param controls Controls and active bindings borrowed for the interface lifetime.
        /// @param captions Action captions borrowed for the interface lifetime.
        void SetInput(input::Controls& controls, const i18n::Captions& captions) noexcept;

        /// Allows a runtime scene to suppress the game's menu drawing.
        ///
        /// @param hidden Predicate installed before title startup, whose captures must outlive the interface.
        void SetMenusHidden(std::function<bool()> hidden)
        {
            menusHidden = std::move(hidden);
        }

        /// Provides the placement of the player's HUD.
        ///
        /// @return The placement owned by this interface.
        HUDPlacement& GetHUD() noexcept
        {
            return hud;
        }

        /// Provides the panels drawn over the game in place of the title's.
        ///
        /// @return The health and weapon panels, and those mods add, owned by this interface.
        ui::hud::HUDSurface& GetPanels() noexcept
        {
            return panels;
        }

        /// Provides a target for runtime overlays.
        ///
        /// @return The canvas owned by this interface.
        GameCanvas& GetCanvas() noexcept
        {
            return canvas;
        }

        /// Provides the menu footer decoration service.
        ///
        /// @return The legends owned by this interface.
        MenuLegends& GetLegends() noexcept
        {
            return legends;
        }

        /// Reads the selector layout after adjustment for this display.
        ///
        /// @return A reference owned and updated by the menu animation.
        const ui::animation::SelectorLayout& GetSelector() const noexcept
        {
            return animation.GetSelector();
        }

    private:
        /// Hooks the pending menu step and layout after Apt advances when timing and measurement are available.
        void InstallMenus();
        /// Hooks AptDisplay only when the front end's call site matches.
        void InstallDrawing();
        /// Repeats the last visible menu frame across a short page loading gap.
        ///
        /// @param menu Whether the game still identifies a menu.
        /// @param page Whether the movie for that page is present.
        void Bridge(bool menu, bool page);
        /// Fits rails and selector animation after Apt advances a page with a Main timeline.
        void LayOut();
        /// Applies interpolation and footer artwork around the front end's display call, forwarding other callers
        /// unchanged.
        ///
        /// @param frame Intercepted AptDisplay call on the title thread.
        void Draw(bjit::guest::CallFrame& frame);

        apt::Script script;                              ///< Access to the active page's ActionScript objects.
        ui::ClipGeometry geometry;                       ///< Measures clip bounds in the coordinate spaces used by the menus.
        MenuTiming timing;                               ///< Applies the user's transition and playback settings.
        ui::animation::MenuAnimation animation;          ///< Maintains selector placement and page transitions.
        ui::animation::MovieInterpolation interpolation; ///< Supplies intermediate movie poses between Apt frames.
        HUDPlacement hud;                                ///< Places the player's items and identifies interface passes.
        InlineRenderer inlineRenderer;                   ///< Draws prompt glyphs in the game's text batches.
        GameCanvas canvas;                               ///< Shared surface for interface overlays and footer artwork.
        MenuArtwork menuArtwork;                         ///< Captures prompt positions before the movie draw.
        MenuLegends legends;                             ///< Matches footer captions to active input bindings.
        ControlSurface surface;                          ///< Draws bindings and trigger gauges beside the player's HUD.
        ui::hud::HUDSurface panels;                      ///< Draws the player's health and weapon panels.
        bool timed = false;                              ///< Whether both playback timing and layout are active.
        /// When a menu page last drew, for the frames between two pages.
        std::chrono::steady_clock::time_point pageShown;
        std::function<bool()> menusHidden; ///< Optional predicate suppressing only the front end's movie pass.
        /// Last, so that its hooks go first.
        hooks::OwnedHookGroup hooks;
    };
}
