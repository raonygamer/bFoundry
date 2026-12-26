#include <foundry/ui/debug/InstructionPanel.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <utility>

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <ranges>

namespace foundry::ui::debug
{
    using namespace scene;
    using namespace bjit::guest;

    namespace
    {
        constexpr std::size_t Page = 5; ///< Visible threads at once.

        /// @param status Current execution mode.
        /// @return Compact label for a thread row.
        std::string_view Name(DebugStatus status)
        {
            switch (status)
            {
            case DebugStatus::Paused:
                return "PAUSED";
            case DebugStatus::Pausing:
                return "PENDING";
            case DebugStatus::Paced:
                return "PACED";
            case DebugStatus::Stepping:
                return "STEPPING";
            default:
                return "RUNNING";
            }
        }
    }

    InstructionPanel::InstructionPanel(bjit::guest::Machine& cpu, foundry::host::platform::Window& hostWindow, foundry::host::render::Renderer& output, std::unique_ptr<text::NativeFont> nativeFont) :
        machine(cpu),
        debugger(*cpu.GetDebugger()),
        window(hostWindow),
        renderer(output),
        font(std::move(nativeFont)),
        canvas(*font)
    {
        window.SetPanelHandler([this](const foundry::host::platform::PanelEvent& event)
        {
            return Handle(event);
        });
    }

    InstructionPanel::~InstructionPanel()
    {
        window.SetPanelHandler({});
        renderer.ReleaseDirect();
    }

    void InstructionPanel::Open()
    {
        requested = true;
    }

    void InstructionPanel::Select(ThreadID id)
    {
        if (selectedThread != id)
        {
            snapshot.reset();
            previous.reset();
            selectedThread = id;
        }
        trail.clear();
        location.reset();
        editing.reset();
    }

    void InstructionPanel::Continue()
    {
        debugger.Resume();
        Hide();
    }

    void InstructionPanel::Dismiss()
    {
        dismissed = true;
    }

    void InstructionPanel::Hide()
    {
        requested = false;
        dragging.reset();
        unobstructed = false;
        visible = false;
        typingQuery = false;
        functionClick = false;
        functionWheel = 0;
        browser.Suspend();
        watching = false;
        editing.reset();
        renderer.SubmitDirect({});
        window.SetPanelActive(false);
    }

    void InstructionPanel::ScrollCode(int notches)
    {
        constexpr std::size_t Limit = 512;
        const int rows = std::clamp(notches, -5, 5) * 3;
        for (int row = 0; row < rows && !trail.empty(); ++row)
        {
            location = trail.back();
            trail.pop_back();
        }
        for (int row = 0; row > rows; --row)
        {
            const Address current = location.value_or(snapshot ? snapshot->Registers.EIP : 0);
            const auto decoded = machine.Disassemble(current);
            if (!decoded || current > UINT32_MAX - decoded->Length)
            {
                break;
            }
            const Address next = current + decoded->Length;
            if (!machine.Disassemble(next))
            {
                break;
            }
            if (trail.size() >= Limit)
            {
                trail.erase(trail.begin(), trail.begin() + Limit / 2);
            }
            trail.push_back(current);
            location = next;
        }
    }

    void InstructionPanel::Toggle(Address address, ThreadID scope, bool remove)
    {
        const bool changed = remove ? debugger.RemoveBreakpoint(address, scope) : debugger.AddBreakpoint(address, scope);
        if (!changed)
        {
            message = "Breakpoint changed in another controller";
            return;
        }
        message = std::format("{} breakpoint at {:08X}", remove ? "Removed" : "Set", address);
    }

