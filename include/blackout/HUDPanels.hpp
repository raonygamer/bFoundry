#pragma once
#include <blackout/HUDLayer.hpp>
#include <cstddef>

namespace blackout
{
    enum class PanelControl
    {
        Action,
        Choice,
        Slider,
        Header // a section title that takes no focus; HUDTabPanels only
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
        SetFraction,
        Tab // HUDTabPanels only: Choice holds the requested tab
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

    struct PanelTabs
    {
        const char* const* Labels{};
        std::size_t Count{}, Active{};
    };

    // A panel with a tab bar and section headers. Click a tab, press Q or E, or pull a pad trigger to switch.
    // Keep one PanelState per tab so that each one remembers its focus.
    struct HUDTabPanels
    {
        PanelResult (*Draw)(const HUDCanvas&, const PanelTabs&, const PanelView&, PanelState&);

        PanelResult draw(const HUDCanvas& canvas, const PanelTabs& tabs, const PanelView& view, PanelState& state) const
        {
            return Draw(canvas, tabs, view, state);
        }
    };

    inline constexpr char HUDTabPanelsService[] = "blackout-ui.hud-tabs.1";
}
