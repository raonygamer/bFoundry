#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/debug/WorldView.hpp>

#include <foundry/ui/scene/Scene.hpp>

namespace foundry::host
{
    class Input;
}

namespace foundry::text
{
    class NativeFont;
}

namespace foundry::debug
{
    class MissionTools;
}

namespace foundry::ui
{
    class FrameEnd;
    class FrontEndPageRegistry;

    namespace scene
    {
        class SceneManager;
    }
}

/// Interactive debug panel and passive log overlays drawn above the game.
namespace foundry::ui::debug
{
    class DebugWorkspace;

    /// Controls the F7 panel for missions, characters, films and front end pages.
    ///
    /// The focused overlay is modal, shows the pointer and captures input. F7 or a click on the game returns
    /// control to the title, leaving pinned tools visible.
    ///
    /// @note Use on the title's thread. See docs/debug-overlay.md.
    class FOUNDRY_API DebugOverlay
    {
    public:
        /// Registers the F7 handler before the title starts.
        ///
        /// @note The services must outlive the overlay. Keep it alive until frame callbacks stop.
        /// @param frameEnd Dispatcher retaining the frame callback.
        /// @param sceneManager Stack owning displayed overlays.
        /// @param registry Page replacement service to inspect and bypass.
        /// @param missionTools Runtime services used by the mission tabs.
        /// @param hostInput Keyboard input, null to disable hotkeys.
        /// @param nativeFont Optional borrowed face, null for the game's font.
        DebugOverlay(FrameEnd& frameEnd, scene::SceneManager& sceneManager, FrontEndPageRegistry& registry, foundry::debug::MissionTools& missionTools, foundry::host::Input* hostInput, text::NativeFont* nativeFont);
        /// Keeps the frame callback bound to one overlay controller.
        DebugOverlay(const DebugOverlay&) = delete;
        /// Prevents replacing the owner of an active overlay.
        DebugOverlay& operator=(const DebugOverlay&) = delete;
        /// Removes the panel if it is still on the stack.
        ~DebugOverlay();

    private:
        /// Forgets a closed panel and handles each new F7 press once.
        void Frame();
        /// Checks whether the stack still owns the panel.
        ///
        /// @return True for either a focused or passive workspace.
        bool IsOpen() const noexcept;

        scene::SceneManager& scenes;         ///< Borrowed stack displaying the debug panel.
        FrontEndPageRegistry& pages;         ///< Page registrations used by the page browser.
        foundry::debug::MissionTools& tools; ///< Borrowed mission controls for the player and AI tabs.
        foundry::host::Input* input;         ///< Optional keyboard source for F7.
        text::NativeFont* font;              ///< Optional runtime font for the panel.
        /// Borrowed identity checked against the stack because Back can close the scene.
        DebugWorkspace* shown = nullptr;
        WorldLayers layers;     ///< Camera-space overlay options shared with the scene tools.
        WorldView world;        ///< Guides in the mission draw pass.
        bool denied = false;    ///< Session veto already applied to any active tools.
        bool watchHeld = false; ///< Previous F4 level.
        bool held = false;      ///< F7 state at the previous sample.
    };
}