    bool InstructionPanel::Key(std::uint32_t key, bool shift)
    {
        using namespace input::keys;
        if (key == F5)
        {
            Continue();
            return true;
        }
        if (key == F6)
        {
            Open();
            debugger.Pause();
            return true;
        }
        if (!visible)
        {
            return false;
        }
        if (key == F4)
        {
            watching = !watching;
            dragging.reset();
            editing.reset();
            unobstructed = false;
            window.SetPanelActive(!watching);
            if (watching)
                debugger.Resume();
            return true;
        }
        if (watching)
        {
            return false;
        }
        if (typingQuery)
        {
            if (key == Enter || key == Escape)
                typingQuery = false;
            else if (key == Delete)
                functionQuery.clear();
            else if (key == Backspace && !functionQuery.empty())
                functionQuery.pop_back();
            else if (functionQuery.size() < 192)
            {
                // Panel events carry USB keyboard usages even while the guest is stopped.
                constexpr auto DigitOne = 0x1Eu;
                constexpr auto Hyphen = 0x2Du;
                constexpr auto Semicolon = 0x33u;
                constexpr auto Slash = 0x38u;
                if (key >= A && key < A + 26)
                    functionQuery.push_back(static_cast<char>('a' + key - A));
                else if (key >= DigitOne && key < DigitOne + 10)
                    functionQuery.push_back("1234567890"[key - DigitOne]);
                else if (key == Space)
                    functionQuery.push_back(' ');
                else if (key == Slash)
                    functionQuery.push_back('?');
                else if (key == Hyphen)
                    functionQuery.push_back('_');
                else if (key == Semicolon)
                    functionQuery.push_back(':');
            }
            return true;
        }
        if (editing)
        {
            if (key == Escape)
            {
                editing.reset();
            }
            else if (key == Enter && !editing->empty())
            {
                Address target = 0;
                std::from_chars(editing->data(), editing->data() + editing->size(), target, 16);
                if (enteringWatch)
                {
                    Pin(target);
                }
                else
                {
                    trail.clear();
                    location = target;
                    if (detail == Detail::Blocks)
                    {
                        CaptureBlocks(target);
                    }
                }
                editing.reset();
            }
            else if (key == Backspace && !editing->empty())
            {
                editing->pop_back();
            }
            else if (editing->size() < 8)
            {
                if (key >= A && key < A + 6)
                {
                    editing->push_back(static_cast<char>('A' + key - A));
                }
                else if (key >= 0x1E && key <= 0x27)
                {
                    editing->push_back("1234567890"[key - 0x1E]);
                }
            }
            return true;
        }
        if (key == F7 || key == Escape)
        {
            Continue();
        }
        else if (key == Space)
        {
            unobstructed = !unobstructed;
            dragging.reset();
        }
        else if (key == F10 || key == F11)
        {
            const auto forward = shift ? StepKind::Out : StepKind::Into;
            debugger.Step(selectedThread, key == F10 ? StepKind::Over : forward);
        }
        else if (key == Up || key == Down)
        {
            const auto it = std::ranges::find(threads, selectedThread, &DebugThread::ID);
            if (it != threads.end())
            {
                const std::size_t index = static_cast<std::size_t>(it - threads.begin());
                const std::size_t next = (index + (key == Up ? threads.size() - 1 : 1)) % threads.size();
                Select(threads[next].ID);
                firstThread = next / Page * Page;
            }
        }
        return true;
    }

