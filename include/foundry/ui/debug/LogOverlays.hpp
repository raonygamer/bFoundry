#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/desktop/DesktopKeys.hpp>

namespace runner
{
    class LogFeed;
}

namespace foundry::host
{
    class Input;
}

namespace foundry::text
{
    class NativeFont;
}

namespace foundry::ui
{
    class FrameEnd;

    namespace scene
    {
        class Scene;
        class SceneManager;
    }
}

namespace foundry::ui::debug
{
    /// Controls the F8 console and F9 notifications without taking input from the game.
    ///
    /// The console shows recent lines at the top right with times and tags. Notifications at the bottom right
    /// merge bursts, display the latest message and count and fade after the last line. Both use LogStyle and
    /// request WatchedJITLogs and WatchedKernelLogs while open.
    ///
    /// @note Use on the title's thread. Debug builds show notifications at startup. A debug/release mismatch
    ///       between bRunner and bFoundry also opens notifications to show the warning. See
    ///       docs/debug-overlay.md.
    class FOUNDRY_API LogOverlays
    {
    public:
        /// Registers log hotkeys and the startup check.
        ///
        /// @note The services must outlive the overlays. Keep this controller alive until frame callbacks stop.
        /// @param frameEnd Dispatcher retaining the frame callback.
        /// @param sceneManager Stack owning displayed overlays.
        /// @param logFeed Log source, null to disable both overlays.
        /// @param hostInput Keyboard input, null to disable hotkeys.
        /// @param nativeFont Optional borrowed face, null for the game's font.
        LogOverlays(FrameEnd& frameEnd, scene::SceneManager& sceneManager, runner::LogFeed* logFeed, foundry::host::Input* hostInput, text::NativeFont* nativeFont);
        /// Keeps each frame registration attached to a single controller.
        LogOverlays(const LogOverlays&) = delete;
        /// Prevents sharing active overlay identities by assignment.
        LogOverlays& operator=(const LogOverlays&) = delete;
        /// Hides both scenes to release their feed requests.
        ~LogOverlays();

    private:
        /// One overlay and its key.
        struct Toggle
        {
            scene::Scene* Shown = nullptr; ///< Borrowed scene identity, null when hidden.
            bool Held = false;             ///< Key level from the preceding sample.
        };

        /// Handles startup visibility, closed scenes and the two hotkeys if the feed exists.
        void Frame();
        /// Detects a fresh press and remembers the sampled state.
        ///
        /// @param toggle Overlay and previous key state.
        /// @param key Hotkey to sample.
        /// @return True only on a down transition.
        bool Pressed(Toggle& toggle, input::KeyCode key);
        /// Removes a live overlay and forgets its identity.
        ///
        /// @param toggle Overlay whose visibility to clear.
        void Hide(Toggle& toggle);

        scene::SceneManager& scenes; ///< Borrowed scene owner.
        runner::LogFeed* feed;       ///< Optional log source, null to disable both overlays.
        foundry::host::Input* input; ///< Keyboard source for the visibility toggles.
        text::NativeFont* font;      ///< Optional native face shared by both overlays.
        Toggle console;              ///< F8 state and console identity.
        Toggle toasts;               ///< F9 state and notification list identity.
        /// Past the first frame, at which debug builds show the toasts.
        bool started = false;
    };
}
