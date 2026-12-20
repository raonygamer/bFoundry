#pragma once

#include <foundry/Export.hpp>

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::i18n
{
    class Captions;
}

namespace foundry::input
{
    class Controls;
}

namespace foundry::interface
{
    class GameCanvas;
    class HUDPlacement;
    class PromptAtlas;

    /// Keeps the non-interactive controls scene on the stack only during gameplay.
    class FOUNDRY_API ControlSurface
    {
    public:
        /// Binds the controls overlay to its drawing services.
        ///
        /// @note The borrowed services must outlive this surface.
        /// @param target Canvas for the overlay pass.
        /// @param promptAtlas Icon lookup for the active bindings.
        /// @param placement Source of the player's HUD visibility.
        ControlSurface(GameCanvas& target, const PromptAtlas& promptAtlas, const HUDPlacement& placement) noexcept :
            canvas(target),
            atlas(promptAtlas),
            hud(placement)
        {
        }

        /// Registers the visibility check before the scene stack draws.
        ///
        /// @param frameEnd Dispatcher whose callbacks must finish before destruction.
        /// @return False if the canvas is unavailable or registration fails.
        bool Install(ui::FrameEnd& frameEnd);

        /// Supplies the bindings and caption translation used by the overlay.
        ///
        /// @note Call before title startup and keep the supplied objects alive throughout drawing.
        /// @param shownControls Controls to display, or null to omit the overlay.
        /// @param labelCaptions Optional translator for action labels.
        void SetInput(input::Controls* shownControls, const i18n::Captions* labelCaptions) noexcept
        {
            controls = shownControls;
            captions = labelCaptions;
        }

        /// @param enabled Whether gameplay should show mapped actions and trigger travel.
        static void SetEnabled(bool enabled) noexcept;
        /// @return The saved preference, independent of current menu and HUD visibility.
        static bool IsEnabled() noexcept;

    private:
        GameCanvas& canvas;                       ///< Target borrowed for the overlay pass.
        const PromptAtlas& atlas;                 ///< Artwork shared with text and menu prompts.
        const HUDPlacement& hud;                  ///< Determines whether the player's HUD is visible.
        input::Controls* controls = nullptr;      ///< Borrowed bindings and trigger readings, absent before SetInput.
        const i18n::Captions* captions = nullptr; ///< Optional provider for localized action labels.
    };
}
