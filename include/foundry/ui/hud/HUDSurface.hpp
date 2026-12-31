#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/hud/HUDPanel.hpp>

#include <vector>

namespace foundry::interface
{
    class GameCanvas;
    class HUDPlacement;
}

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::ui::hud
{
    class HUDScene;

    /// Keeps the runtime's health and weapon panels over the game in place of the title's own.
    ///
    /// The scene is built as the player's HUD first shows in a level and destroyed with the level. HUDBuilding and
    /// HUDOpened let mods take part in each. The title goes on drawing the rest of its HUD.
    ///
    /// @see docs/hud.md
    class FOUNDRY_API HUDSurface
    {
    public:
        /// Borrows what the panels are drawn with.
        ///
        /// @param target Canvas of the runtime's scenes.
        /// @param placement The title's HUD, which tells when its panels would show. Both outlive this object.
        HUDSurface(const interface::GameCanvas& target, interface::HUDPlacement& placement) noexcept :
            canvas(target),
            hud(placement)
        {
        }

        /// Takes the place of the title's panels from the next frame on.
        ///
        /// @param frameEnd Dispatcher whose callbacks must finish before destruction.
        /// @return False without a canvas or the frame's end, where the title keeps drawing its own.
        bool Install(ui::FrameEnd& frameEnd);

        /// Builds the HUD again for the handlers subscribed now, at the end of this frame.
        ///
        /// @note On the title's thread. A mod whose handlers change the HUD calls it once it subscribed, and one that
        ///       can be unloaded calls Close in its Stop, after its subscriptions ended.
        void Rebuild() noexcept
        {
            stale = true;
        }

        /// Destroys the HUD's scene at once with every panel in it. The next frame builds another.
        ///
        /// @note On the title's thread, outside scene code.
        void Close();

        /// @return The scene, or null while there is none.
        HUDScene* GetScene() const noexcept
        {
            return scene;
        }

    private:
        /// Lists the runtime's panels where the title has its own.
        ///
        /// @return "health" at the top left and "weapon" at the top right.
        static std::vector<HUDPanelEntry> MakePanels();
        /// Follows the title's HUD at the end of a frame, before the scenes draw.
        void Update();

        const interface::GameCanvas& canvas; ///< Tells whether scenes can be drawn.
        interface::HUDPlacement& hud;        ///< The title's HUD, whose panels it hides.
        HUDScene* scene = nullptr;           ///< Owned by the scenes' stack.
        bool stale = false;                  ///< Whether the scene is to be built again.
    };
}
