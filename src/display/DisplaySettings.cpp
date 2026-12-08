#include <foundry/display/DisplaySettings.hpp>

#include <foundry/display/GameBrightness.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>

#include <algorithm>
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
        constexpr std::string_view Section = "display";

        // By runner::WindowMode's order: as the settings keep them, and as MONITOR shows them.
        constexpr std::array<std::string_view, 3> ModeKeys = { "fullscreen", "borderless", "windowed" };
        constexpr std::array<std::string_view, 3> ModeNames = { "FULLSCREEN", "BORDERLESS", "WINDOWED" };

        int cycle(int index, int steps, int count)
        {
            return ((index + steps) % count + count) % count;
        }
    }

    DisplaySettings::DisplaySettings(runner::Presentation& presentation, Settings& settings) :
        m_Presentation(presentation),
        m_Settings(settings),
        m_Render(presentation)
    {
        m_Active.Display = m_Settings.text(Section, "monitor", "");
        const std::string mode = m_Settings.text(Section, "display_mode", ModeKeys[static_cast<std::size_t>(runner::WindowMode::Borderless)]);
        if (const auto known = std::ranges::find(ModeKeys, mode); known != ModeKeys.end())
        {
            m_Active.Mode = static_cast<runner::WindowMode>(known - ModeKeys.begin());
        }
        constexpr std::int64_t Most = std::numeric_limits<std::uint32_t>::max();
        const auto width = static_cast<std::uint32_t>(m_Settings.integer(Section, "width", 0, 0, Most));
        const auto height = static_cast<std::uint32_t>(m_Settings.integer(Section, "height", 0, 0, Most));
        if (width != 0 && height != 0)
        {
            m_Active.Size = { width, height };
        }
        m_Render.setPercent(static_cast<std::int32_t>(m_Settings.integer(Section, "render_percent", RenderResolution::DefaultPercent, RenderResolution::LeastPercent, RenderResolution::MostPercent)));
        m_UIPercent = static_cast<std::int32_t>(m_Settings.integer(Section, "ui_percent", DefaultUIPercent, LeastUIPercent, MostUIPercent));
        m_FrameLimit = static_cast<std::uint32_t>(m_Settings.integer(Section, "fps_cap", RefreshRate, 0, std::numeric_limits<std::int32_t>::max()));
        m_VerticalSync = m_Settings.flag(Section, "vsync", true);
        m_HDR = m_Settings.flag(Section, "hdr_output", true);
        m_Presentation.setFrameLimit(m_FrameLimit);
        m_Presentation.setVerticalSync(m_VerticalSync);
        m_Presentation.setHDROutput(m_HDR, runner::HDRGrading::ExpandHighlights);
        begin();
        applyPlacement();
    }

    void DisplaySettings::add(ui::options::OptionPage& monitor)
    {
        using ui::options::OptionCommand;
        using ui::options::OptionRow;
        monitor.Opened = [this]
        {
            begin();
        };
        monitor.add(OptionRow::custom("foundry-display/monitor", [this]
        {
            return monitorLabel();
        }, [this](int steps)
        {
            return stepMonitor(steps);
        }, []
        {
            return false;
        }),
                    1);
        monitor.add(OptionRow::custom("foundry-display/display_mode", [this]
        {
            return modeLabel();
        }, [this](int steps)
        {
            return stepMode(steps);
        }, []
        {
            return false;
        }),
                    2);
        monitor.add(OptionRow::custom("foundry-display/resolution", [this]
        {
            return resolutionLabel();
        }, [this](int steps)
        {
            return stepResolution(steps);
        }, []
        {
            return false;
        }),
                    3);
        monitor.add(OptionRow::custom("foundry-display/render_resolution", [this]
        {
            return m_Render.label();
        }, [this](int steps)
        {
            m_Render.step(steps);
            m_Settings.setInteger(Section, "render_percent", m_Render.percent());
            return true;
        }, []
        {
            return false;
        }),
                    4);
        monitor.add(OptionRow::range("foundry-display/ui_scale", LeastUIPercent, MostUIPercent, UIPercentStep, "%", [this]
        {
            return m_UIPercent;
        }, [this](std::int32_t percent)
        {
            setUIPercent(percent);
        }),
                    5);
        monitor.add(OptionRow::toggle("foundry-display/vertical_sync", [this]
        {
            return m_VerticalSync;
        }, [this](bool on)
        {
            setVerticalSync(on);
        }),
                    11);
        monitor.add(OptionRow::custom("foundry-display/hdr_output", [this]
        {
            return hdrLabel();
        }, [this](int)
        {
            return toggleHDR();
        }, [this]
        {
            return toggleHDR();
        }),
                    12);
        monitor.add(OptionRow::custom("foundry-display/max_frame_rate", [this]
        {
            return frameLimitLabel();
        }, [this](int steps)
        {
            return stepFrameLimit(steps);
        }, []
        {
            return false;
        }),
                    13);
        monitor.add(OptionRow::custom("foundry-display/brightness", [this]
        {
            return brightnessLabel();
        }, [this](int steps)
        {
            return stepBrightness(steps);
        }, []
        {
            return false;
        }),
                    14);
        monitor.Actions[static_cast<std::size_t>(OptionCommand::Apply)] = { "foundry-display/apply", [this]
        {
            return m_Pending != m_Active;
        }, [this]
        {
            return apply();
        } };
        monitor.Actions[static_cast<std::size_t>(OptionCommand::Defaults)] = { "foundry-display/defaults", {}, [this]
        {
            return reset();
        } };
    }

    void DisplaySettings::begin()
    {
        m_Displays = m_Presentation.displays();
        m_Pending = m_Active;
    }

    const runner::DisplayInfo* DisplaySettings::display(const std::string& name, int steps) const
    {
        if (m_Displays.empty())
        {
            return nullptr;
        }
        auto found = std::ranges::find(m_Displays, name, &runner::DisplayInfo::Name);
        if (found == m_Displays.end())
        {
            found = std::ranges::find(m_Displays, true, &runner::DisplayInfo::Primary);
        }
        const int index = found == m_Displays.end() ? 0 : static_cast<int>(found - m_Displays.begin());
        return &m_Displays[static_cast<std::size_t>(cycle(index, steps, static_cast<int>(m_Displays.size())))];
    }

    std::string DisplaySettings::monitorLabel() const
    {
        const runner::DisplayInfo* const shown = display(m_Pending.Display);
        if (!shown)
        {
            return "PRIMARY";
        }
        // Short enough to read beside the label in the preview's narrowed window.
        return std::format("{}: {}x{}", shown->Number, shown->Desktop[0], shown->Desktop[1]);
    }

    bool DisplaySettings::stepMonitor(int steps)
    {
        const runner::DisplayInfo* const shown = display(m_Pending.Display);
        const runner::DisplayInfo* const next = display(m_Pending.Display, steps);
        if (!next || next == shown)
        {
            return false;
        }
        m_Pending.Display = next->Name;
        m_Pending.Size = {};
        return true;
    }

    std::string DisplaySettings::modeLabel() const
    {
        return std::string(ModeNames[static_cast<std::size_t>(m_Pending.Mode)]);
    }

    bool DisplaySettings::stepMode(int steps)
    {
        m_Pending.Mode = static_cast<runner::WindowMode>(cycle(static_cast<int>(m_Pending.Mode), steps, static_cast<int>(ModeKeys.size())));
        return true;
    }

    std::string DisplaySettings::resolutionLabel() const
    {
        const runner::DisplayInfo* const shown = display(m_Pending.Display);
        const std::array<std::uint32_t, 2> size = m_Pending.Size[0] == 0 && shown ? shown->Desktop : m_Pending.Size;
        return std::format("{}x{}", size[0], size[1]);
    }

    bool DisplaySettings::stepResolution(int steps)
    {
        const runner::DisplayInfo* const shown = display(m_Pending.Display);
        if (!shown || shown->Modes.empty())
        {
            return false;
        }
        const std::array<std::uint32_t, 2> size = m_Pending.Size[0] == 0 ? shown->Desktop : m_Pending.Size;
        const auto found = std::ranges::find(shown->Modes, size);
        const int index = found == shown->Modes.end() ? 0 : static_cast<int>(found - shown->Modes.begin());
        const std::array<std::uint32_t, 2> next = shown->Modes[static_cast<std::size_t>(cycle(index, steps, static_cast<int>(shown->Modes.size())))];
        m_Pending.Size = next == shown->Desktop ? std::array<std::uint32_t, 2>{} : next;
        return true;
    }

    std::string DisplaySettings::frameLimitLabel() const
    {
        if (m_FrameLimit > RefreshRate)
        {
            return std::to_string(m_FrameLimit);
        }
        return m_FrameLimit == RefreshRate ? "REFRESH RATE" : "UNLIMITED";
    }

    bool DisplaySettings::stepFrameLimit(int steps)
    {
        // From the offered limit nearest the one kept, which the settings may set to any.
        const auto nearest = std::ranges::min_element(FrameLimits, {}, [this](std::uint32_t limit)
        {
            return std::llabs(static_cast<long long>(limit) - static_cast<long long>(m_FrameLimit));
        });
        m_FrameLimit = FrameLimits[static_cast<std::size_t>(cycle(static_cast<int>(nearest - FrameLimits.begin()), steps, static_cast<int>(FrameLimits.size())))];
        m_Presentation.setFrameLimit(m_FrameLimit);
        m_Settings.setInteger(Section, "fps_cap", m_FrameLimit);
        return true;
    }

    void DisplaySettings::setUIScaleChanged(std::function<void(float)> changed)
    {
        m_UIScaleChanged = std::move(changed);
        if (m_UIScaleChanged)
        {
            m_UIScaleChanged(uiScale());
        }
    }

    void DisplaySettings::setUIPercent(std::int32_t percent)
    {
        m_UIPercent = std::clamp(percent, LeastUIPercent, MostUIPercent);
        m_Settings.setInteger(Section, "ui_percent", m_UIPercent);
        if (m_UIScaleChanged)
        {
            m_UIScaleChanged(uiScale());
        }
    }

    std::string DisplaySettings::brightnessLabel() const
    {
        const std::int32_t level = brightness::percent();
        return level < 0 ? "-" : std::format("{}%", level);
    }

    bool DisplaySettings::stepBrightness(int steps)
    {
        // The game's own setting, kept with its profile.
        const std::int32_t level = brightness::percent();
        if (level < 0)
        {
            return false;
        }
        brightness::setPercent(level + steps * brightness::Step);
        return true;
    }

    std::string DisplaySettings::hdrLabel() const
    {
        if (!m_Presentation.hdrAvailable())
        {
            return "foundry-i18n/not_supported";
        }
        return m_HDR ? "foundry-i18n/on" : "foundry-i18n/off";
    }

    bool DisplaySettings::toggleHDR()
    {
        if (!m_Presentation.hdrAvailable())
        {
            return false;
        }
        m_HDR = !m_HDR;
        m_Presentation.setHDROutput(m_HDR, runner::HDRGrading::ExpandHighlights);
        m_Settings.setFlag(Section, "hdr_output", m_HDR);
        return true;
    }

    void DisplaySettings::setVerticalSync(bool on)
    {
        m_VerticalSync = on;
        m_Presentation.setVerticalSync(on);
        m_Settings.setFlag(Section, "vsync", on);
    }

    bool DisplaySettings::apply()
    {
        if (m_Pending == m_Active)
        {
            return false;
        }
        m_Active = m_Pending;
        applyPlacement();
        persistPlacement();
        return true;
    }

    bool DisplaySettings::reset()
    {
        m_Active = m_Pending = {};
        m_Render.setPercent(RenderResolution::DefaultPercent);
        m_Settings.setInteger(Section, "render_percent", m_Render.percent());
        m_FrameLimit = RefreshRate;
        m_Presentation.setFrameLimit(m_FrameLimit);
        m_Settings.setInteger(Section, "fps_cap", m_FrameLimit);
        setVerticalSync(true);
        m_HDR = true;
        m_Presentation.setHDROutput(m_HDR, runner::HDRGrading::ExpandHighlights);
        m_Settings.setFlag(Section, "hdr_output", m_HDR);
        brightness::setPercent(brightness::Default);
        setUIPercent(DefaultUIPercent);
        applyPlacement();
        persistPlacement();
        return true;
    }

    void DisplaySettings::applyPlacement()
    {
        const runner::DisplayInfo* const shown = display(m_Active.Display);
        m_Presentation.placeWindow({ shown ? shown->Name : std::string(), m_Active.Mode, m_Active.Size });
    }

    void DisplaySettings::persistPlacement()
    {
        m_Settings.setInteger(Section, "width", m_Active.Size[0]);
        m_Settings.setInteger(Section, "height", m_Active.Size[1]);
        m_Settings.setText(Section, "monitor", m_Active.Display);
        m_Settings.setText(Section, "display_mode", ModeKeys[static_cast<std::size_t>(m_Active.Mode)]);
    }
}
