#pragma once

#include <bjit/guest/Machine.hpp>
#include <foundry/ui/scene/DirectCanvas.hpp>
#include <foundry/ui/scene/Painter.hpp>
#include <runner/platform/Window.hpp>
#include <runner/render/Renderer.hpp>

#include <atomic>
#include <chrono>
#include <functional>
#include <set>

namespace foundry::ui::debug
{
    /// An instruction view owned by the window loop. Only Open crosses from the game thread.
    class InstructionPanel
    {
    public:
        /// @param cpu Machine whose debugger has been enabled at launch.
        /// @param hostWindow Main window serving independent key and pointer events.
        /// @param output Renderer accepting host frames.
        /// @param nativeFont Separate host-thread font, never borrowed by a game scene.
        InstructionPanel(bjit::guest::Machine& cpu, runner::platform::Window& hostWindow, runner::render::Renderer& output, std::unique_ptr<text::NativeFont> nativeFont);
        /// Withdraws the event handler and any current picture after the event loop ends.
        ~InstructionPanel();
        InstructionPanel(const InstructionPanel&) = delete;
        InstructionPanel& operator=(const InstructionPanel&) = delete;

        /// Requests the CPU panel from a title-side F7 action.
        void Open();

    private:
        /// Hit area of a visible control, retained until the next layout.
        struct Button
        {
            scene::Rect Bounds;           ///< Logical coordinates in the current panel.
            std::function<void()> Select; ///< Host-only action.
        };

        /// @param event Main-thread refresh or input.
        /// @return Whether to consume the event before game input.
        bool Handle(const runner::platform::PanelEvent& event);
        /// @param key USB keyboard usage.
        /// @param shift Whether Shift is held.
        /// @return Whether this is a debugger command.
        bool Key(std::uint32_t key, bool shift);
        /// Refreshes snapshots and draws without calling back into the title.
        void Refresh();
        /// Returns input and presentation to the game after releasing all stops.
        void Continue();
        /// @param id Guest thread to follow.
        void Select(bjit::guest::ThreadID id);
        /// @param address Guest instruction whose breakpoint should change.
        void Toggle(bjit::guest::Address address);
        /// @param painter Host-only drawing commands.
        /// @param bounds Hit and text area.
        /// @param name Control caption.
        /// @param action Command, empty when disabled.
        /// @param selected Whether this is the active choice.
        void Control(scene::Painter& painter, scene::Rect bounds, std::string_view name, std::function<void()> action, bool selected = false);
        /// @param painter Host-only drawing commands.
        void Draw(scene::Painter& painter);
        /// @param painter Host-only drawing commands.
        void Code(scene::Painter& painter);
        /// @param painter Host-only drawing commands.
        void Registers(scene::Painter& painter);

        bjit::guest::Machine& machine;                      ///< Instruction decoder and code metadata.
        bjit::guest::Debugger& debugger;                    ///< Machine-owned execution controller.
        runner::platform::Window& window;                   ///< Main-thread event source.
        runner::render::Renderer& renderer;                 ///< Independent presentation stream.
        std::unique_ptr<text::NativeFont> font;             ///< Host-only typeface.
        scene::DirectCanvas canvas;                         ///< Atlas and tessellation storage.
        scene::DrawList list;                               ///< Reused commands in logical units.
        std::vector<Button> buttons;                        ///< Controls for the last displayed frame.
        std::atomic<bool> requested = false;                ///< F7 tab request from the title.
        bool visible = false;                               ///< Input and presentation ownership.
        scene::Point pointer = {};                          ///< Cursor in logical coordinates.
        scene::Point size = {};                             ///< Logical panel extent.
        std::vector<bjit::guest::DebugThread> threads;      ///< Recent copy of live dispatchers.
        bjit::guest::ThreadID selectedThread = 0;           ///< Thread under inspection.
        std::uint64_t sequence = 0;                         ///< Latest stop already handled.
        std::optional<bjit::guest::DebugSnapshot> snapshot; ///< Current paused register file.
        std::optional<bjit::guest::DebugSnapshot> previous; ///< Previous stop on the same thread.
        std::set<bjit::guest::Address> points;              ///< Global breakpoints installed by this view.
        std::size_t firstThread = 0;                        ///< First visible thread.
        std::size_t rate = 0;                               ///< Index of the selected instruction rate.
        std::optional<bjit::guest::Address> location;       ///< Explicit disassembly location, otherwise follow EIP.
        std::optional<std::string> editing;                 ///< Hexadecimal entry when navigating to code.
        std::string message;                                ///< Result of the last command.
    };
}
