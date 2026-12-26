#pragma once

#include <bjit/guest/Machine.hpp>
#include <foundry/Export.hpp>
#include <foundry/host/platform/Window.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/ui/debug/FunctionBrowser.hpp>
#include <foundry/ui/debug/PerformanceView.hpp>
#include <foundry/ui/debug/WindowPlacement.hpp>
#include <foundry/ui/scene/DirectCanvas.hpp>
#include <foundry/ui/scene/Painter.hpp>

#include <atomic>
#include <chrono>
#include <functional>

namespace foundry::ui::debug
{
    /// An instruction view owned by the window loop. Only Open crosses from the game thread.
    class FOUNDRY_API InstructionPanel
    {
    public:
        /// @param cpu Machine whose debugger has been enabled at launch.
        /// @param hostWindow Main window serving independent key and pointer events.
        /// @param output Renderer accepting host frames.
        /// @param nativeFont Separate host-thread font, never borrowed by a game scene.
        InstructionPanel(bjit::guest::Machine& cpu, foundry::host::platform::Window& hostWindow, foundry::host::render::Renderer& output, std::unique_ptr<text::NativeFont> nativeFont);
        /// Withdraws the event handler and any current picture after the event loop ends.
        ~InstructionPanel();
        InstructionPanel(const InstructionPanel&) = delete;
        InstructionPanel& operator=(const InstructionPanel&) = delete;

        /// Requests the CPU panel from a title-side F7 action.
        void Open();
        /// Releases presentation on the window thread after an external resume.
        void Dismiss();

    private:
        static constexpr scene::Colour Ink = scene::RGBA(164, 202, 180);   ///< Default front end text.
        static constexpr scene::Colour White = scene::RGBA(243, 244, 240); ///< Current selection.
        static constexpr scene::Colour Faint = scene::RGBA(101, 136, 120); ///< Secondary details.
        static constexpr scene::Colour Amber = scene::RGBA(239, 197, 120); ///< Changed values and active stops.
        static constexpr float Row = 29.f;                                 ///< Distance between controls in logical units.

        /// Detail column alongside the selected thread and its code.
        enum class Detail
        {
            Vectors, ///< XMM and floating-point registers.
            Memory,  ///< Stack slots and pinned addresses.
            Blocks   ///< Dispatchable translations.
        };

        /// Live word pinned by the user.
        struct Watch
        {
            bjit::guest::Address Address;                  ///< Start of four bytes in guest memory.
            std::optional<std::uint32_t> Value;            ///< Last successful read, absent when unmapped.
            std::chrono::steady_clock::time_point Changed; ///< Time of the most recent change.
        };

        /// Hit area of a visible control, retained until the next layout.
        struct Button
        {
            scene::Rect Bounds;           ///< Logical coordinates in the current panel.
            std::function<void()> Select; ///< Host-only action.
        };

        /// @param event Main-thread refresh or input.
        /// @return Whether to consume the event before game input.
        bool Handle(const foundry::host::platform::PanelEvent& event);
        /// @param key USB keyboard usage.
        /// @param shift Whether Shift is held.
        /// @return Whether this is a debugger command.
        bool Key(std::uint32_t key, bool shift);
        /// Refreshes snapshots and draws without calling back into the title.
        void Refresh();
        /// Returns input and presentation to the game after releasing all stops.
        void Continue();
        /// Clears panel state and returns input without changing the guest.
        void Hide();
        /// @param id Guest thread to follow.
        void Select(bjit::guest::ThreadID id);
        /// Moves from a known instruction boundary, retaining the path for upward scrolling.
        /// @param notches Wheel movement, negative for later instructions.
        void ScrollCode(int notches);
        /// @param address Guest instruction whose breakpoint should change.
        /// @param scope Thread owning the displayed stop, zero for all threads.
        /// @param remove True when the row showed a breakpoint at click time.
        void Toggle(bjit::guest::Address address, bjit::guest::ThreadID scope, bool remove);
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

        /// @param painter Host-only drawing commands.
        void Details(scene::Painter& painter);
        /// @param painter Host-only drawing commands.
        void Memory(scene::Painter& painter);
        /// @param painter Host-only drawing commands.
        void Blocks(scene::Painter& painter);
        /// @param address Guest word to pin.
        void Pin(bjit::guest::Address address);
        /// @param address First entry to seek in a newly captured list.
        void CaptureBlocks(bjit::guest::Address address);
        /// @param direction Positive to scroll towards lower addresses, negative to scroll forwards.
        void ScrollBlocks(float direction);

