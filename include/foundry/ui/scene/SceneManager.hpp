#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Scene.hpp>

#include <chrono>
#include <concepts>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace runner
{
    class Input;
    class Presentation;
}

namespace foundry::input
{
    class Controls;
}

namespace foundry::interface
{
    class GameCanvas;
}

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::ui::scene
{
    class ButtonGlyphs;
    class DrawList;
    class InputSampler;

    // The scene stack, run at each frame's end, by layer (SceneLayer): a scene is pushed on
    // top of its layer, under the overlays where it is a screen. Its scenes update from the
    // top down, each
    // with the input those above left it, and draw from the highest opaque one up, through
    // the game canvas. While a modal scene is on it, the game reads no input. A change takes
    // effect at once, or once the stack's frame ends where made within it. Reached as
    // foundry::runtime().scenes(). On the title's thread. See docs/ui-scenes.md.
    class FOUNDRY_API SceneManager
    {
    public:
        // canvas, presentation, input and controls may be null, which leaves the scenes
        // undrawn, their pixels guessed from the game's viewport, or without that input; all
        // outlive the manager.
        SceneManager(FrameEnd& frameEnd, interface::GameCanvas* canvas, runner::Presentation* presentation, runner::Input* input, input::Controls* controls);
        ~SceneManager();
        SceneManager(const SceneManager&) = delete;
        SceneManager& operator=(const SceneManager&) = delete;

        Scene& push(std::unique_ptr<Scene> scene);

        // Makes a T and pushes it.
        template <std::derived_from<Scene> T, typename... Arguments>
        T& push(Arguments&&... arguments)
        {
            return static_cast<T&>(push(std::make_unique<T>(std::forward<Arguments>(arguments)...)));
        }

        // Takes the top off.
        void pop();
        // Takes scene off, wherever it is: false where it is not on the stack.
        bool remove(const Scene& scene);
        // Pops, then pushes scene.
        Scene& replace(std::unique_ptr<Scene> scene);
        void clear();

        Scene* top() const noexcept;
        // Whether scene is on the stack, by its address alone: scene need not be alive.
        bool contains(const Scene* scene) const noexcept;

        std::size_t size() const noexcept
        {
            return m_Stack.size();
        }

        bool empty() const noexcept
        {
            return m_Stack.empty();
        }

        // A modal scene is on the stack, or the press that closed the last is still held.
        bool capturesInput() const noexcept
        {
            return m_Capturing;
        }

        bool hidesMenus() const noexcept;

        // The canvas's width, in its units, as the display shows it; its height is 480.
        float width() const noexcept;

        // What the scenes' trees are shown on: the game canvas, the display's pixels in one
        // of its units, as the picture is shown in the window now, UI SCALE, and the game's
        // fonts to measure text in.
        Surface surface() const noexcept;

        // UI SCALE, by which canvas scalers shrink or grow their units: 1 as made.
        float uiScale() const noexcept
        {
            return m_UIScale;
        }

        void setUIScale(float scale) noexcept
        {
            m_UIScale = scale;
        }

        // What draws ButtonGlyph, which outlives the stack; the scenes are recorded again as
        // its state changes.
        void setGlyphs(const ButtonGlyphs* glyphs) noexcept
        {
            m_Glyphs = glyphs;
        }

    private:
        struct Change
        {
            enum class Kind : std::uint8_t
            {
                Push,
                Pop,
                Remove,
                Clear
            };

            Kind Type = Kind::Push;
            std::unique_ptr<Scene> Added = {};
            const Scene* Removed = nullptr;
        };

        void frame();
        void apply(Change change);
        void add(std::unique_ptr<Scene> scene);
        void erase(std::size_t index);
        // Sets the game's input capture and the text gathering as the stack now asks.
        void capture(bool anythingHeld);
        // Whether the top scene that wants text has no modal scene over it, which takes the
        // keys; and the text input turned on or off.
        bool textWanted() const noexcept;
        void setTextInput(bool on);

        interface::GameCanvas* m_Canvas;
        runner::Presentation* m_Presentation;
        runner::Input* m_Input;
        input::Controls* m_Controls;
        const ButtonGlyphs* m_Glyphs = nullptr;
        // Its state as the scenes were last recorded.
        std::uint64_t m_GlyphState = 0;
        std::unique_ptr<InputSampler> m_Sampler;
        // Measures the scenes' text in the game's fonts; none without the canvas.
        std::unique_ptr<TextMeasure> m_TextMeasure;
        // Reused from frame to frame.
        std::unique_ptr<DrawList> m_DrawList;
        std::vector<std::unique_ptr<Scene>> m_Stack;
        // Changes made within the frame, applied once it ends.
        std::vector<Change> m_Pending;
        bool m_InFrame = false;
        bool m_Capturing = false;
        bool m_TextInput = false;
        float m_UIScale = 1.f;
        std::chrono::steady_clock::time_point m_Start;
        std::chrono::steady_clock::time_point m_Last;
    };
}
