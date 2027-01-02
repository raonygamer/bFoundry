#include <foundry/display/DisplaySettings.hpp>

#include <foundry/Runner.hpp>
#include <foundry/display/GameBrightness.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/nv2a/GPU.hpp>
#include <foundry/host/platform/Window.hpp>
#include <foundry/host/render/FrameSurface.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/interface/FrameCounter.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <limits>
#include <string_view>
#include <utility>

namespace foundry::display
{
    namespace
    {
        constexpr std::string_view Section = "display"; ///< Settings object shared by presentation preferences.

        /// @param limit Requested display limit or a special MONITOR choice.
        /// @param generating Whether the presenter produced an extra image per source frame.
        /// @param refresh Current display refresh in Hz, zero if unavailable.
        /// @return Source frames per second. Keep unlimited and GPU time budgets independent of generation.
        constexpr std::uint32_t SourceRate(std::uint32_t limit, bool generating, std::uint32_t refresh) noexcept
        {
            if (limit == DisplaySettings::GPUBudget)
                return DisplaySettings::Unlimited;
            if (!generating || !limit)
                return limit;
            const auto output = limit == DisplaySettings::RefreshRate ? refresh : limit;
            // One is a sentinel in bRunner. Never turn a low or unknown cap into that sentinel.
            return output >= 4 ? output / 2 : limit;
        }

        static_assert(SourceRate(30, true, 120) == 15 && SourceRate(30, false, 120) == 30);
        static_assert(SourceRate(DisplaySettings::RefreshRate, true, 144) == 72 && SourceRate(DisplaySettings::RefreshRate, false, 144) == DisplaySettings::RefreshRate);
        static_assert(SourceRate(75, true, 120) == 37 && SourceRate(0, true, 120) == 0 && SourceRate(DisplaySettings::GPUBudget, true, 120) == 0);

        /// @param limit Active MONITOR selection.
        /// @param ceiling Temporary GPU time limit in percent, or zero for none.
        /// @return The stricter of the selected and temporary GPU time budgets.
        constexpr std::uint32_t FrameBudget(std::uint32_t limit, std::uint32_t ceiling) noexcept
        {
            if (limit != DisplaySettings::GPUBudget)
                return ceiling;
            return ceiling ? std::min(DisplaySettings::GPUShare, ceiling) : DisplaySettings::GPUShare;
        }

        static_assert(FrameBudget(DisplaySettings::Unlimited, 95) == 95 && FrameBudget(DisplaySettings::RefreshRate, 95) == 95);
        static_assert(FrameBudget(60, 95) == 95 && FrameBudget(60, 0) == 0 && FrameBudget(DisplaySettings::Unlimited, 0) == 0);
        static_assert(FrameBudget(DisplaySettings::GPUBudget, 95) == DisplaySettings::GPUShare && FrameBudget(DisplaySettings::GPUBudget, 70) == 70);
        static_assert(FrameBudget(DisplaySettings::GPUBudget, 0) == DisplaySettings::GPUShare);

        /// @return Whether the active renderer can store 16-bit colour attachments.
        bool SupportsDeepColor() noexcept
        {
            const auto& host = GetHost();
            return host.Renderer && host.Renderer->GetCapabilities().TitleColor == foundry::host::render::Format::RGBA16;
        }

        /// @param enabled Requested precision for subsequent pictures.
        void ApplyDeepColor(bool enabled) noexcept
        {
            const auto& host = GetHost();
            if (auto* surface = host.Direct3D ? host.Direct3D->GetFrameSurface() : nullptr)
                surface->SetDeepColor(enabled);
            else if (host.GPU)
                host.GPU->SetDeepColor(enabled);
        }

        /// Persisted strings in foundry::host::WindowMode order.
        constexpr std::array<std::string_view, 3> ModeKeys = { "fullscreen", "borderless", "windowed" };
        /// MONITOR labels in foundry::host::WindowMode order.
        constexpr std::array<std::string_view, 3> ModeNames = { "FULLSCREEN", "BORDERLESS", "WINDOWED" };

        /// Wraps a signed step in a circular menu.
        ///
        /// @param index Current selection.
        /// @param steps Signed number of positions.
        /// @param count Positive number of choices.
        /// @return Zero-based selection after the step.
        int Cycle(int index, int steps, int count)
        {
            return ((index + steps) % count + count) % count;
        }
    }