    bool InstructionPanel::Handle(const foundry::host::platform::PanelEvent& event)
    {
        using Kind = foundry::host::platform::PanelEvent::Kind;
        if (event.Type == Kind::Key)
        {
            return Key(event.Key, event.Shift);
        }
        pointer = { event.Pointer.X * size.X, event.Pointer.Y * size.Y };
        if (event.Type == Kind::Refresh)
        {
            Refresh();
        }
        else if (visible && event.Type == Kind::Release)
        {
            Drag(true);
        }
        else if (visible && event.Type == Kind::Click)
        {
            if (unobstructed)
            {
                unobstructed = false;
                return true;
            }
            typingQuery = false;
            for (auto it = order.rbegin(); it != order.rend(); ++it)
            {
                const Pane pane = *it;
                WindowPlacement& place = panes[std::to_underlying(pane)];
                const Rect bounds = place.Bounds;
                if (!bounds.Contains(pointer))
                {
                    continue;
                }
                std::erase(order, pane);
                order.push_back(pane);
                const Point local = pointer - bounds.GetOrigin();
                if (local.Y < 26.f && local.X > bounds.Width - 34.f)
                {
                    TogglePane(pane);
                    return true;
                }
                resizing = local.X >= bounds.Width - 20.f && local.Y >= bounds.Height - 20.f;
                if (local.Y < 26.f || resizing)
                {
                    dragging = pane;
                    grab = place.Grab(pointer, resizing);
                    return true;
                }
                if (pane == Pane::Functions && local.Y >= 26.f + Row)
                {
                    functionClick = true;
                    return true;
                }
                break;
            }
            for (const auto& button : buttons | std::views::reverse)
            {
                if (button.Bounds.Contains(pointer))
                {
                    if (button.Select)
                    {
                        button.Select();
                    }
                    break;
                }
            }
        }
        else if (visible && event.Type == Kind::Wheel)
        {
            if (hovered == Pane::Functions)
            {
                functionWheel += event.Scroll;
            }
            else if (hovered == Pane::Counters)
            {
                scroll += event.Scroll;
            }
            else if (detail == Detail::Blocks && hovered == Pane::Data)
            {
                ScrollBlocks(event.Scroll);
            }
            else if (hovered == Pane::Code)
            {
                ScrollCode(event.Scroll);
            }
            else if (hovered == Pane::State && event.Scroll < 0 && firstThread + Page < threads.size())
            {
                firstThread++;
            }
            else if (hovered == Pane::State && event.Scroll > 0 && firstThread)
            {
                firstThread--;
            }
        }
        return visible;
    }

    void InstructionPanel::Refresh()
    {
        if (dismissed.exchange(false) && visible)
        {
            Hide();
        }
        threads = debugger.GetThreads();
        const auto latest = std::ranges::max_element(threads, {}, [](const DebugThread& thread)
        {
            return thread.Status == DebugStatus::Paused ? thread.Sequence : 0;
        });
        if (latest != threads.end() && latest->Status == DebugStatus::Paused && latest->Sequence > sequence)
        {
            sequence = latest->Sequence;
            if (!visible || !debugger.GetSnapshot(selectedThread))
            {
                Select(latest->ID);
                firstThread = static_cast<std::size_t>(latest - threads.begin()) / Page * Page;
            }
            Open();
        }
        if (requested.exchange(false))
        {
            watching = false;
            visible = true;
            window.SetPanelActive(true);
        }
        if (!visible)
        {
            return;
        }
        if (!threads.empty() && std::ranges::find(threads, selectedThread, &DebugThread::ID) == threads.end())
        {
            Select(threads.front().ID);
        }
        const auto current = debugger.GetSnapshot(selectedThread);
        if (snapshot && (!current || snapshot->Sequence != current->Sequence))
        {
            previous = snapshot;
        }
        snapshot = current;
        const auto pixels = window.GetPixelSize();
        if (!pixels.Width || !pixels.Height)
        {
            return;
        }
        const float scale = std::min(static_cast<float>(pixels.Width) / 1280.f, static_cast<float>(pixels.Height) / 720.f);
        size = { static_cast<float>(pixels.Width) / scale, static_cast<float>(pixels.Height) / scale };
        Drag(false);
        buttons.clear();
        list.Clear();
        Painter painter(list, size, *font);
        Draw(painter);
        if (auto picture = canvas.Build(list, { pixels.Width, pixels.Height }, scale); picture && !renderer.SubmitDirect(std::move(picture)))
        {
            Logger::Warn("debugger: direct presentation unavailable, F5 to resume");
            Hide();
        }
    }

