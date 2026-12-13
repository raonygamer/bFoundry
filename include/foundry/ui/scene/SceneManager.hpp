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
    // foundry::GetRuntime().GetScenes(). On the title's thread. See docs/ui-scenes.md.
    class FOUNDRY_API SceneManager
    {
    public:
        // gameCanvas, display, hostInput and playerControls may be null, which leaves the scenes
        // undrawn, their pixels guessed from the game's viewport, or without that input; all
        // outlive the manager.
        SceneManager(FrameEnd& frameEnd, interface::GameCanvas* gameCanvas, runner::Presentation* display, runner::Input* hostInput, input::Controls* playerControls);
        ~SceneManager();
        SceneManager(const SceneManager&) = delete;
        SceneManager& operator=(const SceneManager&) = delete;

        Scene& Push(std::unique_ptr<Scene> scene);

        // Makes a T and pushes it.
        template <std::derived_from<Scene> T, typename... Arguments>
        T& Push(Arguments&&... arguments)
        {
            return static_cast<T&>(Push(std::make_unique<T>(std::forward<Arguments>(arguments)...)));
        }

        // Takes the top off.
        void Pop();
        // Takes scene off, wherever it is: false where it is not on the stack.
        bool Remove(const Scene& scene);
        // Pops, then pushes scene.
        Scene& Replace(std::unique_ptr<Scene> scene);
        void Clear();

        Scene* GetTop() const noexcept;
        // Whether scene is on the stack, by its address alone: scene need not be alive.
        bool Contains(const Scene* scene) const noexcept;

        std::size_t GetSize() const noexcept
        {
            return stack.size();
        }

        bool IsEmpty() const noexcept
        {
            return stack.empty();
        }

        // A modal scene is on the stack, or the press that closed the last is still held.
        bool CapturesInput() const noexcept
        {
            return capturing;
        }

        bool HidesMenus() const noexcept;

        // The canvas's width, in its units, as the display shows it; its height is 480.
        float GetWidth() const noexcept;

        // What the scenes' trees are shown on: the game canvas, the display's pixels in one
        // of its units, as the picture is shown in the window now, UI SCALE, and the game's
        // fonts to measure text in.
        Surface GetSurface() const noexcept;

        // UI SCALE, by which canvas scalers shrink or grow their units: 1 as made.
        float GetUIScale() const noexcept
        {
            return uiScale;
        }

        void SetUIScale(float scale) noexcept
        {
            uiScale = scale;
        }

        // What draws ButtonGlyph, which outlives the stack; the scenes are recorded again as
        // its state changes.
        void SetGlyphs(const ButtonGlyphs* glyphDrawer) noexcept
        {
            glyphs = glyphDrawer;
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

        void Frame();
        void Apply(Change change);
        void Add(std::unique_ptr<Scene> scene);
        void Erase(std::size_t index);
        // Sets the game's input capture and the text gathering as the stack now asks.
        void Capture(bool anythingHeld);
        // Whether the top scene that wants text has no modal scene over it, which takes the
        // keys; and the text input turned on or off.
        bool IsTextWanted() const noexcept;
        void SetTextInput(bool on);

        interface::GameCanvas* canvas;
        runner::Presentation* presentation;
        runner::Input* input;
        input::Controls* controls;
        const ButtonGlyphs* glyphs = nullptr;
        // Its state as the scenes were last recorded.
        std::uint64_t glyphState = 0;
        std::unique_ptr<InputSampler> sampler;
        // Measures the scenes' text in the game's fonts; none without the canvas.
        std::unique_ptr<TextMeasure> textMeasure;
        // Reused from frame to frame.
        std::unique_ptr<DrawList> drawList;
        std::vector<std::unique_ptr<Scene>> stack;
        // Changes made within the frame, applied once it ends.
        std::vector<Change> pending;
        bool inFrame = false;
        bool capturing = false;
        bool textInput = false;
        float uiScale = 1.f;
        std::chrono::steady_clock::time_point start;
        std::chrono::steady_clock::time_point last;
    };
}
