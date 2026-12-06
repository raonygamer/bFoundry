#include <blackout/ui/options/ModSettingsPage.hpp>

#include <blackout/Mod.hpp>
#include <blackout/Runtime.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>

#include <algorithm>
#include <utility>

namespace blackout::ui::options
{
    ModSetting ModSetting::toggle(std::string key, std::string label, bool on)
    {
        return { std::move(key), std::move(label), ModSettingKind::Toggle, on ? 1 : 0, 0, 1, 1, {}, {} };
    }

    ModSetting ModSetting::range(std::string key, std::string label, std::int32_t value, std::int32_t minimum, std::int32_t maximum, std::int32_t step, std::string suffix)
    {
        return { std::move(key), std::move(label), ModSettingKind::Range, value, minimum, std::max(minimum, maximum), std::max(step, 1), {}, std::move(suffix) };
    }

    ModSetting ModSetting::choice(std::string key, std::string label, std::vector<std::string> names, std::int32_t chosen)
    {
        const auto last = std::max<std::int32_t>(static_cast<std::int32_t>(names.size()) - 1, 0);
        return { std::move(key), std::move(label), ModSettingKind::Choice, chosen, 0, last, 1, std::move(names), {} };
    }

    ModSetting ModSetting::action(std::string key, std::string label)
    {
        return { std::move(key), std::move(label), ModSettingKind::Action, 0, 0, 0, 1, {}, {} };
    }

    ModSetting ModSetting::status(std::string key, std::string label)
    {
        return { std::move(key), std::move(label), ModSettingKind::Status, 0, 0, 0, 1, {}, {} };
    }

    ModSetting ModSetting::tab(std::string key, std::string label)
    {
        return { std::move(key), std::move(label), ModSettingKind::Tab, 0, 0, 0, 1, {}, {} };
    }

    std::int32_t ModSetting::nearest(std::int32_t value) const noexcept
    {
        const std::int32_t bounded = std::clamp(value, Minimum, Maximum);
        return Minimum + (bounded - Minimum) / Step * Step;
    }

    std::int32_t ModSetting::stepped(std::int32_t value, int direction) const noexcept
    {
        const std::int32_t positions = (Maximum - Minimum) / Step + 1;
        const std::int32_t position = (nearest(value) - Minimum) / Step;
        return Minimum + ((position + direction % positions + positions) % positions) * Step;
    }

    ModSettingsPage::ModSettingsPage(const ModContext& context, std::string title, std::vector<ModSetting> settings, Listener changed, ModSettingHooks hooks) :
        m_Settings(std::move(settings)),
        m_Changed(std::move(changed)),
        m_Hooks(std::move(hooks)),
        m_File(context.DataDirectory / "settings.json"),
        m_Section(context.ID),
        m_Values(std::make_unique<std::atomic<std::int32_t>[]>(m_Settings.size()))
    {
        for (std::size_t index = 0; index < m_Settings.size(); ++index)
        {
            const ModSetting& setting = m_Settings[index];
            std::int32_t value = setting.Default;
            if (setting.Kind == ModSettingKind::Toggle)
            {
                value = m_File.flag(m_Section, setting.Key, setting.Default != 0) ? 1 : 0;
            }
            else if (setting.kept())
            {
                value = setting.nearest(static_cast<std::int32_t>(m_File.integer(m_Section, setting.Key, setting.Default, setting.Minimum, setting.Maximum)));
            }
            m_Values[index].store(value, std::memory_order_relaxed);
        }
        const std::shared_ptr<OptionPage> page = runtime().options().modTab(context.ID, context.ID, std::move(title));
        const auto tab = std::ranges::find(m_Settings, ModSettingKind::Tab, &ModSetting::Kind);
        addRows(*page, 0, static_cast<std::size_t>(tab - m_Settings.begin()));
        // Each tab's rows on a page of their own, linked where the tab stands.
        for (std::size_t index = static_cast<std::size_t>(tab - m_Settings.begin()); index < m_Settings.size();)
        {
            const auto next = std::find_if(m_Settings.begin() + static_cast<std::ptrdiff_t>(index) + 1, m_Settings.end(), [](const ModSetting& setting)
            {
                return setting.Kind == ModSettingKind::Tab;
            });
            const auto end = static_cast<std::size_t>(next - m_Settings.begin());
            if (end > index + 1)
            {
                auto child = std::make_shared<OptionPage>();
                child->Title = m_Settings[index].Label;
                addRows(*child, index + 1, end);
                page->add(OptionRow::link(m_Settings[index].Label, std::move(child)), static_cast<std::int32_t>(index));
            }
            index = end;
        }
        page->Closed = [this]
        {
            m_File.save();
        };
    }

