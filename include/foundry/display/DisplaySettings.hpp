#pragma once

#include <foundry/Export.hpp>

#include <foundry/display/RenderResolution.hpp>

#include <foundry/host/Presentation.hpp>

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

/// Window placement, render scale and adjustments to the game's picture.
namespace foundry::display
{
    /// Applies MONITOR preferences to bRunner and the game. Display, mode and resolution wait for APPLY. Render
    /// and UI scale, colour depth, sync, HDR highlight expansion, frame rate and brightness change immediately.
    ///
    /// @note Access on the title thread. This object must outlive the page's callbacks.
    class FOUNDRY_API DisplaySettings
    {
    public:
        /// Limit that follows the current display's refresh rate.
        static constexpr std::uint32_t RefreshRate = foundry::host::Presentation::RefreshRateLimit;
        static constexpr std::uint32_t Unlimited = 0; ///< Sentinel disabling the explicit frame cap.
        /// Limit that keeps the GPU busy for GPUShare of the time, whatever the scene costs.
        static constexpr std::uint32_t GPUBudget = 2;
        static constexpr std::uint32_t GPUShare = 80; ///< Percent of the GPU's time GPUBudget leaves the title's frames.
        /// Choices in menu order, with refresh rate, the GPU budget and uncapped output last.
        static constexpr std::array<std::uint32_t, 12> FrameLimits = { 30, 60, 75, 90, 120, 144, 165, 240, 360, RefreshRate, GPUBudget, Unlimited };

        /// Loads preferences and applies the window and output settings.
        ///
        /// @param presenter Host presentation service that outlives the page controller.
        /// @param store Runtime settings that outlive this object.
        DisplaySettings(foundry::host::Presentation& presenter, Settings& store);

        /// Smallest canvas scale offered, in percent.
        static constexpr std::int32_t LeastUIPercent = 50;
        static constexpr std::int32_t MostUIPercent = 125;    ///< Largest canvas scale offered, in percent.
        static constexpr std::int32_t UIPercentStep = 5;      ///< Percentage points between adjacent scale choices.
        static constexpr std::int32_t DefaultUIPercent = 100; ///< Scale that preserves the scene's authored units.

        /// Allows the runtime to adjust internal rendering size.
        ///
        /// @return The resolution controller owned by this object.
        RenderResolution& Render() noexcept
        {
            return render;
        }

        /// Converts the UI preference to a canvas multiplier.
        ///
        /// @return One at 100 percent.
        float GetUIScale() const noexcept
        {
            return static_cast<float>(uiPercent) / 100.f;
        }

        /// Replaces the scale observer.
        ///
        /// @param changed Callback invoked immediately and on later scale updates, or empty to disconnect.
        void SetUIScaleChanged(std::function<void(float)> changed);

        /// Installs ordered MONITOR rows, APPLY and DEFAULTS, refreshing placements when opened.
        ///
        /// @param monitor Page that retains callbacks to this object.
        void Add(ui::options::OptionPage& monitor);

        /// Updates the source cap on a change of presentation rate or interpolation state.
        void UpdateFrameLimit();

        /// Applies a temporary GPU time ceiling alongside every MONITOR frame limit.
        /// The selected frame rate and any stricter GPU budget stay in effect.
        ///
        /// @param percent Maximum share of frame time, in percent. Pass zero on detach.
        void SetFrameBudgetCeiling(std::uint32_t percent);

    private:
        /// Window configuration committed as one unit.
        struct Placement
        {
            std::string Display;                                                    ///< Host display name, empty to use the primary.
            foundry::host::WindowMode Mode = foundry::host::WindowMode::Borderless; ///< How the window occupies the display.
            std::array<std::uint32_t, 2> Size = {};                                 ///< Pixel width and height, both zero for the desktop mode.

            /// Compares all three placement choices.
            ///
            /// @return True if applying would leave the requested placement unchanged.
            bool operator==(const Placement&) const = default;
        };

        /// Refreshes displays and discards any unapplied choices.
        void Begin();
        /// Finds the named display, falling back to the primary or first, then cycles by the requested offset.
        ///
        /// @param name Preferred host display name.
        /// @param steps Signed number of choices to move.
        /// @return A pointer valid until the next refresh, or null when there are no displays.
        const foundry::host::DisplayInfo* Display(const std::string& name, int steps = 0) const;

