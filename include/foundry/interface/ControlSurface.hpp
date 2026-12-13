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

    // The controls beside the player's HUD, while it shows and no menu does: the buttons of
    // the main actions, as the key bound or the controller's own button, and the adaptive
    // triggers' travel, resistance and where they fire. Drawn in a 2D pass of its own once
    // the scene is drawn. On the title's thread.
    class FOUNDRY_API ControlSurface
    {
    public:
        ControlSurface(GameCanvas& target, const PromptAtlas& promptAtlas, const HUDPlacement& placement) noexcept :
            canvas(target),
            atlas(promptAtlas),
            hud(placement)
        {
        }

        // Draws at each frame's end: false where it cannot.
        bool Install(ui::FrameEnd& frameEnd);

        // The input shown and the captions its labels show in; none while there is no input.
        // Before the title runs, outliving the surface.
        void SetInput(input::Controls* shownControls, const i18n::Captions* labelCaptions) noexcept
        {
            controls = shownControls;
            captions = labelCaptions;
        }

    private:
        using Colour = std::array<float, 4>;

        void Draw();
        void Track(const input::TriggerGauge& gauge, float x, float y, float scale);
        void Hint(std::int32_t action, float x, float y, float scale, bool keyboard);
        std::string Label(std::int32_t action) const;

        GameCanvas& canvas;
        const PromptAtlas& atlas;
        const HUDPlacement& hud;
        input::Controls* controls = nullptr;
        const i18n::Captions* captions = nullptr;
    };
}