    void InstructionPanel::Control(Painter& painter, Rect bounds, std::string_view name, std::function<void()> action, bool selected)
    {
        const Affine transform = painter.GetTransform();
        const Point origin = transform.Apply(bounds.GetOrigin());
        const Point extent = transform.Apply(bounds.GetSize()) - transform.Apply({});
        const Rect screen = { origin.X, origin.Y, extent.X, extent.Y };
        const bool hover = hot && action && screen.Contains(pointer);
        if (hover || selected)
        {
            ButtonSelector selector;
            selector.Movie = ButtonSelector::Clip::Menu;
            selector.Lines = hover ? White : Ink;
            selector.BarWidth = 2.f;
            painter.SetTransform(transform * Affine::Translation(bounds.GetOrigin()));
            selector.Draw(painter, bounds.GetSize());
            painter.SetTransform(transform);
        }
        painter.PushClip(bounds);
        const auto foreground = hover || selected ? White : Ink;
        painter.Text(name, bounds.GetOrigin() + Point{ 9.f, 4.f }, 19.f, action ? foreground : Faint);
        painter.PopClip();
        if (action)
        {
            buttons.push_back({ screen, std::move(action) });
        }
    }

    void InstructionPanel::Threads(Painter& painter)
    {
        painter.Text("GUEST THREADS", { 48.f, 127.f }, 19.f, White);
        painter.Text("UP / DOWN", { 340.f, 127.f }, 17.f, Faint, TextAlign::Right);
        if (firstThread >= threads.size())
        {
            firstThread = 0;
        }
        for (std::size_t index = firstThread; index < std::min(threads.size(), firstThread + Page); index++)
        {
            const auto& thread = threads[index];
            const auto label = std::format("{:>3}  {:<8} {}", thread.ID, Name(thread.Status), thread.Binding ? std::format("H {:08X}", thread.Binding) : "");
            Control(painter, { 48.f, 159.f + static_cast<float>(index - firstThread) * Row, 299.f, Row }, label, [this, id = thread.ID]
            {
                Select(id);
            }, selectedThread == thread.ID);
        }
        painter.Text("H  HOST BINDING", { 49.f, 314.f }, 16.f, Faint);
        painter.Text(std::format("{} THREADS", threads.size()), { 338.f, 314.f }, 16.f, Faint, TextAlign::Right);
        Registers(painter);
    }

    void InstructionPanel::Code(Painter& painter)
    {
        painter.Text("INSTRUCTIONS", { 382.f, 127.f }, 19.f, White);
        Control(painter, { 535, 122, 105, Row }, "FOLLOW", [this]
        {
            trail.clear();
            location.reset();
            editing.reset();
        });
        Control(painter, { 648, 122, 170, Row }, editing && !enteringWatch ? "0x" + *editing + "_" : "GO TO ADDRESS", [this]
        {
            enteringWatch = false;
            editing.emplace();
        }, editing.has_value() && !enteringWatch);
        Address address = location.value_or(snapshot ? snapshot->Registers.EIP : 0);
        if (!address)
        {
            painter.Text("Pause a thread or enter a code address.", { 384, 163 }, 18.f, Faint);
            return;
        }
        if (const auto symbol = GetRuntime().GetSymbols().At(address))
        {
            painter.PushClip({ 380.f, 594.f, 438.f, Row });
            painter.Text(symbol->GetName(), { 382.f, 597.f }, 18.f, Amber);
            painter.PopClip();
        }
        const auto points = debugger.GetBreakpoints();
        for (int index = 0; index < 15; ++index)
        {
            const float y = 159.f + static_cast<float>(index) * Row;
            const auto instruction = machine.Disassemble(address);
            if (!instruction)
            {
                painter.Text(std::format("{:08X}    unavailable", address), { 389.f, y }, 18.f, Faint);
                break;
            }
            const bool at = snapshot && snapshot->Registers.EIP == address;
            const bool global = std::ranges::binary_search(points, DebugBreakpoint{ address, 0 });
            const bool local = selectedThread && std::ranges::binary_search(points, DebugBreakpoint{ address, selectedThread });
            const ThreadID scope = local ? selectedThread : 0;
            Control(painter, { 380, y, 438, Row }, std::format("{} {:08X}  {}", at ? ">" : " ", address, instruction->Text), [this, address, scope, remove = global || local]
            {
                Toggle(address, scope, remove);
            }, at);
            if (global)
            {
                painter.Rectangle({ 370.f, y + 9.f, 6.f, 10.f }, Amber);
            }
            if (local)
            {
                painter.Rectangle({ 377.f, y + 9.f, 6.f, 10.f }, RGBA(246, 133, 204));
            }
            address += instruction->Length;
        }
        if (snapshot)
        {
            painter.Text(std::format("HOST RESUME  {:016X}", snapshot->HostResume), { 382.f, 626.f }, 17.f, Faint);
        }
    }

