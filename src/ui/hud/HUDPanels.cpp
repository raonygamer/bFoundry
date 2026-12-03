#include "HUDPanels.hpp"
#include <algorithm>
#include <blackout/ServiceRef.hpp>
#include <chrono>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ui
{
    using namespace blackout;

    namespace
    {
        enum Key : unsigned
        {
            Up = 1,
            Down = 2,
            Left = 4,
            Right = 8,
            Confirm = 16,
            Back = 32,
            PreviousTab = 64,
            NextTab = 128
        };

        constexpr float s_Left = 12, s_Top = 12, s_Start = 41, s_Height = 22;
        constexpr std::size_t s_Visible = 13, s_TabbedVisible = 14;

        float panelWidth(const HUDCanvas& canvas)
        {
            return std::min(470.f, canvas.Width - 2 * s_Left);
        }

        void text(const HUDCanvas& c, const char* text, float x, float y, float size, float available, float ink)
        {
            if (!text || !*text || available <= 0)
                return;
            const float width = c.measure(text, size);
            c.plainText(text, x, y, width > available ? size * available / width : size, ink, 1);
        }

        std::size_t scroll(std::size_t first, std::size_t selected, std::size_t count, std::size_t shown)
        {
            if (selected < first)
                return selected;
            if (selected >= first + shown)
                return selected - shown + 1;
            return std::min(first, count > shown ? count - shown : 0);
        }

        std::size_t move(std::size_t at, std::size_t count, int dir)
        {
            if (!count)
                return 0;
            return dir < 0 ? (at ? at - 1 : count - 1) : (at + 1) % count;
        }

        // The next row that can take focus, or at when there are none.
        std::size_t focusable(const PanelRow* rows, std::size_t at, std::size_t count, int dir)
        {
            for (std::size_t tried = 0; tried < count; ++tried)
            {
                if (rows[at].Control != PanelControl::Header)
                    return at;
                at = move(at, count, dir);
            }
            return at;
        }

        void drawTabs(const HUDCanvas& c, const PanelTabs& tabs, float width)
        {
            const float each = width / float(tabs.Count);
            for (std::size_t i = 0; i < tabs.Count; ++i)
            {
                const float x = s_Left + each * float(i);
                const bool active = i == tabs.Active;
                c.rectangle(x + 1, s_Start, each - 2, s_Height - 2, active ? .34f : .11f, 1);
                if (active)
                    c.rectangle(x + 1, s_Start + s_Height - 4, each - 2, 2, .8f, 1);
                const char* label = tabs.Labels[i];
                const float inset = std::max(4.f, (each - c.measure(label, 12)) / 2);
                text(c, label, x + inset, s_Start + 2, 12, each - 8, active ? .95f : .66f);
            }
        }
    }

    HUDPanels HUDPanels::s_Instance;

    bool HUDPanels::publish(const ModAPI& api)
    {
        // These are host-owned device interfaces and live for the lifetime of the game.
        ServiceRef<PointerInput> pointer(api, PointerInputService);
        ServiceRef<KeyboardHardware> keys(api, KeyboardHardwareService);
        ServiceRef<InputPolling> ports(api, InputPollingService);
        s_Instance.m_Pointer = pointer ? &*pointer : nullptr;
        s_Instance.m_Keyboard = keys ? &*keys : nullptr;
        s_Instance.m_Ports = ports ? &*ports : nullptr;
        static constexpr blackout::HUDPanels s_Service{ draw, notice };
        static constexpr blackout::HUDTabPanels s_Tabbed{ drawTabbed };
        return api.publishService(HUDPanelsService, &s_Service) && api.publishService(HUDTabPanelsService, &s_Tabbed);
    }

    HUDPanels::Input HUDPanels::sample(PanelState& state, float width, bool tabbed) const
    {
        Input input{};
        if (!m_Pointer || !m_Pointer->read(input.X, input.Y, input.Down))
        {
            state.Sampled = false;
            state.Dragging = false;
            return input;
        }
        input.X *= width;
        input.Y *= 480.f;
        input.Click = state.Sampled && input.Down && !state.MouseDown;
        input.Moved = state.Sampled && (input.X != state.MouseX || input.Y != state.MouseY);
        state.MouseX = input.X;
        state.MouseY = input.Y;
        state.MouseDown = input.Down;
        const auto pad = m_Ports ? m_Ports->read(0).Physical : GamepadButtons{};
        unsigned held = pad.Digital & 15;
        if (pad.Analog[0] > 32)
            held |= Confirm;
        if (pad.Analog[1] > 32)
            held |= Back;
        if (tabbed && pad.Analog[6] > 32)
            held |= PreviousTab;
        if (tabbed && pad.Analog[7] > 32)
            held |= NextTab;
        if (m_Keyboard)
        {
            if (m_Keyboard->held(VK_UP))
                held |= Up;
            if (m_Keyboard->held(VK_DOWN))
                held |= Down;
            if (m_Keyboard->held(VK_LEFT))
                held |= Left;
            if (m_Keyboard->held(VK_RIGHT))
                held |= Right;
            if (m_Keyboard->held(VK_RETURN) || m_Keyboard->held(VK_SPACE))
                held |= Confirm;
            if (m_Keyboard->held(VK_BACK))
                held |= Back;
            if (tabbed && m_Keyboard->held('Q'))
                held |= PreviousTab;
            if (tabbed && m_Keyboard->held('E'))
                held |= NextTab;
        }
        const auto now = std::uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        input.Keys = state.Sampled ? held & ~state.Keys : 0;
        if (!state.Sampled || held != state.Keys)
            state.RepeatAt = now + 350;
        else if (held && now >= state.RepeatAt)
        {
            input.Keys |= held & (Left | Right | Up | Down);
            state.RepeatAt = now + 90;
        }
        state.Sampled = true;
        state.Keys = held;
        return input;
    }

    PanelResult HUDPanels::draw(const HUDCanvas& c, const PanelView& view, PanelState& state)
    {
        return present(c, nullptr, view, state);
    }

    PanelResult HUDPanels::drawTabbed(const HUDCanvas& c, const PanelTabs& tabs, const PanelView& view, PanelState& state)
    {
        if (!tabs.Count || !tabs.Labels || tabs.Active >= tabs.Count)
            return {};
        return present(c, &tabs, view, state);
    }

    PanelResult HUDPanels::present(const HUDCanvas& c, const PanelTabs* tabs, const PanelView& view, PanelState& state)
    {
        if (!view.Count || !view.Rows)
            return {};
        state.Focus = focusable(view.Rows, std::min(state.Focus, view.Count - 1), view.Count, 1);
        const auto input = s_Instance.sample(state, c.Width, tabs != nullptr);
        const auto width = panelWidth(c), right = s_Left + width;
        const auto shown = tabs ? s_TabbedVisible : s_Visible;
        const float top = tabs ? s_Start + s_Height : s_Start;
        if (!input.Down)
            state.Dragging = false;
        if (state.Expanded && (!view.Rows[state.Focus].Choices || !view.Rows[state.Focus].Count || !view.Rows[state.Focus].Enabled))
            state.Expanded = false;
        if (input.Keys & Back || (input.Click && input.Y >= s_Top && input.Y < s_Start && input.X >= right - 28 && input.X < right))
        {
            if (!state.Expanded)
                return { PanelEvent::Close };
            state.Expanded = false;
        }
        if (tabs && !state.Expanded)
        {
            if (input.Keys & (PreviousTab | NextTab))
                return { PanelEvent::Tab, 0, move(tabs->Active, tabs->Count, (input.Keys & PreviousTab) ? -1 : 1) };
            if (input.Click && input.Y >= s_Start && input.Y < top && input.X >= s_Left && input.X < right)
                return { PanelEvent::Tab, 0, std::min(tabs->Count - 1, std::size_t((input.X - s_Left) / (width / float(tabs->Count)))) };
        }
        const auto& field = view.Rows[state.Focus];
        const auto count = state.Expanded ? field.Count : view.Count;
        auto& cursor = state.Expanded ? state.Choice : state.Focus;
        cursor = std::min(cursor, count - 1);
        if (input.Keys & (Up | Down))
        {
            const int dir = input.Keys & Up ? -1 : 1;
            cursor = move(cursor, count, dir);
            if (!state.Expanded)
                cursor = focusable(view.Rows, cursor, count, dir);
        }
        state.First = scroll(state.First, cursor, count, shown);
        // keep a header in sight above the first row of its section
        if (!state.Expanded && state.First && cursor == state.First && view.Rows[state.First - 1].Control == PanelControl::Header)
            --state.First;
        const auto visible = std::min(count, shown);
        const float footer = top + visible * s_Height;
        bool inside = input.X >= s_Left && input.X < right && input.Y >= top && input.Y < footer;
        if (inside && (input.Moved || input.Click) && !state.Dragging)
        {
            const auto hovered = std::min(count - 1, state.First + std::size_t((input.Y - top) / s_Height));
            if (state.Expanded || view.Rows[hovered].Control != PanelControl::Header)
                cursor = hovered;
            else
                inside = false;
        }
        c.rectangle(s_Left, s_Top, width, footer + 47 - s_Top, .035f, .94f);
        c.rectangle(s_Left, s_Top, width, 2, .56f, 1);
        text(c, state.Expanded ? field.Label : view.Title, s_Left + 7, s_Top + 4, 15, width - 45, .86f);
        c.plainText("X", right - 18, s_Top + 4, 14, .8f, 1);
        if (tabs)
            drawTabs(c, *tabs, width);
        for (std::size_t i = 0; i < visible; ++i)
        {
            const auto index = state.First + i;
            const float y = top + i * s_Height;
            const auto& row = state.Expanded ? field : view.Rows[index];
            if (!state.Expanded && row.Control == PanelControl::Header)
            {
                c.rectangle(s_Left + 6, y + s_Height - 2, width - 12, 1, .3f, 1);
                text(c, row.Label, s_Left + 8, y + 4, 11, width - 16, .6f);
                continue;
            }
            if (index == cursor)
                c.rectangle(s_Left, y, width, s_Height, .26f, 1);
            const float ink = row.Enabled ? .85f : .49f;
            const char* label = state.Expanded ? field.Choices[index] : row.Label;
            const bool value = !state.Expanded && row.Value != nullptr;
            text(c, label, s_Left + 8, y + 2, 13, value ? width * .45f : width - 16, ink);
            if (value)
            {
                text(c, row.Value, s_Left + width * .48f, y + 2, 13, width * .5f, ink);
                if (row.Control == PanelControl::Slider)
                {
                    c.rectangle(s_Left + width * .48f, y + s_Height - 4, width * .5f, 2, .2f, 1);
                    c.rectangle(s_Left + width * .48f, y + s_Height - 4, width * .5f * std::clamp(row.Fraction, 0.f, 1.f), 2, .72f, 1);
                }
            }
        }
        const auto& row = view.Rows[state.Focus];
        text(c, row.Description, s_Left + 7, footer + 2, 12, width - 14, .72f);
        text(c, view.Status, s_Left + 7, footer + 21, 12, width - 14, .81f);
        const bool activate = (input.Click && inside) || (input.Keys & Confirm);
        if (state.Expanded)
        {
            if (activate)
            {
                state.Expanded = false;
                return { PanelEvent::Select, state.Focus, state.Choice };
            }
            return {};
        }
        if (!row.Enabled)
            return {};
        if (row.Control == PanelControl::Slider)
        {
            if (input.Click && inside && input.X >= s_Left + width * .48f)
                state.Dragging = true;
            if (state.Dragging)
                return { PanelEvent::SetFraction, state.Focus, 0, std::clamp((input.X - s_Left - width * .48f) / (width * .5f), 0.f, 1.f) };
            if (input.Keys & (Left | Right))
                return { PanelEvent::SetFraction, state.Focus, 0, std::clamp(row.Fraction + ((input.Keys & Left) ? -.01f : .01f), 0.f, 1.f) };
        }
        if (row.Control == PanelControl::Choice && row.Count)
        {
            if (input.Keys & (Left | Right))
                return { PanelEvent::Select, state.Focus, move(row.Selected, row.Count, (input.Keys & Left) ? -1 : 1) };
            if (activate)
            {
                state.Expanded = true;
                state.Choice = std::min(row.Selected, row.Count - 1);
                state.First = scroll(0, state.Choice, row.Count, shown);
            }
        }
        if (row.Control == PanelControl::Action && activate)
            return { PanelEvent::Activate, state.Focus };
        return {};
    }

    void HUDPanels::notice(const HUDCanvas& c, const char* title, const char* message)
    {
        float width = std::min(panelWidth(c), std::max(c.measure(title, 13), c.measure(message, 12)) + 16);
        c.rectangle(s_Left, s_Top, width, 42, .035f, .78f);
        text(c, title, s_Left + 6, s_Top + 2, 13, width - 12, .84f);
        text(c, message, s_Left + 6, s_Top + 20, 12, width - 12, .77f);
    }
}