    DisplaySettings::DisplaySettings(foundry::host::Presentation& presenter, Settings& store) :
        presentation(presenter),
        settings(store),
        render(presenter)
    {
        active.Display = settings.Text(Section, "monitor", "");
        const std::string mode = settings.Text(Section, "display_mode", ModeKeys[static_cast<std::size_t>(foundry::host::WindowMode::Borderless)]);
        if (const auto known = std::ranges::find(ModeKeys, mode); known != ModeKeys.end())
        {
            active.Mode = static_cast<foundry::host::WindowMode>(known - ModeKeys.begin());
        }
        constexpr std::int64_t Most = std::numeric_limits<std::uint32_t>::max();
        const auto width = static_cast<std::uint32_t>(settings.Integer(Section, "width", 0, 0, Most));
        const auto height = static_cast<std::uint32_t>(settings.Integer(Section, "height", 0, 0, Most));
        if (width != 0 && height != 0)
        {
            active.Size = { width, height };
        }
        render.SetPercent(static_cast<std::int32_t>(settings.Integer(Section, "render_percent", RenderResolution::DefaultPercent, RenderResolution::LeastPercent, RenderResolution::MostPercent)));
        uiPercent = static_cast<std::int32_t>(settings.Integer(Section, "ui_percent", DefaultUIPercent, LeastUIPercent, MostUIPercent));
        frameLimit = static_cast<std::uint32_t>(settings.Integer(Section, "fps_cap", RefreshRate, 0, std::numeric_limits<std::int32_t>::max()));
        verticalSync = settings.Flag(Section, "vsync", true);
        deepColor = settings.Integer(Section, "color_depth", 16, 8, 16) != 8;
        ApplyDeepColor(deepColor);
        hdr = settings.Flag(Section, "hdr_output", true);
        ApplyFrameLimit();
        presentation.SetVerticalSync(verticalSync);
        presentation.SetHDROutput(hdr, foundry::host::HDRGrading::ExpandHighlights);
        Begin();
        ApplyPlacement();
    }

    void DisplaySettings::Add(ui::options::OptionPage& monitor)
    {
        using ui::options::OptionCommand;
        using ui::options::OptionRow;
        monitor.Opened = [this]
        {
            Begin();
        };
        monitor.Add(OptionRow::Custom("foundry-display/monitor", [this]
        {
            return GetMonitorLabel();
        }, [this](int steps)
        {
            return StepMonitor(steps);
        }, []
        {
            return false;
        }),
                    1);
        monitor.Add(OptionRow::Custom("foundry-display/display_mode", [this]
        {
            return GetModeLabel();
        }, [this](int steps)
        {
            return StepMode(steps);
        }, []
        {
            return false;
        }),
                    2);
        monitor.Add(OptionRow::Custom("foundry-display/resolution", [this]
        {
            return GetResolutionLabel();
        }, [this](int steps)
        {
            return StepResolution(steps);
        }, []
        {
            return false;
        }),
                    3);
        monitor.Add(OptionRow::Custom("foundry-display/render_resolution", [this]
        {
            return render.GetLabel();
        }, [this](int steps)
        {
            render.Step(steps);
            settings.SetInteger(Section, "render_percent", render.GetPercent());
            return true;
        }, []
        {
            return false;
        }),
                    4);
        monitor.Add(OptionRow::Range("foundry-display/ui_scale", LeastUIPercent, MostUIPercent, UIPercentStep, "%", [this]
        {
            return uiPercent;
        }, [this](std::int32_t percent)
        {
            SetUIPercent(percent);
        }),
                    7);
        auto depth = OptionRow::Choice("foundry-display/color_depth", { "8 BIT", "16 BIT" }, [this]
        {
            return deepColor && SupportsDeepColor() ? 1 : 0;
        }, [this](std::int32_t index)
        {
            SetDeepColor(index == 1);
        });
        depth.SetAvailable([]
        {
            return SupportsDeepColor();
        });
        monitor.Add(std::move(depth), 10);
        monitor.Add(OptionRow::Toggle("foundry-display/vertical_sync", [this]
        {
            return verticalSync;
        }, [this](bool on)
        {
            SetVerticalSync(on);
        }),
                    11);
        monitor.Add(OptionRow::Custom("foundry-display/hdr_output", [this]
        {
            return GetHDRLabel();
        }, [this](int)
        {
            return ToggleHDR();
        }, [this]
        {
            return ToggleHDR();
        }),
                    12);
        monitor.Add(OptionRow::Custom("foundry-display/max_frame_rate", [this]
        {
            return GetFrameLimitLabel();
        }, [this](int steps)
        {
            return StepFrameLimit(steps);
        }, []
        {
            return false;
        }),
                    13);
        monitor.Add(OptionRow::Custom("foundry-display/brightness", [this]
        {
            return GetBrightnessLabel();
        }, [this](int steps)
        {
            return StepBrightness(steps);
        }, []
        {
            return false;
        }),
                    14);
        monitor.Actions[static_cast<std::size_t>(OptionCommand::Apply)] = { "foundry-display/apply", [this]
        {
            return pending != active;
        }, [this]
        {
            return Apply();
        } };
        monitor.Actions[static_cast<std::size_t>(OptionCommand::Defaults)] = { "foundry-display/defaults", {}, [this]
        {
            return Reset();
        } };
    }