    void InstructionPanel::Registers(Painter& painter)
    {
        painter.Text("REGISTERS", { 48.f, 354.f }, 19.f, White);
        if (!snapshot)
        {
            painter.Text("Awaiting a stop", { 48, 389 }, 18.f, Ink);
            return;
        }
        const auto& state = *snapshot;
        painter.Text(std::format("STOP {}", state.Sequence), { 340.f, 354.f }, 17.f, Amber, TextAlign::Right);
        constexpr std::array<std::pair<std::string_view, std::uint32_t RegisterState::*>, 10> Fields = { { { "EIP", &RegisterState::EIP }, { "EFLAGS", &RegisterState::EFLAGS }, { "EAX", &RegisterState::EAX }, { "ECX", &RegisterState::ECX }, { "EDX", &RegisterState::EDX }, { "EBX", &RegisterState::EBX }, { "ESP", &RegisterState::ESP }, { "EBP", &RegisterState::EBP }, { "ESI", &RegisterState::ESI }, { "EDI", &RegisterState::EDI } } };
        float y = 381.f;
        for (const auto& [name, member] : Fields)
        {
            const auto value = state.Registers.*member;
            painter.Text(name, { 50.f, y }, 19.f, Ink);
            painter.Text(std::format("{:08X}", value), { 330.f, y }, 19.f, previous && previous->Registers.*member != value ? Amber : White, TextAlign::Right);
            y += 26.f;
        }
    }

    void InstructionPanel::Details(Painter& painter)
    {
        const auto tab = [&](float left, std::string_view label, Detail tool)
        {
            Control(painter, { left, 122, 117, Row }, label, [this, tool]
            {
                detail = tool;
                editing.reset();
                if (detail == Detail::Blocks)
                {
                    CaptureBlocks(location.value_or(snapshot ? snapshot->Registers.EIP : 0));
                }
            }, detail == tool);
        };
        tab(851, "SIMD", Detail::Vectors);
        tab(980, "MEMORY", Detail::Memory);
        tab(1109, "BLOCKS", Detail::Blocks);
        if (detail == Detail::Memory)
        {
            Memory(painter);
            return;
        }
        if (detail == Detail::Blocks)
        {
            Blocks(painter);
            return;
        }
        if (!snapshot)
        {
            return;
        }
        const auto& state = *snapshot;
        painter.Text("X87   /   MMX", { 852.f, 392.f }, 19.f, White);
        for (std::size_t index = 0; index < 8; index++)
        {
            const auto& word = state.XMM[index].U32;
            const bool changed = previous && !std::ranges::equal(state.XMM[index].U8, previous->XMM[index].U8);
            painter.Text(std::format("X{} {:08X} {:08X} {:08X} {:08X}", index, word[3], word[2], word[1], word[0]), { 852.f, 160.f + 25.f * static_cast<float>(index) }, 18.f, changed ? Amber : Ink);
            const auto physical = ((state.FPUStatus >> 11) + index) % 8;
            std::string line = std::format("ST{} / MM{}   ", index, physical);
            if (state.FPUTags & (1u << physical))
            {
                for (const auto byte : state.ST[index] | std::views::reverse)
                {
                    line += std::format("{:02X}", byte);
                }
            }
            else
            {
                line += "empty";
            }
            painter.Text(line, { 852.f, 422.f + 25.f * static_cast<float>(index) }, 18.f, Ink);
        }
        painter.Text(std::format("MXCSR  {:08X}", state.MXCSR), { 852.f, 363.f }, 17.f, Faint);
        painter.Text(std::format("CONTROL  {:04X}    STATUS  {:04X}", state.FPUControl, state.FPUStatus), { 852.f, 626.f }, 17.f, Faint);
    }
}
