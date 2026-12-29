#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Scene.hpp>

#include <chrono>
#include <concepts>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace foundry::host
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

    /// Owns the layered scene stack and runs it at frame end.
    ///
    /// Scenes update from the top down with input left by higher scenes. Drawing starts at the highest opaque
    /// scene and proceeds upward. A modal scene blocks game input. Stack changes requested during a frame take
    /// effect after drawing, in request order.
    ///
    /// @note Access through foundry::GetRuntime().GetScenes() on the title's thread. See docs/ui-scenes.md.
    class FOUNDRY_API SceneManager
    {
    public:
        /// Registers frame processing and borrows services that outlive the manager.
        ///
        /// @note Keep this manager alive until frame callbacks stop.
        /// @param frameEnd Source of the end-of-frame callback.
        /// @param gameCanvas Drawing and metrics provider, null to update without drawing.
        /// @param display Output size provider, null to estimate density from the game viewport.
        /// @param hostInput Keyboard, pointer and text input, null when unavailable.
        /// @param playerControls Player controls and capture, null when unavailable.
        SceneManager(FrameEnd& frameEnd, interface::GameCanvas* gameCanvas, foundry::host::Presentation* display, foundry::host::Input* hostInput, input::Controls* playerControls);
        /// Discards pending operations, closes active scenes and releases input capture and text entry.
        ~SceneManager();
        /// Keeps callbacks and scene ownership tied to one stack.
        SceneManager(const SceneManager&) = delete;
        /// Prevents replacing a stack while its scenes refer to it.
        SceneManager& operator=(const SceneManager&) = delete;

        /// Takes ownership of a scene and places it atop its own layer, below any higher layers.
        ///
        /// @param scene Non-null scene to transfer.
        /// @return Scene while owned, even if entry is deferred until frame end.
        Scene& Push(std::unique_ptr<Scene> scene);

        /// Constructs a scene and pushes it onto its layer.
        ///
        /// @tparam T Concrete scene type.
        /// @tparam Arguments Types forwarded to the constructor.
        /// @param arguments Arguments for the new scene.
        /// @return Borrowed scene valid until removal.
        template <std::derived_from<Scene> T, typename... Arguments>
        T& Push(Arguments&&... arguments)
        {
            return static_cast<T&>(Push(std::make_unique<T>(std::forward<Arguments>(arguments)...)));
        }

        /// Removes the top scene at execution time, doing nothing on an empty stack.
        void Pop();
        /// Requests removal of a particular scene regardless of layer.
        ///
        /// @param scene Owned scene to close.
        /// @return False if the scene is neither on the stack nor awaiting a push.
        bool Remove(const Scene& scene);
        /// Pops the top scene and pushes the replacement on its own layer.
        ///
        /// @param scene Non-null scene to transfer.
        /// @return Borrowed replacement until removal.
        Scene& Replace(std::unique_ptr<Scene> scene);
        /// Closes all scenes from the top down.
        void Clear();

        /// Inspects the highest occupied layer.
        ///
        /// @return Borrowed top scene, or null on an empty stack.
        Scene* GetTop() const noexcept;
        /// Tests current membership by address without dereferencing the candidate.
        ///
        /// @param scene Possibly stale identity.
        /// @return True for a scene on the stack, excluding pending additions.
        bool Contains(const Scene* scene) const noexcept;

        /// Counts current members.
        ///
        /// @return Number of scenes before pending operations.
        std::size_t GetSize() const noexcept
        {
            return stack.size();
        }

        /// Checks current membership.
        ///
        /// @return True if no scene is on the stack.
        bool IsEmpty() const noexcept
        {
            return stack.empty();
        }

        /// Checks the game's input gate.
        ///
        /// @return True during modal capture and until the closing press is released.
        bool CapturesInput() const noexcept
        {
            return capturing;
        }

        /// Checks the current stack's menu visibility requests.
        ///
        /// @return True if any scene asks to hide game menus.
        bool HidesMenus() const noexcept;

        /// Queries the canvas at a fixed height of 480 units.
        ///
        /// @return Width for the current aspect, or 640 without a canvas.
        float GetWidth() const noexcept;

        /// Computes the layout inputs for the fitted picture.
        ///
        /// @return Canvas size, pixels per unit, UI scale and borrowed text metrics when available. Pixel density
        ///         falls back to the game viewport, then one.
        Surface GetSurface() const noexcept;

        /// Reads the user setting applied by participating canvas scalers.
        ///
        /// @return Unit multiplier, initially one.
        float GetUIScale() const noexcept
        {
            return uiScale;
        }

        /// Updates the multiplier seen by canvas scalers on the next layout.
        ///
        /// @param scale Requested UI unit scale.
        void SetUIScale(float scale) noexcept
        {
            uiScale = scale;
        }

        /// Assigns the provider used to draw ButtonGlyph and detect artwork changes.
        ///
        /// @param glyphDrawer Provider outliving the stack, or null to omit glyphs.
        void SetGlyphs(const ButtonGlyphs* glyphDrawer) noexcept
        {
            glyphs = glyphDrawer;
        }

    private:
        /// Stack operation deferred until traversal finishes.
        struct Change
        {
            /// Operation to apply to the stack at frame end.
            enum class Kind : std::uint8_t
            {
                /// Add a scene to its layer.
                Push,
                /// Remove the current top.
                Pop,
                /// Close the specified scene.
                Remove,
                Clear ///< Empty the stack.
            };

            Kind Type = Kind::Push;            ///< Selects which payload the operation uses.
            std::unique_ptr<Scene> Added = {}; ///< Scene awaiting entry on its layer.
            const Scene* Removed = nullptr;    ///< Scene identity selected for removal.
        };

        /// Updates input and layout, reuses unchanged node drawings, replays one canvas pass and applies queued
        /// changes.
        ///
        /// A standard exception during scene update or drawing queues its removal. A TitleCallEnded propagates to
        /// the title hook.
        void Frame();
        /// Executes one deferred operation outside traversal.
        ///
        /// @param change Request transferring ownership of any pending scene.
        void Apply(Change change);
        /// Pauses the previous top of the layer and enters the new scene.
        ///
        /// @param scene Non-null scene to insert.
        void Add(std::unique_ptr<Scene> scene);
        /// Calls Exit, destroys the scene and resumes the newly exposed layer member.
        ///
        /// @param index Valid position from the bottom of the stack.
        void Erase(std::size_t index);
        /// Synchronizes modal capture and text entry with the current stack.
        ///
        /// @param anythingHeld Whether to retain capture until the closing press is released.
        void Capture(bool anythingHeld);
        /// Checks for text entry from the top through the first modal scene.
        ///
        /// @return True if an accessible scene requests typed characters.
        bool IsTextWanted() const noexcept;
        /// Switches text entry through the controls window or host input fallback.
        ///
        /// @param on Whether to gather text input.
        void SetTextInput(bool on);

        interface::GameCanvas* canvas;             ///< Optional drawing service borrowed from the runtime.
        foundry::host::Presentation* presentation; ///< Optional source of the fitted picture's output dimensions.
        foundry::host::Input* input;               ///< Borrowed host keyboard, text and pointer source.
        input::Controls* controls;                 ///< Borrowed player input and capture service.
        const ButtonGlyphs* glyphs = nullptr;      ///< Optional atlas lookup for active-device prompts.
        /// Its state as the scenes were last recorded.
        std::uint64_t glyphState = 0;
        std::unique_ptr<InputSampler> sampler; ///< Tracks input transitions across frames.
        /// Font metrics provider, absent without a canvas.
        std::unique_ptr<TextMeasure> textMeasure;
        /// Reusable combined commands for a single canvas pass.
        std::unique_ptr<DrawList> drawList;
        std::vector<std::unique_ptr<Scene>> stack; ///< Scenes owned in layer order, topmost last.
        /// Changes made within the frame, applied once it ends.
        std::vector<Change> pending;
        bool inFrame = false;                        ///< Whether stack mutations must be queued.
        bool capturing = false;                      ///< Whether modal input is withheld from the game.
        bool textInput = false;                      ///< Last requested text collection state.
        float uiScale = 1.f;                         ///< Requested multiplier for canvas units.
        std::chrono::steady_clock::time_point start; ///< Monotonic origin for elapsed scene time.
        std::chrono::steady_clock::time_point last;  ///< Previous frame timestamp used to calculate the update delta.
    };
}
