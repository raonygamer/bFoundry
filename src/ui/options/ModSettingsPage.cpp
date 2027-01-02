#include <foundry/ui/options/ModSettingsPage.hpp>

#include <foundry/Native.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/screens/OptionsMenu.hpp>

#include <algorithm>
#include <stdexcept>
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
        ModSettingsPage(context, std::move(definitions), std::move(listener), std::move(settingHooks))
    {
        registeredTab = true;
        const auto page = GetRuntime().GetOptions().ModTab(context.ID, context.ID, std::move(title));
        Populate(*page, 0, settings.size());
    }

    ModSettingsPage::ModSettingsPage(const ModContext& context, std::vector<ModSetting> definitions, Listener listener, ModSettingHooks settingHooks) :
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
    }

    OptionRow ModSettingsPage::MakeLink(std::string title, std::size_t first, std::size_t end)
    {
        auto page = std::make_shared<OptionPage>();
        page->Title = title;
        Populate(*page, first, end);
        auto row = OptionRow::Link(std::move(title), std::move(page));
        row.contributor = this;
        return row;
    }

    events::EventBus::Subscription ModSettingsPage::WarnOnce(const OptionPage& page, std::string key, std::string message)
    {
        using screens::OptionPageNotice;
        return GetRuntime().GetEvents().Subscribe<OptionPageNotice>([this, &page, key = std::move(key), message = std::move(message)](OptionPageNotice& notice)
        {
            if (&notice.Page != &page || file.Flag(section, key, false))
                return;
            if (!notice.Accepted)
            {
                notice.Message = message;
                return;
            }
            file.SetFlag(section, key, true);
            file.Save();
        });
    }

    void ModSettingsPage::Populate(OptionPage& page, std::size_t first, std::size_t end)
    {
        if (first > end || end > settings.size())
            throw std::out_of_range("Invalid settings range");
        std::size_t index = first;
        while (index < end && settings[index].Kind != ModSettingKind::Tab) ++index;
        AddRows(page, first, index);
        while (index < end)
        {
            const auto tab = index++;
            while (index < end && settings[index].Kind != ModSettingKind::Tab) ++index;
            if (index > tab + 1)
                page.Add(MakeLink(settings[tab].Label, tab + 1, index), static_cast<std::int32_t>(tab));
        }
    }

    ModSettingsPage::~ModSettingsPage()
    {
        auto& catalog = GetRuntime().GetOptions();
        catalog.RemoveRows(*this);
        if (registeredTab)
            catalog.RemoveModTabs(section);
        file.Save();
    }

    void ModSettingsPage::AddRows(OptionPage& page, std::size_t first, std::size_t end)
    {
        for (std::size_t index = first; index < end; ++index)
            page.Add(MakeRow(index), static_cast<std::int32_t>(index));
    }

    OptionRow ModSettingsPage::MakeRow(std::size_t index)
    {
        return MakeRow(index, {});
    }

    OptionRow ModSettingsPage::MakeRow(std::size_t index, std::function<std::int32_t(std::int32_t, int)> next)
    {
        const ModSetting& setting = settings.at(index);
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
            const auto step = [this, index, next = std::move(next)](int direction)
            {
                const auto current = Value(index);
                return Set(index, next ? next(current, direction) : settings[index].Stepped(current, direction));
            };
            const auto shown = [this, index, describe]
            {
                if (auto caption = describe(); !caption.empty())
                    return caption;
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
        if (hooks.Progress && setting.Kind == ModSettingKind::Action)
        {
            row.Progress = [this, index]
            {
                return hooks.Progress(index);
            };
        }
        if (hooks.Available)
        {
            row.SetAvailable([this, index]
            {
                return hooks.Available(index);
            });
        }
        row.contributor = this;
        return row;
    }

    OptionRow ModSettingsPage::MakeSwitchableRow(std::size_t index, std::size_t enabled)
    {
        const auto kind = settings.at(index).Kind;
        if ((kind != ModSettingKind::Range && kind != ModSettingKind::Choice) || settings.at(enabled).Kind != ModSettingKind::Toggle)
            throw std::invalid_argument("Expected a range or choice and a separate toggle");
        auto row = MakeRow(index);
        auto& control = std::get<OptionRow::CustomRow>(row.kind);
        control.Value = [this, enabled, text = std::move(control.Value)]
        {
            return IsEnabled(enabled) ? text() : std::string("foundry-i18n/off");
        };
        control.Step = [this, enabled, step = std::move(control.Step)](int direction)
        {
            return IsEnabled(enabled) ? step(direction) : Set(enabled, 1);
        };
        control.Press = [this, enabled]
        {
            return Set(enabled, !IsEnabled(enabled));
        };
        row.switchable = true;
        return row;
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
        Restore(0, settings.size());
    }

    void ModSettingsPage::Restore(std::size_t first, std::size_t end)
    {
        end = std::min(end, settings.size());
        for (std::size_t index = first; index < end; ++index)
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