        /// Formats the pending monitor for the narrow preview.
        ///
        /// @return Display number and desktop size, or PRIMARY without display information.
        std::string GetMonitorLabel() const;
        /// Cycles the pending monitor and resets the size to its desktop.
        ///
        /// @param steps Signed number of choices to move.
        /// @return False if there is no different monitor at that offset.
        bool StepMonitor(int steps);
        /// Looks up the selected window mode.
        ///
        /// @return The pending mode's menu spelling.
        std::string GetModeLabel() const;
        /// Cycles the pending window mode.
        ///
        /// @param steps Signed number of choices to move.
        /// @return True once the step is handled.
        bool StepMode(int steps);
        /// Resolves a desktop-size selection for display.
        ///
        /// @return The pending width and height in pixels.
        std::string GetResolutionLabel() const;
        /// Cycles the pending output size through the selected monitor's modes.
        ///
        /// @param steps Signed number of choices to move.
        /// @return False without a monitor or modes.
        bool StepResolution(int steps);
        /// Formats the active frame cap.
        ///
        /// @return Frames per second or the refresh-rate or unlimited label.
        std::string GetFrameLimitLabel() const;
        /// Cycles from the nearest offered cap and applies the result immediately.
        ///
        /// @param steps Signed number of choices to move.
        /// @return True after storing the requested limit.
        bool StepFrameLimit(int steps);
        /// Hands the kept frame limit to the presentation, as a rate or as a share of the GPU's time.
        void ApplyFrameLimit();
        /// Formats the game's profile value.
        ///
        /// @return A percentage, or a dash before options are available.
        std::string GetBrightnessLabel() const;
        /// Changes profile brightness in fixed increments.
        ///
        /// @param steps Signed number of choices to move.
        /// @return False before game options exist.
        bool StepBrightness(int steps);
        /// Clamps and stores the UI scale and notifies the observer.
        ///
        /// @param percent Requested percentage of authored size.
        void SetUIPercent(std::int32_t percent);
        /// Applies and records synchronization with display refresh.
        ///
        /// @param on Whether to wait for vertical blank.
        void SetVerticalSync(bool on);
        /// Requests a title colour format and saves the choice for the next launch.
        ///
        /// @param enabled Prefer 16 bits per colour channel on capable devices.
        void SetDeepColor(bool enabled);
        /// Describes both HDR support and the user's preference.
        ///
        /// @return Localization key for unsupported, on or off.
        std::string GetHDRLabel() const;
        /// Switches HDR highlight expansion and records the choice.
        ///
        /// @return False if HDR output is unavailable.
        bool ToggleHDR();

        /// Commits the pending placement and records it.
        ///
        /// @return False if no placement choice changed.
        bool Apply();
        /// Restores and applies the defaults, including game brightness.
        ///
        /// @return True after issuing the reset.
        bool Reset();
        /// Requests the active placement on the best available monitor.
        void ApplyPlacement();
        /// Records the active monitor, mode and size for the next settings save.
        void PersistPlacement();

        foundry::host::Presentation& presentation;        ///< Host service receiving live output changes.
        Settings& settings;                               ///< Runtime document receiving menu edits.
        RenderResolution render;                          ///< Internal drawing resolution, independent of window placement.
        std::vector<foundry::host::DisplayInfo> displays; ///< Snapshot taken when the page opened.
        Placement active;                                 ///< Last committed placement.
        Placement pending;                                ///< Choices awaiting APPLY.
        std::uint32_t sourceLimit = Unlimited;            ///< Last source rate sent to the runner.
        std::uint32_t frameLimit = RefreshRate;           ///< Active frame cap or the refresh, GPU budget or unlimited value.
        bool verticalSync = true;                         ///< Requested synchronization with the display.
        std::uint8_t budgetCeiling = 0;                   ///< Runtime-only constraint, independent of the saved frame limit.
        bool deepColor = true;                            ///< Preferred title colour precision, independent of HDR output.
        bool hdr = true;                                  ///< Preference retained even on displays without HDR.
        std::int32_t uiPercent = DefaultUIPercent;        ///< Canvas scale stored in percentage points.
        std::function<void(float)> uiScaleChanged;        ///< Optional observer receiving the normalized scale.
    };
}