    ModSettingsPage::~ModSettingsPage() = default;

    void ModSettingsPage::addRows(OptionPage& page, std::size_t first, std::size_t end)
    {
        page.Closed = [this]
        {
            m_File.save();
        };
        for (std::size_t index = first; index < end; ++index)
        {
            const ModSetting& setting = m_Settings[index];
            const auto describe = [this, index]
            {
                return m_Hooks.Describe ? m_Hooks.Describe(index) : std::string();
            };
            OptionRow row = OptionRow::custom(setting.Label, describe, {}, {});
            switch (setting.Kind)
            {
            case ModSettingKind::Action:
                row = OptionRow::custom(setting.Label, describe, {}, [this, index]
                {
                    if (m_Hooks.Activate)
                    {
                        m_Hooks.Activate(index);
                    }
                    return true;
                });
                break;
            case ModSettingKind::Status:
            case ModSettingKind::Tab:
                break;
            default: {
                const auto step = [this, index](int direction)
                {
                    return set(index, m_Settings[index].stepped(value(index), direction));
                };
                const auto shown = [this, index]
                {
                    const ModSetting& kept = m_Settings[index];
                    const std::int32_t current = value(index);
                    if (kept.Kind == ModSettingKind::Toggle)
                    {
                        return std::string(current != 0 ? "blackout-i18n/on" : "blackout-i18n/off");
                    }
                    if (kept.Kind == ModSettingKind::Choice)
                    {
                        return current >= 0 && static_cast<std::size_t>(current) < kept.Names.size() ? kept.Names[static_cast<std::size_t>(current)] : std::string();
                    }
                    return std::to_string(current) + kept.Suffix;
                };
                std::function<bool()> press;
                if (setting.Kind != ModSettingKind::Range)
                {
                    press = [step]
                    {
                        return step(1);
                    };
                }
                row = OptionRow::custom(setting.Label, shown, step, std::move(press));
                break;
            }
            }
            if (m_Hooks.Available)
            {
                row.setAvailable([this, index]
                {
                    return m_Hooks.Available(index);
                });
            }
            page.add(std::move(row), static_cast<std::int32_t>(index));
        }
    }

    std::int32_t ModSettingsPage::value(std::size_t index) const noexcept
    {
        return index < m_Settings.size() ? m_Values[index].load(std::memory_order_relaxed) : 0;
    }

    bool ModSettingsPage::set(std::size_t index, std::int32_t value)
    {
        if (index >= m_Settings.size() || !m_Settings[index].kept())
        {
            return false;
        }
        const ModSetting& setting = m_Settings[index];
        value = setting.nearest(value);
        if (setting.Kind == ModSettingKind::Toggle)
        {
            m_File.setFlag(m_Section, setting.Key, value != 0);
        }
        else
        {
            m_File.setInteger(m_Section, setting.Key, value);
        }
        apply(index, value);
        return true;
    }

    void ModSettingsPage::restore()
    {
        for (std::size_t index = 0; index < m_Settings.size(); ++index)
        {
            if (m_Settings[index].kept())
            {
                set(index, m_Settings[index].Default);
            }
        }
        m_File.save();
    }

    void ModSettingsPage::apply(std::size_t index, std::int32_t value)
    {
        if (m_Values[index].exchange(value, std::memory_order_relaxed) != value && m_Changed)
        {
            m_Changed(index);
        }
    }
}