        /// Each inspection tool has an independent, host-owned window.
        enum class Pane
        {
            State,    ///< Thread selection and registers.
            Code,     ///< Disassembly and breakpoints.
            Data,     ///< Memory, blocks and extended registers.
            Counters, ///< Process and heap counters.
            Functions ///< Guest functions and linked host output.
        };

        /// @return Desktop below the execution controls.
        scene::Rect Desktop() const;
        /// @param pane Window to toggle in the inspector.
        void TogglePane(Pane pane);
        /// @param pane Active inspector tool.
        /// @param painter Host-only command recorder.
        void DrawPane(Pane pane, scene::Painter& painter);
        /// @param painter Host-only thread list and CPU state.
        void Threads(scene::Painter& painter);
        /// @param release True at pointer release.
        void Drag(bool release);

        std::array<WindowPlacement, 5> panes = {};             ///< Bounds retained even for closed tools.
        std::vector<Pane> order = { Pane::State, Pane::Code }; ///< Visible tools from bottom to top.
        std::optional<Pane> dragging;                          ///< Window with pointer capture.
        scene::Point grab;                                     ///< Position within the captured handle.
        bool resizing = false;                                 ///< Drag mode at press.
        bool unobstructed = false;                             ///< Hide all controls without changing the stop.
        std::optional<Pane> hovered;                           ///< Topmost window under the pointer.
        bool hot = true;                                       ///< Whether controls in the current window take pointer input.
        FunctionBrowser browser;                               ///< Same linked viewer as the running workspace.
        std::string functionQuery;                             ///< Filter available even when the title is stopped.
        bool typingQuery = false;                              ///< Capture keyboard input for the filter.
        bool functionClick = false;                            ///< Pending click inside the linked columns.
        int functionWheel = 0;                                 ///< Wheel movement over those columns.
        PerformanceView counters;                              ///< Same graph component as the title's F7 scene.
        float scroll = 0.f;                                    ///< Wheel movement since the last system frame.
        Detail detail = Detail::Vectors;                       ///< Selected tool.
        bool enteringWatch = false;                            ///< Hex entry targets the watch list instead of disassembly.
        std::vector<Watch> watches;                            ///< Pinned addresses, independent of the selected thread.
        std::vector<bjit::guest::Translation> blocks;          ///< Snapshot taken only on request.
        std::size_t firstBlock = 0;                            ///< First visible translation.
        std::optional<std::size_t> selectedBlock;              ///< Entry chosen from the snapshot.
        bjit::guest::Machine& machine;                         ///< Instruction decoder and code metadata.
        bjit::guest::Debugger& debugger;                       ///< Machine-owned execution controller.
        foundry::host::platform::Window& window;               ///< Main-thread event source.
        foundry::host::render::Renderer& renderer;             ///< Independent presentation stream.
        std::unique_ptr<text::NativeFont> font;                ///< Host-only typeface.
        scene::DirectCanvas canvas;                            ///< Atlas and tessellation storage.
        scene::DrawList list;                                  ///< Reused commands in logical units.
        std::vector<Button> buttons;                           ///< Controls for the last displayed frame.
        std::atomic<bool> dismissed = false;                   ///< External resume request.
        std::atomic<bool> requested = false;                   ///< F7 tab request from the title.
        bool watching = false;                                 ///< Display without capturing gameplay controls.
        bool visible = false;                                  ///< Input and presentation ownership.
        scene::Point pointer = {};                             ///< Cursor in logical coordinates.
        scene::Point size = {};                                ///< Logical panel extent.
        std::vector<bjit::guest::DebugThread> threads;         ///< Recent copy of live dispatchers.
        bjit::guest::ThreadID selectedThread = 0;              ///< Thread under inspection.
        std::uint64_t sequence = 0;                            ///< Latest stop already handled.
        std::optional<bjit::guest::DebugSnapshot> snapshot;    ///< Current paused register file.
        std::optional<bjit::guest::DebugSnapshot> previous;    ///< Previous stop on the same thread.
        std::size_t firstThread = 0;                           ///< First visible thread.
        std::size_t rate = 0;                                  ///< Index of the selected instruction rate.
        std::vector<bjit::guest::Address> trail;               ///< Recently visited instruction boundaries.
        std::optional<bjit::guest::Address> location;          ///< Explicit disassembly location, otherwise follow EIP.
        std::optional<std::string> editing;                    ///< Hexadecimal entry when navigating to code.
        std::string message;                                   ///< Result of the last command.
    };
}
