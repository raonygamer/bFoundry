#pragma once

#include <foundry/Export.hpp>

#include <foundry/display/RenderResolution.hpp>

#include <runner/Presentation.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace foundry
{
    class Settings;
}

namespace foundry::ui::options
{
    struct OptionPage;
}

namespace foundry::display
{
    // How bRunner shows the game, as MONITOR sets it: the display the window is on, its
    // mode and resolution, which wait for APPLY, the render scale, UI SCALE, vertical sync, HDR
    // output, the frame rate's limit and the game's brightness, which change at once. HDR
    // lifts the game's highlights toward the display's peak. Read from the settings
    // and applied as it is made, and kept in them. On the title's thread.
    class FOUNDRY_API DisplaySettings
    {
    public:
        // The frame rate limits offered, in their order: RefreshRate and Unlimited last.
        static constexpr std::uint32_t RefreshRate = runner::Presentation::RefreshRateLimit;
        static constexpr std::uint32_t Unlimited = 0;
        static constexpr std::array<std::uint32_t, 11> FrameLimits = { 30, 60, 75, 90, 120, 144, 165, 240, 360, RefreshRate, Unlimited };

        // presenter and store must outlive it.
        DisplaySettings(runner::Presentation& presenter, Settings& store);

        // UI SCALE, as a percent: how large the runtime's scenes draw their canvases' units.
        static constexpr std::int32_t LeastUIPercent = 50;
        static constexpr std::int32_t MostUIPercent = 125;
        static constexpr std::int32_t UIPercentStep = 5;
        static constexpr std::int32_t DefaultUIPercent = 100;

        RenderResolution& Render() noexcept
        {
            return render;
        }

        // UI SCALE, 1 at 100%.
        float GetUIScale() const noexcept
        {
            return static_cast<float>(uiPercent) / 100.f;
        }

        // Calls changed with UI SCALE now, then whenever it changes.
        void SetUIScaleChanged(std::function<void(float)> changed);

        // Adds MONITOR's rows at their orders, its APPLY and DEFAULTS, and takes the
        // displays in again as it opens, its placement as it is.
        void Add(ui::options::OptionPage& monitor);

    private:
        struct Placement
        {
            std::string Display;
            runner::WindowMode Mode = runner::WindowMode::Borderless;
            std::array<std::uint32_t, 2> Size = {};

            bool operator==(const Placement&) const = default;
        };

        void Begin();
        // The display named, or the primary, then the one steps away; null without any.
        const runner::DisplayInfo* Display(const std::string& name, int steps = 0) const;

        std::string GetMonitorLabel() const;
        bool StepMonitor(int steps);
        std::string GetModeLabel() const;
        bool StepMode(int steps);
        std::string GetResolutionLabel() const;
        bool StepResolution(int steps);
        std::string GetFrameLimitLabel() const;
        bool StepFrameLimit(int steps);
        std::string GetBrightnessLabel() const;
        bool StepBrightness(int steps);
        void SetUIPercent(std::int32_t percent);
        void SetVerticalSync(bool on);
        std::string GetHDRLabel() const;
        bool ToggleHDR();

        bool Apply();
        bool Reset();
        void ApplyPlacement();
        void PersistPlacement();

        runner::Presentation& presentation;
        Settings& settings;
        RenderResolution render;
        std::vector<runner::DisplayInfo> displays;
        Placement active;
        Placement pending;
        std::uint32_t frameLimit = RefreshRate;
        bool verticalSync = true;
        bool hdr = true;
        std::int32_t uiPercent = DefaultUIPercent;
        std::function<void(float)> uiScaleChanged;
    };
}
