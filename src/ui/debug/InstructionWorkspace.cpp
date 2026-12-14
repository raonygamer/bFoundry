#include <foundry/ui/debug/InstructionPanel.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace foundry::ui::debug
{
    using namespace scene;
    using namespace bjit::guest;

    namespace
    {
        /// Instructions per second available to the host controls.
        constexpr std::array<std::uint32_t, 6> Rates = { 1, 10, 100, 1000, 10000, 100000 };
        constexpr std::array<std::string_view, 5> Names = { "STATE", "CODE", "DETAILS", "SYSTEM", "FUNCTIONS" }; ///< Toolbar and window names.
        constexpr float Header = 26.f;                                                                           ///< Title bar height.

        /// @param painter Command recorder.
        /// @param area Rectangle to decorate.
        /// @param title Active inspector.
        /// @param active True for the front window.
        void Frame(Painter& painter, Rect area, std::string_view title, bool active)
        {
            painter.Rectangle(area, RGBA(7, 16, 15, 229));
            painter.Rectangle({ area.X, area.Y, area.Width, Header }, active ? RGBA(40, 76, 64) : RGBA(19, 41, 36));
            painter.Text(title, area.GetOrigin() + Point{ 10, 5 }, 15.f, RGBA(235, 247, 242));
            painter.Text("X", { area.X + area.Width - 22.f, area.Y + 5.f }, 15.f, RGBA(173, 210, 191));
            painter.Text("//", { area.X + area.Width - 18.f, area.Y + area.Height - 18.f }, 14.f, RGBA(173, 210, 191));
        }
    }

    Rect InstructionPanel::Desktop() const
    {
        return { 0, 80.f, size.X, size.Y - 107.f };
    }

    void InstructionPanel::TogglePane(Pane pane)
    {
        if (!std::erase(order, pane))
        {
            order.push_back(pane);
        }
        else if (pane == Pane::Functions)
        {
            browser.Suspend();
            functionClick = false;
            functionWheel = 0;
        }
        editing.reset();
        typingQuery = false;
    }

    void InstructionPanel::Drag(bool release)
    {
        if (!dragging)
        {
            return;
        }
        auto& place = panes[std::to_underlying(*dragging)];
        place.Move(pointer, grab, resizing);
        if (release)
        {
            place.Tile = resizing ? Rect{} : WindowPlacement::Target(pointer, Desktop());
            dragging.reset();
        }
    }

    void InstructionPanel::Draw(Painter& painter)
    {
        hovered.reset();
        if (unobstructed)
        {
            if (browser.Selected())
                browser.Suspend();
            return;
        }
        if (!panes.front().Floating.Width)
        {
            panes[0].Floating = { 6, 84, 286, 491 };
            panes[1].Floating = { size.X - 394, 84, 388, 491 };
            panes[2].Floating = { size.X - 748, 84, 348, 491 };
            panes[3].Floating = { 15, 104, 906, 500 };
            panes[4].Floating = { 12, 84, size.X - 24, size.Y - 117 };
        }
        for (const auto pane : order)
        {
            auto& place = panes[std::to_underlying(pane)];
            place.Fit(Desktop(), { pane == Pane::Functions ? 420.f : 220.f, 220 });
            if (place.Bounds.Contains(pointer))
            {
                hovered = pane;
            }
        }
        painter.Rectangle({ 0, 0, size.X, 77 }, RGBA(6, 17, 15, 238));
        painter.Text("bFoundry  /  i386", { 15, 10 }, 20.f, White);
        hot = true;
        for (std::size_t index = 0; index < Names.size(); ++index)
        {
            const auto pane = static_cast<Pane>(index);
            Control(painter, { 190.f + 110.f * static_cast<float>(index), 6, 109, Row }, Names[index], [this, pane]
            {
                TogglePane(pane);
            }, std::ranges::find(order, pane) != order.end());
        }
        Control(painter, { 746, 6, 192, Row }, "SPACE  VIEW GAME", [this]
        {
            unobstructed = true;
        });
        painter.Text(snapshot ? std::format("STOP {}    EIP {:08X}", snapshot->Sequence, snapshot->Registers.EIP) : "GUEST RUNNING", { size.X - 24, 10 }, 18.f, Amber, TextAlign::Right);
        painter.SetTransform(Affine::Translation({ -26, -34 }));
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

        painter.SetTransform({});
        for (const auto pane : order)
        {
            DrawPane(pane, painter);
        }
        if (dragging && !resizing)
        {
            const Rect tile = WindowPlacement::Target(pointer, Desktop());
            if (tile.Width > 0.f)
            {
                painter.Rectangle(WindowPlacement::Dock(tile, Desktop()), RGBA(126, 213, 185, 60));
            }
        }
        painter.Rectangle({ 0, size.Y - 26.f, size.X, 26.f }, RGBA(6, 17, 15, 225));
        painter.Text(message.empty() ? "F4  Play with tools  /  Click an instruction for a breakpoint  /  Drag to dock  /  Space hides tools" : message, { 14, size.Y - 22.f }, 16.f, Ink);
    }

    void InstructionPanel::DrawPane(Pane pane, Painter& painter)
    {
        const auto index = std::to_underlying(pane);
        const Rect bounds = panes[index].Bounds;
        hot = hovered == pane;
        if (pane == Pane::Functions)
            painter.Rectangle(bounds, RGBA(7, 16, 15, 215));
        Frame(painter, bounds, Names[index], pane == order.back());
        buttons.push_back({ bounds, {} });
        const Rect body = { bounds.X, bounds.Y + Header, bounds.Width, bounds.Height - Header };
        painter.PushClip(body);
        if (pane == Pane::Functions)
        {
            painter.SetTransform(Affine::Translation(body.GetOrigin()));
            const float tools = body.Width - 197.f;
            const auto hint = functionQuery.empty() && !typingQuery ? "SEARCH   /  name, address or sig ..." : functionQuery + (typingQuery ? "_" : "");
            Control(painter, { 0, 0, tools, Row }, hint, [this]
            {
                typingQuery = true;
                editing.reset();
            }, typingQuery);
            Control(painter, { tools, 0, 88, Row }, "AT EIP", [this]
            {
                if (snapshot || location)
                    functionQuery = std::format("0x{:08X}", snapshot ? snapshot->Registers.EIP : *location);
            });
            Control(painter, { tools + 88, 0, 109, Row }, "TO CODE", [this]
            {
                if (browser.Selected())
                {
                    location = browser.Selected();
                    trail.clear();
                    std::erase(order, Pane::Code);
                    order.push_back(Pane::Code);
                }
            });
            const auto origin = body.GetOrigin() + Point{ 0, Row };
            const auto extent = body.GetSize() - Point{ 0, Row };
            painter.SetTransform(Affine::Translation(origin));
            const std::optional<Point> cursor = hot ? std::optional(pointer - origin) : std::nullopt;
            browser.Update(extent, cursor, std::exchange(functionClick, false), std::exchange(functionWheel, 0), functionQuery);
            browser.Draw(painter, extent);
        }
        else if (pane == Pane::Counters)
        {
            painter.SetTransform(Affine::Translation(body.GetOrigin() + Point{ 10, 6 }));
            const Point extent = body.GetSize() - Point{ 20, 12 };
            counters.Update(std::exchange(scroll, 0.f), extent);
            counters.Draw(painter, extent);
        }
        else
        {
            constexpr std::array<Rect, 3> Content = { { { 36, 112, 320, 550 }, { 364, 112, 466, 550 }, { 840, 112, 408, 550 } } };
            const Rect content = Content[index];
            const float ratio = std::min(body.Width / content.Width, body.Height / content.Height);
            const Point origin = body.GetOrigin() + (body.GetSize() - content.GetSize() * ratio) * .5f;
            painter.SetTransform(Affine::Translation(origin - content.GetOrigin() * ratio) * Affine::Scaling({ ratio, ratio }));
            switch (pane)
            {
            case Pane::State:
                Threads(painter);
                break;
            case Pane::Code:
                Code(painter);
                break;
            case Pane::Data:
                Details(painter);
                break;
            case Pane::Functions:
            case Pane::Counters:
                break;
            }
        }
        painter.SetTransform({});
        painter.PopClip();
    }
}
