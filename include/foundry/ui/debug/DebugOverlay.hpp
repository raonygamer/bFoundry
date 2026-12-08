#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Scene.hpp>

namespace runner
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

namespace foundry::ui::debug
{
    // The debug overlay, which F7 opens and closes, as Back closes it: a scene over every
    // other (SceneLayer::Overlay), modal while focused, so that the mouse shows and the game
    // reads nothing. A click outside its panel leaves it shown, dimmed, and gives the input
    // back to the game; F7 then focuses it again. It starts the missions, plays the front
    // end's films and opens its pages, native or the game's movies, and in a mission runs
    // its tools on the player and the AI. See docs/debug-overlay.md. On the title's thread.
    class FOUNDRY_API DebugOverlay
    {
    public:
        // All outlive it; input and font may be null, without which F7 does nothing or the
        // overlay draws in the game's font.
        DebugOverlay(FrameEnd& frameEnd, scene::SceneManager& scenes, FrontEndPageRegistry& pages, foundry::debug::MissionTools& tools, runner::Input* input, text::NativeFont* font);
        DebugOverlay(const DebugOverlay&) = delete;
        DebugOverlay& operator=(const DebugOverlay&) = delete;
        ~DebugOverlay();

    private:
        void frame();
        bool open() const noexcept;

        scene::SceneManager& m_Scenes;
        FrontEndPageRegistry& m_Pages;
        foundry::debug::MissionTools& m_Tools;
        runner::Input* m_Input;
        text::NativeFont* m_Font;
        // The scene shown, by its address alone: it closes itself on Back.
        scene::Scene* m_Shown = nullptr;
        bool m_Held = false;
    };
}
