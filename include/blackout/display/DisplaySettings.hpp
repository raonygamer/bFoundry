#pragma once

#include <blackout/Export.hpp>

#include <blackout/display/RenderResolution.hpp>

#include <brunner/Presentation.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace blackout
{
    class Settings;
}

namespace blackout::ui::options
{
    struct OptionPage;
}

namespace blackout::display
{
    // How bRunner shows the game, as MONITOR sets it: the display the window is on, its
    // mode and resolution, which wait for APPLY, the render scale, vertical sync, HDR
    // output, the frame rate's limit and the game's brightness, which change at once. HDR
    // lifts the game's highlights toward the display's peak. Read from the settings
    // and applied as it is made, and kept in them. On the title's thread.
    class BLACKOUT_API DisplaySettings
    {
    public:
        // The frame rate limits offered, in their order: RefreshRate and Unlimited last.
        static constexpr std::uint32_t RefreshRate = brunner::Presentation::RefreshRateLimit;
        static constexpr std::uint32_t Unlimited = 0;
        static constexpr std::array<std::uint32_t, 11> FrameLimits = { 30, 60, 75, 90, 120, 144, 165, 240, 360, RefreshRate, Unlimited };

        // presentation and settings must outlive it.
        DisplaySettings(brunner::Presentation& presentation, Settings& settings);

        RenderResolution& render() noexcept
        {
            return m_Render;
        }

        // Adds MONITOR's rows at their orders, its APPLY and DEFAULTS, and takes the
        // displays in again as it opens, its placement as it is.
        void add(ui::options::OptionPage& monitor);

    private:
        struct Placement
        {
            std::string Display;
            brunner::WindowMode Mode = brunner::WindowMode::Borderless;
            std::array<std::uint32_t, 2> Size{};

            bool operator==(const Placement&) const = default;
        };

        void begin();
        // The display named, or the primary, then the one steps away; null without any.
        const brunner::DisplayInfo* display(const std::string& name, int steps = 0) const;

        std::string monitorLabel() const;
        bool stepMonitor(int steps);
        std::string modeLabel() const;
        bool stepMode(int steps);
        std::string resolutionLabel() const;
        bool stepResolution(int steps);
        std::string frameLimitLabel() const;
        bool stepFrameLimit(int steps);
        std::string brightnessLabel() const;
        bool stepBrightness(int steps);
        void setVerticalSync(bool on);
        std::string hdrLabel() const;
        bool toggleHDR();

        bool apply();
        bool reset();
        void applyPlacement();
        void persistPlacement();

        brunner::Presentation& m_Presentation;
        Settings& m_Settings;
        RenderResolution m_Render;
        std::vector<brunner::DisplayInfo> m_Displays;
        Placement m_Active;
        Placement m_Pending;
        std::uint32_t m_FrameLimit = RefreshRate;
        bool m_VerticalSync = true;
        bool m_HDR = true;
    };
}
