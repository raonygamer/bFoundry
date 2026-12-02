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
            Back = 32
        };

        constexpr float s_Left = 12, s_Top = 12, s_Start = 41, s_Height = 22;
        constexpr std::size_t s_Visible = 13;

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

        std::size_t scroll(std::size_t first, std::size_t selected, std::size_t count)
        {
            if (selected < first)
                return selected;
            if (selected >= first + s_Visible)
                return selected - s_Visible + 1;
            return std::min(first, count > s_Visible ? count - s_Visible : 0);
        }

        std::size_t move(std::size_t at, std::size_t count, int dir)
        {
            if (!count)
                return 0;
            return dir < 0 ? (at ? at - 1 : count - 1) : (at + 1) % count;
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
        return api.publishService(HUDPanelsService, &s_Service);
    }

    HUDPanels::Input HUDPanels::sample(PanelState& state, float width) const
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
        if (!view.Count || !view.Rows)
            return {};
        state.Focus = std::min(state.Focus, view.Count - 1);
        const auto input = s_Instance.sample(state, c.Width);
        const auto width = panelWidth(c), right = s_Left + width;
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
        const auto& field = view.Rows[state.Focus];
        const auto count = state.Expanded ? field.Count : view.Count;
        auto& cursor = state.Expanded ? state.Choice : state.Focus;
        cursor = std::min(cursor, count - 1);
        if (input.Keys & (Up | Down))
            cursor = move(cursor, count, input.Keys & Up ? -1 : 1);
        state.First = scroll(state.First, cursor, count);
        const auto visible = std::min(count, s_Visible);
        const float footer = s_Start + visible * s_Height;
        const bool inside = input.X >= s_Left && input.X < right && input.Y >= s_Start && input.Y < footer;
        if (inside && (input.Moved || input.Click) && !state.Dragging)
            cursor = std::min(count - 1, state.First + std::size_t((input.Y - s_Start) / s_Height));
        c.rectangle(s_Left, s_Top, width, footer + 47 - s_Top, .035f, .94f);
        c.rectangle(s_Left, s_Top, width, 2, .56f, 1);
        text(c, state.Expanded ? field.Label : view.Title, s_Left + 7, s_Top + 4, 15, width - 45, .86f);
        c.plainText("X", right - 18, s_Top + 4, 14, .8f, 1);
        for (std::size_t i = 0; i < visible; ++i)
        {
            const auto index = state.First + i;
            const float y = s_Start + i * s_Height;
            const auto& row = state.Expanded ? field : view.Rows[index];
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
                state.First = scroll(0, state.Choice, row.Count);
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
