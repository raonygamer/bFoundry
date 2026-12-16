#pragma once

#include <foundry/ui/scene/Scene.hpp>

#include <functional>
#include <string_view>
#include <vector>

namespace foundry::ui::debug
{
    /// Independently open tools in launcher order.
    enum class Tool
    {
        Missions,  ///< Level selection.
        Player,    ///< Player and free camera.
        Enemies,   ///< AI and placement.
        Films,     ///< Film selection.
        Pages,     ///< Loaded menus.
        Settings,  ///< Mod and runtime options.
        CPU,       ///< Translation controls.
        Functions, ///< Linked guest and translated code.
        Hooks,     ///< Hook registrations.
        System,    ///< Process and heap history.
        Threads,   ///< Host thread counters.
        Scene,     ///< Experimental collision assemblies.
        Physics,   ///< Solver history.
        Extension  ///< First mod registration slot.
    };

    /// @param text Searchable caption or value.
    /// @param query User's filter.
    /// @return True when the query occurs in the text, folding ASCII case.
    FOUNDRY_API bool MatchesFilter(std::string_view text, std::string_view query);

    /// A live tool hosted by the title-thread workspace.
    class ToolContent
    {
    public:
        virtual ~ToolContent() = default;
        /// @param time Scene clock.
        /// @param input Routed input, empty for passive windows.
        /// @param filter Current search string.
        /// @param active Whether this window owns keyboard navigation.
        /// @param wheel Signed notches over this window, regardless of keyboard focus.
        virtual void Update(const scene::FrameTime& time, scene::SceneInput& input, std::string_view filter, bool active, int wheel) = 0;
        /// @return True if a nested view handled Back.
        virtual bool Back() = 0;
        /// @param point Normalized pointer in the game viewport.
        /// @return Whether the tool handled a click outside the panels.
        virtual bool Pick(scene::Point point) = 0;
        /// Releases transient input state when returning to gameplay.
        virtual void Suspend() = 0;
    };

    /// Manages movable windows on one scene canvas. Pinned tools continue observing during gameplay.
    class FOUNDRY_API DebugWorkspace final : public scene::Scene
    {
    public:
        /// Creates a tool below its title bar.
        using Factory = std::function<std::unique_ptr<ToolContent>(DebugWorkspace&, Tool, scene::NodeID)>;

        /// @param face Font shared with the tools.
        /// @param make Constructs tool-specific controls on demand.
        /// @param click Short navigation sound.
        DebugWorkspace(scene::TextFont face, Factory make, std::function<void()> click);
        ~DebugWorkspace() override;
        /// @param edit True to capture input and restore the desktop, false to show pinned tools only.
        /// @param observe Keep every live tool visible and pass input through to the game.
        void SetEditing(bool edit, bool observe = false);
        bool Back() override;
        /// Clear the previous subtab's filter when navigating to a new page.
        /// @param tool Window whose query should be cleared.
        void ClearFilter(Tool tool);

    private:
        struct Window;
        /// @param tool Window to open or raise.
        void Open(Tool tool);
        /// Removes the frontmost tool and its callbacks.
        void CloseFront();
        /// @param window Window receiving focus.
        void Raise(Window& window);
        /// @param window Window whose position or dock changed.
        void Arrange(Window& window);
        /// Updates active drag, docking preview and keyboard capture.
        /// @param input Sample for this frame.
        void Route(scene::SceneInput& input);
        /// @param time Current clock.
        /// @param input Input sampled by the scene manager.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        scene::TextFont font;                         ///< Shared face.
        Factory create;                               ///< Content owner factory.
        std::function<void()> sound;                  ///< Navigation cue.
        scene::NodeID surface;                        ///< Logical drawing area.
        scene::NodeID strip;                          ///< Tool launcher.
        scene::NodeID preview;                        ///< Proposed dock placement.
        scene::Point size;                            ///< Current logical surface extent.
        std::vector<std::unique_ptr<Window>> windows; ///< Back to front in draw order.
        Window* dragging = nullptr;                   ///< Pointer capture, released on button up.
        scene::Point grab;                            ///< Pointer offset from the dragged corner.
        bool resizing = false;                        ///< Moving the lower right corner.
        bool watching = false;                        ///< All tools visible during gameplay.
        Window* hovered = nullptr;                    ///< Topmost content under the pointer for this frame.
        bool first = true;                            ///< Open the initial panel once the canvas has a size.
    };
}