    void DisplaySettings::Begin()
    {
        displays = presentation.GetDisplays();
        pending = active;
    }

    const foundry::host::DisplayInfo* DisplaySettings::Display(const std::string& name, int steps) const
    {
        if (displays.empty())
        {
            return nullptr;
        }
        auto found = std::ranges::find(displays, name, &foundry::host::DisplayInfo::Name);
        if (found == displays.end())
        {
            found = std::ranges::find(displays, true, &foundry::host::DisplayInfo::Primary);
        }
        const int index = found == displays.end() ? 0 : static_cast<int>(found - displays.begin());
        return &displays[static_cast<std::size_t>(Cycle(index, steps, static_cast<int>(displays.size())))];
    }

    std::string DisplaySettings::GetMonitorLabel() const
    {
        const foundry::host::DisplayInfo* const shown = Display(pending.Display);
        if (!shown)
        {
            return "PRIMARY";
        }
        // Short enough to read beside the label in the preview's narrowed window.
        return std::format("{}: {}x{}", shown->Number, shown->Desktop[0], shown->Desktop[1]);
    }

    bool DisplaySettings::StepMonitor(int steps)
    {
        const foundry::host::DisplayInfo* const shown = Display(pending.Display);
        const foundry::host::DisplayInfo* const next = Display(pending.Display, steps);
        if (!next || next == shown)
        {
            return false;
        }
        pending.Display = next->Name;
        pending.Size = {};
        return true;
    }

    std::string DisplaySettings::GetModeLabel() const
    {
        return std::string(ModeNames[static_cast<std::size_t>(pending.Mode)]);
    }

    bool DisplaySettings::StepMode(int steps)
    {
        pending.Mode = static_cast<foundry::host::WindowMode>(Cycle(static_cast<int>(pending.Mode), steps, static_cast<int>(ModeKeys.size())));
        return true;
    }

    std::string DisplaySettings::GetResolutionLabel() const
    {
        const foundry::host::DisplayInfo* const shown = Display(pending.Display);
        const std::array<std::uint32_t, 2> size = pending.Size[0] == 0 && shown ? shown->Desktop : pending.Size;
        return std::format("{}x{}", size[0], size[1]);
    }

    bool DisplaySettings::StepResolution(int steps)
    {
        const foundry::host::DisplayInfo* const shown = Display(pending.Display);
        if (!shown || shown->Modes.empty())
        {
            return false;
        }
        const std::array<std::uint32_t, 2> size = pending.Size[0] == 0 ? shown->Desktop : pending.Size;
        const auto found = std::ranges::find(shown->Modes, size);
        const int index = found == shown->Modes.end() ? 0 : static_cast<int>(found - shown->Modes.begin());
        const std::array<std::uint32_t, 2> next = shown->Modes[static_cast<std::size_t>(Cycle(index, steps, static_cast<int>(shown->Modes.size())))];
        pending.Size = next == shown->Desktop ? std::array<std::uint32_t, 2>{} : next;
        return true;
    }

    std::string DisplaySettings::GetFrameLimitLabel() const
    {
        if (frameLimit == GPUBudget)
        {
            return std::format("GPU {}%", GPUShare);
        }
        if (frameLimit > RefreshRate)
        {
            return std::to_string(frameLimit);
        }
        return frameLimit == RefreshRate ? "REFRESH RATE" : "UNLIMITED";
    }

    void DisplaySettings::SetFrameBudgetCeiling(std::uint32_t percent)
    {
        budgetCeiling = static_cast<std::uint8_t>(std::min(percent, 100u));
        presentation.SetFrameBudget(FrameBudget(frameLimit, budgetCeiling));
    }

    void DisplaySettings::ApplyFrameLimit()
    {
        presentation.SetFrameBudget(FrameBudget(frameLimit, budgetCeiling));
        sourceLimit = std::numeric_limits<std::uint32_t>::max();
        UpdateFrameLimit();
    }

