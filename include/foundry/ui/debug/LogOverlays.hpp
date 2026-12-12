#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/desktop/DesktopKeys.hpp>

namespace runner
{
    class Input;
    class LogFeed;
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
    // The overlays of bRunner's log feed, over every other scene (SceneLayer::Overlay), the
    // game keeping the input, each line coloured by where it comes from (LogStyle):
    //
    // - F8 shows and hides the log console, top right: the feed's last lines, with their
    //   times and tags.
    // - F9 shows and hides the log toasts, bottom right: a note for each kind of line as it
    //   comes, which counts the lines of its kind that keep coming and shows the last, and
    //   fades out a few seconds after it; only the last few stay.
    //
    // While either shows, the feed has bJIT's and bKRNL's lines that this build logs
    // (WatchedJITLogs, WatchedKernelLogs). Debug builds start with the toasts shown, as does a
    // bFoundry built apart from bRunner, debug and release, which then warns. See docs/debug-overlay.md. On the title's thread.
    class FOUNDRY_API LogOverlays
    {
    public:
        // All outlive it; feed, input and font may be null, without which F8 and F9 do
        // nothing or the overlays draw in the game's font.
        LogOverlays(FrameEnd& frameEnd, scene::SceneManager& scenes, runner::LogFeed* feed, runner::Input* input, text::NativeFont* font);
        LogOverlays(const LogOverlays&) = delete;
        LogOverlays& operator=(const LogOverlays&) = delete;
        ~LogOverlays();

    private:
        // One overlay and its key.
        struct Toggle
        {
            scene::Scene* Shown = nullptr;
            bool Held = false;
        };

        void frame();
        // Whether key, toggle's, was pressed since the last frame.
        bool pressed(Toggle& toggle, input::KeyCode key);
        void hide(Toggle& toggle);

        scene::SceneManager& m_Scenes;
        runner::LogFeed* m_Feed;
        runner::Input* m_Input;
        text::NativeFont* m_Font;
        Toggle m_Console;
        Toggle m_Toasts;
        // Past the first frame, at which debug builds show the toasts.
        bool m_Started = false;
    };
}
