#pragma once

#include <blackout/Export.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace blackout
{
    class HookGroup;
}

namespace blackout::i18n
{
    class Captions;
}

namespace blackout::input
{
    class Controls;
    struct TriggerGauge;
}

namespace blackout::interface
{
    class GameCanvas;
    class HUDPlacement;
    class PromptAtlas;

    // The controls beside the player's HUD, while it shows and no menu does: the buttons of
    // the main actions, as the key bound or the controller's own button, and the adaptive
    // triggers' travel, resistance and where they fire. Drawn in a 2D pass of its own once
    // the scene is drawn. On the title's thread.
    class BLACKOUT_API ControlSurface
    {
    public:
        ControlSurface(GameCanvas& canvas, const PromptAtlas& atlas, const HUDPlacement& hud) noexcept :
            m_Canvas(canvas),
            m_Atlas(atlas),
            m_HUD(hud)
        {
        }

        // Draws once the game has drawn the scene: false where its code is not as expected.
        bool install(HookGroup& hooks);

        // The input shown and the captions its labels show in; none while there is no input.
        // Before the title runs, outliving the surface.
        void setInput(input::Controls* controls, const i18n::Captions* captions) noexcept
        {
            m_Controls = controls;
            m_Captions = captions;
        }

    private:
        using Colour = std::array<float, 4>;

        void draw();
        void track(const input::TriggerGauge& gauge, float x, float y, float scale);
        void hint(std::int32_t action, float x, float y, float scale, bool keyboard);
        std::string label(std::int32_t action) const;

        GameCanvas& m_Canvas;
        const PromptAtlas& m_Atlas;
        const HUDPlacement& m_HUD;
        input::Controls* m_Controls = nullptr;
        const i18n::Captions* m_Captions = nullptr;
    };
}