    void DisplaySettings::UpdateFrameLimit()
    {
        const bool generating = interface::FrameCounter::IsGenerating();
        std::uint32_t refresh = 0;
        if (generating && frameLimit == RefreshRate)
        {
            if (const auto* window = GetHost().Window)
                refresh = static_cast<std::uint32_t>(std::lround(window->GetRefreshRate()));
        }
        const auto limit = SourceRate(frameLimit, generating, refresh);
        if (limit != sourceLimit)
        {
            sourceLimit = limit;
            presentation.SetFrameLimit(limit);
        }
    }

    bool DisplaySettings::StepFrameLimit(int steps)
    {
        // From the offered limit nearest the one kept, which the settings may set to any.
        const auto nearest = std::ranges::min_element(FrameLimits, {}, [this](std::uint32_t limit)
        {
            return std::llabs(static_cast<long long>(limit) - static_cast<long long>(frameLimit));
        });
        frameLimit = FrameLimits[static_cast<std::size_t>(Cycle(static_cast<int>(nearest - FrameLimits.begin()), steps, static_cast<int>(FrameLimits.size())))];
        ApplyFrameLimit();
        settings.SetInteger(Section, "fps_cap", frameLimit);
        return true;
    }

    void DisplaySettings::SetUIScaleChanged(std::function<void(float)> changed)
    {
        uiScaleChanged = std::move(changed);
        if (uiScaleChanged)
        {
            uiScaleChanged(GetUIScale());
        }
    }

    void DisplaySettings::SetUIPercent(std::int32_t percent)
    {
        uiPercent = std::clamp(percent, LeastUIPercent, MostUIPercent);
        settings.SetInteger(Section, "ui_percent", uiPercent);
        if (uiScaleChanged)
        {
            uiScaleChanged(GetUIScale());
        }
    }

    std::string DisplaySettings::GetBrightnessLabel() const
    {
        const std::int32_t level = brightness::GetPercent();
        return level < 0 ? "-" : std::format("{}%", level);
    }

    bool DisplaySettings::StepBrightness(int steps)
    {
        // The game's own setting, kept with its profile.
        const std::int32_t level = brightness::GetPercent();
        if (level < 0)
        {
            return false;
        }
        brightness::SetPercent(level + steps * brightness::Step);
        return true;
    }

    void DisplaySettings::SetDeepColor(bool enabled)
    {
        deepColor = enabled;
        ApplyDeepColor(enabled);
        settings.SetInteger(Section, "color_depth", enabled ? 16 : 8);
    }

    std::string DisplaySettings::GetHDRLabel() const
    {
        if (!presentation.IsHDRAvailable())
        {
            return "foundry-i18n/not_supported";
        }
        return hdr ? "foundry-i18n/on" : "foundry-i18n/off";
    }

    bool DisplaySettings::ToggleHDR()
    {
        if (!presentation.IsHDRAvailable())
        {
            return false;
        }
        hdr = !hdr;
        presentation.SetHDROutput(hdr, foundry::host::HDRGrading::ExpandHighlights);
        settings.SetFlag(Section, "hdr_output", hdr);
        return true;
    }

    void DisplaySettings::SetVerticalSync(bool on)
    {
        verticalSync = on;
        presentation.SetVerticalSync(on);
        settings.SetFlag(Section, "vsync", on);
    }

    bool DisplaySettings::Apply()
    {
        if (pending == active)
        {
            return false;
        }
        active = pending;
        ApplyPlacement();
        PersistPlacement();
        return true;
    }

    bool DisplaySettings::Reset()
    {
        active = pending = {};
        render.SetPercent(RenderResolution::DefaultPercent);
        settings.SetInteger(Section, "render_percent", render.GetPercent());
        frameLimit = RefreshRate;
        ApplyFrameLimit();
        settings.SetInteger(Section, "fps_cap", frameLimit);
        SetVerticalSync(true);
        SetDeepColor(true);
        hdr = true;
        presentation.SetHDROutput(hdr, foundry::host::HDRGrading::ExpandHighlights);
        settings.SetFlag(Section, "hdr_output", hdr);
        brightness::SetPercent(brightness::Default);
        SetUIPercent(DefaultUIPercent);
        ApplyPlacement();
        PersistPlacement();
        return true;
    }

    void DisplaySettings::ApplyPlacement()
    {
        const foundry::host::DisplayInfo* const shown = Display(active.Display);
        presentation.PlaceWindow({ shown ? shown->Name : std::string(), active.Mode, active.Size });
    }

    void DisplaySettings::PersistPlacement()
    {
        settings.SetInteger(Section, "width", active.Size[0]);
        settings.SetInteger(Section, "height", active.Size[1]);
        settings.SetText(Section, "monitor", active.Display);
        settings.SetText(Section, "display_mode", ModeKeys[static_cast<std::size_t>(active.Mode)]);
    }
}
