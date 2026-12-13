#include <foundry/ui/debug/InstructionPanel.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/RulerTicks.hpp>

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
        /// Instructions per second available to the host controls.
        constexpr std::array<std::uint32_t, 6> Rates = { 1, 10, 100, 1000, 10000, 100000 };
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

    InstructionPanel::InstructionPanel(bjit::guest::Machine& cpu, runner::platform::Window& hostWindow, runner::render::Renderer& output, std::unique_ptr<text::NativeFont> nativeFont) :
        machine(cpu),
        debugger(*cpu.GetDebugger()),
        window(hostWindow),
        renderer(output),
        font(std::move(nativeFont)),
        canvas(*font)
    {
        window.SetPanelHandler([this](const runner::platform::PanelEvent& event)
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
        location.reset();
        editing.reset();
    }

    void InstructionPanel::Continue()
    {
        debugger.Resume();
        requested = false;
        systemView = false;
        visible = false;
        editing.reset();
        renderer.SubmitDirect({});
        window.SetPanelActive(false);
    }

    void InstructionPanel::Toggle(Address address)
    {
        if (points.contains(address))
        {
            debugger.RemoveBreakpoint(address);
            points.erase(address);
            message = std::format("Removed breakpoint at {:08X}", address);
        }
        else if (debugger.AddBreakpoint(address))
        {
            points.insert(address);
            message = std::format("Breakpoint at {:08X}", address);
        }
        else
        {
            message = "Breakpoint already set by another controller";
        }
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

    bool InstructionPanel::Handle(const runner::platform::PanelEvent& event)
    {
        using Kind = runner::platform::PanelEvent::Kind;
        if (event.Type == Kind::Key)
        {
            return Key(event.Key, event.Shift);
        }
        pointer = { event.Pointer.X * size.X, event.Pointer.Y * size.Y };
        if (event.Type == Kind::Refresh)
        {
            Refresh();
        }
        else if (visible && event.Type == Kind::Click)
        {
            for (const auto& button : buttons)
            {
                if (button.Bounds.Contains(pointer))
                {
                    button.Select();
                    break;
                }
            }
        }
        else if (visible && event.Type == Kind::Wheel)
        {
            if (systemView)
            {
                scroll += event.Scroll;
            }
            else if (detail == Detail::Blocks && pointer.X >= 832.f)
            {
                ScrollBlocks(event.Scroll);
            }
            else if (event.Scroll < 0 && firstThread + Page < threads.size())
            {
                firstThread++;
            }
            else if (event.Scroll > 0 && firstThread)
            {
                firstThread--;
            }
        }
        return visible;
    }

    void InstructionPanel::Refresh()
    {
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
        buttons.clear();
        list.Clear();
        Painter painter(list, size, *font);
        Draw(painter);
        if (auto picture = canvas.Build(list, { pixels.Width, pixels.Height }, scale); picture && !renderer.SubmitDirect(std::move(picture)))
        {
            Logger::Warn("debugger: direct presentation unavailable, F5 to resume");
            window.SetPanelActive(false);
            systemView = false;
            visible = false;
        }
    }

    void InstructionPanel::Control(Painter& painter, Rect bounds, std::string_view name, std::function<void()> action, bool selected)
    {
        const bool hover = action && bounds.Contains(pointer);
        if (hover || selected)
        {
            ButtonSelector selector;
            selector.Movie = ButtonSelector::Clip::Menu;
            selector.Lines = hover ? White : Ink;
            selector.BarWidth = 2.f;
            painter.SetTransform(Affine::Translation(bounds.GetOrigin()));
            selector.Draw(painter, bounds.GetSize());
            painter.SetTransform({});
        }
        painter.PushClip(bounds);
        const auto foreground = hover || selected ? White : Ink;
        painter.Text(name, bounds.GetOrigin() + Point{ 9.f, 4.f }, 19.f, action ? foreground : Faint);
        painter.PopClip();
        if (action)
        {
            buttons.push_back({ bounds, std::move(action) });
        }
    }

    void InstructionPanel::Draw(Painter& painter)
    {
        painter.Rectangle({ 0.f, 0.f, size.X, size.Y }, RGBA(4, 9, 9));
        painter.Rectangle({ 10.f, 10.f, size.X - 20.f, size.Y - 20.f }, RGBA(12, 23, 21));
        painter.Rectangle({ 24.f, 25.f, 2.f, size.Y - 50.f }, Ink);
        painter.SetTransform(Affine::Translation({ 24.f, 25.f }));
        const float clock = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch() % std::chrono::seconds(1)).count();
        RulerTicks{ .Tint = Faint, .Offset = 20.f * clock }.Draw(painter, { 10.f, size.Y - 50.f });
        painter.SetTransform({});
        painter.Text("bFoundry  /  CPU", { 48.f, 24.f }, 28.f, White);
        Control(painter, { 365, 23, 145, Row }, systemView ? "INSTRUCTIONS" : "SYSTEM", [this]
        {
            systemView = !systemView;
            editing.reset();
        }, systemView);
        painter.Text("GUEST  i386     /     F7  RETURN TO GAME", { size.X - 42.f, 28.f }, 18.f, Ink, TextAlign::Right);
        painter.Rectangle({ 48.f, 63.f, size.X - 88.f, 1.f }, Faint);
        Control(painter, { 48, 75, 145, Row }, "F5  RESUME", [this]
        {
            Continue();
        });
        Control(painter, { 200, 75, 154, Row }, "F6  PAUSE ALL", [this]
        {
            debugger.Pause();
        });
        const auto step = [&](float x, std::string_view label, StepKind kind)
        {
            std::function<void()> action;
            if (snapshot)
            {
                action = [this, kind]
                {
                    debugger.Step(selectedThread, kind);
                };
            }
            Control(painter, { x, 75, 143, Row }, label, std::move(action));
        };
        step(365, "F11  INTO", StepKind::Into);
        step(515, "F10  OVER", StepKind::Over);
        step(665, "SHIFT F11 OUT", StepKind::Out);
        Control(painter, { 820, 75, 175, Row }, std::format("{:>6}  INS/S  >", Rates[rate]), [this]
        {
            rate = (rate + 1) % Rates.size();
        });
        Control(painter, { 1004, 75, 94, Row }, "PACE", [this]
        {
            debugger.Pace(selectedThread, Rates[rate]);
        });
        Control(painter, { 1106, 75, 126, Row }, snapshot ? "RUN ONE" : "PAUSE ONE", [this]
        {
            if (snapshot)
            {
                debugger.Resume(selectedThread);
            }
            else
            {
                debugger.Pause(selectedThread);
            }
        });

        if (systemView)
        {
            painter.SetTransform(Affine::Translation({ 48.f, 128.f }));
            const Point extent = { size.X - 96.f, size.Y - 172.f };
            counters.Update(std::exchange(scroll, 0.f), extent);
            counters.Draw(painter, extent);
            painter.SetTransform({});
            return;
        }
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
        painter.Rectangle({ 363.f, 126.f, 1.f, 522.f }, Faint);
        painter.Rectangle({ 832.f, 126.f, 1.f, 522.f }, Faint);
        Code(painter);
        Registers(painter);
        Details(painter);
        painter.Rectangle({ 48.f, size.Y - 65.f, size.X - 88.f, 1.f }, Faint);
        painter.Text(message.empty() ? "Select an instruction to toggle a breakpoint. Pending threads stop when they return to guest code." : message, { 48.f, size.Y - 51.f }, 18.f, Ink);
    }

    void InstructionPanel::Code(Painter& painter)
    {
        painter.Text("INSTRUCTIONS", { 382.f, 127.f }, 19.f, White);
        Control(painter, { 535, 122, 105, Row }, "FOLLOW", [this]
        {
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
            Control(painter, { 380, y, 438, Row }, std::format("{} {:08X}  {}", at ? ">" : " ", address, instruction->Text), [this, address]
            {
                Toggle(address);
            }, at);
            if (points.contains(address))
            {
                painter.Rectangle({ 370.f, y + 9.f, 6.f, 10.f }, Amber);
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
