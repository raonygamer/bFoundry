#include <foundry/ui/options/ModSettingsPage.hpp>

#include <foundry/Mod.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::options
{
    ModSetting ModSetting::Toggle(std::string key, std::string label, bool on)
    {
        return { std::move(key), std::move(label), ModSettingKind::Toggle, on ? 1 : 0, 0, 1, 1, {}, {} };
    }

    ModSetting ModSetting::Range(std::string key, std::string label, std::int32_t value, std::int32_t minimum, std::int32_t maximum, std::int32_t step, std::string suffix)
    {
        return { std::move(key), std::move(label), ModSettingKind::Range, value, minimum, std::max(minimum, maximum), std::max(step, 1), {}, std::move(suffix) };
    }

    ModSetting ModSetting::Choice(std::string key, std::string label, std::vector<std::string> names, std::int32_t chosen)
    {
        const auto last = std::max<std::int32_t>(static_cast<std::int32_t>(names.size()) - 1, 0);
        return { std::move(key), std::move(label), ModSettingKind::Choice, chosen, 0, last, 1, std::move(names), {} };
    }

    ModSetting ModSetting::Action(std::string key, std::string label)
    {
        return { std::move(key), std::move(label), ModSettingKind::Action, 0, 0, 0, 1, {}, {} };
    }

    ModSetting ModSetting::Status(std::string key, std::string label)
    {
        return { std::move(key), std::move(label), ModSettingKind::Status, 0, 0, 0, 1, {}, {} };
    }

    ModSetting ModSetting::Tab(std::string key, std::string label)
    {
        return { std::move(key), std::move(label), ModSettingKind::Tab, 0, 0, 0, 1, {}, {} };
    }

    std::int32_t ModSetting::Nearest(std::int32_t value) const noexcept
    {
        const std::int32_t bounded = std::clamp(value, Minimum, Maximum);
        return Minimum + (bounded - Minimum) / Step * Step;
    }

    std::int32_t ModSetting::Stepped(std::int32_t value, int direction) const noexcept
    {
        const std::int32_t positions = (Maximum - Minimum) / Step + 1;
        const std::int32_t position = (Nearest(value) - Minimum) / Step;
        return Minimum + ((position + direction % positions + positions) % positions) * Step;
    }

    ModSettingsPage::ModSettingsPage(const ModContext& context, std::string title, std::vector<ModSetting> definitions, Listener listener, ModSettingHooks settingHooks) :
        settings(std::move(definitions)),
        changed(std::move(listener)),
        hooks(std::move(settingHooks)),
        file(context.DataDirectory / "settings.json"),
        section(context.ID),
        values(std::make_unique<std::atomic<std::int32_t>[]>(settings.size()))
    {
        for (std::size_t index = 0; index < settings.size(); ++index)
        {
            const ModSetting& setting = settings[index];
            std::int32_t value = setting.Default;
            if (setting.Kind == ModSettingKind::Toggle)
            {
                value = file.Flag(section, setting.Key, setting.Default != 0) ? 1 : 0;
            }
            else if (setting.IsKept())
            {
                value = setting.Nearest(static_cast<std::int32_t>(file.Integer(section, setting.Key, setting.Default, setting.Minimum, setting.Maximum)));
            }
            values[index].store(value, std::memory_order_relaxed);
        }
        const std::shared_ptr<OptionPage> page = GetRuntime().GetOptions().ModTab(context.ID, context.ID, std::move(title));
        const auto tab = std::ranges::find(settings, ModSettingKind::Tab, &ModSetting::Kind);
        AddRows(*page, 0, static_cast<std::size_t>(tab - settings.begin()));
        // Each tab's rows on a page of their own, linked where the tab stands.
        for (std::size_t index = static_cast<std::size_t>(tab - settings.begin()); index < settings.size();)
        {
            const auto next = std::find_if(settings.begin() + static_cast<std::ptrdiff_t>(index) + 1, settings.end(), [](const ModSetting& setting)
            {
                return setting.Kind == ModSettingKind::Tab;
            });
            const auto end = static_cast<std::size_t>(next - settings.begin());
            if (end > index + 1)
            {
                auto child = std::make_shared<OptionPage>();
                child->Title = settings[index].Label;
                AddRows(*child, index + 1, end);
                page->Add(OptionRow::Link(settings[index].Label, std::move(child)), static_cast<std::int32_t>(index));
            }
            index = end;
        }
        page->Closed = [this]
        {
            file.Save();
        };
    }

    ModSettingsPage::~ModSettingsPage()
    {
        // Its rows call into it, and into the mod's code.
        GetRuntime().GetOptions().RemoveModTabs(section);
    }

    void ModSettingsPage::AddRows(OptionPage& page, std::size_t first, std::size_t end)
    {
        page.Closed = [this]
        {
            file.Save();
        };
        for (std::size_t index = first; index < end; ++index)
        {
            const ModSetting& setting = settings[index];
            const auto describe = [this, index]
            {
                return hooks.Describe ? hooks.Describe(index) : std::string();
            };
            OptionRow row = OptionRow::Custom(setting.Label, describe, {}, {});
            switch (setting.Kind)
            {
            case ModSettingKind::Action:
                row = OptionRow::Custom(setting.Label, describe, {}, [this, index]
                {
                    if (hooks.Activate)
                    {
                        hooks.Activate(index);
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
                    return Set(index, settings[index].Stepped(Value(index), direction));
                };
                const auto shown = [this, index]
                {
                    const ModSetting& kept = settings[index];
                    const std::int32_t current = Value(index);
                    if (kept.Kind == ModSettingKind::Toggle)
                    {
                        return std::string(current != 0 ? "foundry-i18n/on" : "foundry-i18n/off");
                    }
                    if (kept.Kind == ModSettingKind::Choice)
                    {
                        return current >= 0 && static_cast<std::size_t>(current) < kept.Names.size() ? kept.Names[static_cast<std::size_t>(current)] : std::string();
                    }
                    return std::to_string(current) + kept.Suffix;
                };
                // A press steps on, round at the end, as right does.
                row = OptionRow::Custom(setting.Label, shown, step, [step]
                {
                    return step(1);
                });
                break;
            }
            }
            if (hooks.Available)
            {
                row.SetAvailable([this, index]
                {
                    return hooks.Available(index);
                });
            }
            page.Add(std::move(row), static_cast<std::int32_t>(index));
        }
    }

    std::int32_t ModSettingsPage::Value(std::size_t index) const noexcept
    {
        return index < settings.size() ? values[index].load(std::memory_order_relaxed) : 0;
    }

    bool ModSettingsPage::Set(std::size_t index, std::int32_t value)
    {
        if (index >= settings.size() || !settings[index].IsKept())
        {
            return false;
        }
        const ModSetting& setting = settings[index];
        value = setting.Nearest(value);
        if (setting.Kind == ModSettingKind::Toggle)
        {
            file.SetFlag(section, setting.Key, value != 0);
        }
        else
        {
            file.SetInteger(section, setting.Key, value);
        }
        Apply(index, value);
        return true;
    }

    void ModSettingsPage::Restore()
    {
        for (std::size_t index = 0; index < settings.size(); ++index)
        {
            if (settings[index].IsKept())
            {
                Set(index, settings[index].Default);
            }
        }
        file.Save();
    }

    void ModSettingsPage::Apply(std::size_t index, std::int32_t value)
    {
        if (values[index].exchange(value, std::memory_order_relaxed) != value && changed)
        {
            changed(index);
        }
    }
}
