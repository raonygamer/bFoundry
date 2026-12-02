#pragma once
#include <blackout/HUDLayer.hpp>
#include <cstddef>

namespace blackout
{
    enum class PanelControl
    {
        Action,
        Choice,
        Slider
    };

    struct PanelRow
    {
        const char* Label{};
        const char* Value{};
        const char* Description{};
        PanelControl Control{};
        bool Enabled{ true };
        float Fraction{};
        const char* const* Choices{};
        std::size_t Count{}, Selected{};
    };

    struct PanelView
    {
        const char* Title;
        const PanelRow* Rows;
        std::size_t Count;
        const char* Status;
    };

    // One state per live panel. Reset on close. No borrowed pointers survive draw().
    struct PanelState
    {
        std::size_t Focus{}, First{}, Choice{};
        bool Expanded{}, Dragging{}, MouseDown{}, Sampled{};
        float MouseX{}, MouseY{};
        unsigned Keys{};
        std::uint64_t RepeatAt{};
    };
    enum class PanelEvent
    {
        None,
        Close,
        Activate,
        Select,
        SetFraction
    };

    struct PanelResult
    {
        PanelEvent Event{};
        std::size_t Row{}, Choice{};
        float Fraction{};
    };

    struct HUDPanels
    {
        PanelResult (*Draw)(const HUDCanvas&, const PanelView&, PanelState&);
        void (*Notice)(const HUDCanvas&, const char*, const char*);

        PanelResult draw(const HUDCanvas& canvas, const PanelView& view, PanelState& state) const
        {
            return Draw(canvas, view, state);
        }

        void notice(const HUDCanvas& canvas, const char* title, const char* message) const
        {
            Notice(canvas, title, message);
        }
    };

    inline constexpr char HUDPanelsService[] = "blackout-ui.hud-panels.1";
}
