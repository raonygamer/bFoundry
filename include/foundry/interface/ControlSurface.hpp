#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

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
    struct TriggerGauge;
}

namespace foundry::interface
{
    class GameCanvas;
    class HUDPlacement;
    class PromptAtlas;

    /// The controls beside the player's HUD, while it shows and no menu does: the buttons of the main actions, as
    /// the key bound or the controller's own button, and the adaptive triggers' travel, resistance and where they
    /// fire. Drawn in a 2D pass of its own once the scene is drawn. On the title's thread.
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

        /// Registers a pass after scene drawing when the HUD is visible and no menu is open.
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

    private:
        /// Normalized red, green, blue and opacity components.
        using Colour = std::array<float, 4>;

        /// Draws active bindings from the bottom up and adds paired trigger gauges for a controller.
        void Draw();
        /// Draws resistance, travel and any actuation threshold for one trigger.
        ///
        /// @param gauge Current trigger reading and effect profile.
        /// @param x Left edge of the track.
        /// @param y Baseline of the travel bar.
        /// @param scale Layout units expressed in canvas units.
        void Track(const input::TriggerGauge& gauge, float x, float y, float scale);
        /// Draws the mapped icon or key name and centres its action label alongside it.
        ///
        /// @param action Valid action index in the gamepad layout.
        /// @param x Left edge of the icon.
        /// @param y Upper edge of the icon.
        /// @param scale Layout units expressed in canvas units.
        /// @param keyboard Use keyboard bindings when true.
        void Hint(std::int32_t action, float x, float y, float scale, bool keyboard);
        /// Looks up a localized action caption.
        ///
        /// @param action Valid action index in the gamepad layout.
        /// @return Translated label, or the built-in text without a caption provider.
        std::string Label(std::int32_t action) const;

        GameCanvas& canvas;                       ///< Target borrowed for the overlay pass.
        const PromptAtlas& atlas;                 ///< Artwork shared with text and menu prompts.
        const HUDPlacement& hud;                  ///< Determines whether the player's HUD is visible.
        input::Controls* controls = nullptr;      ///< Borrowed bindings and trigger readings, absent before SetInput.
        const i18n::Captions* captions = nullptr; ///< Optional provider for localized action labels.
    };
}
