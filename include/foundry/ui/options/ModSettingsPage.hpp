#pragma once

#include <foundry/Export.hpp>

#include <foundry/settings/Settings.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace foundry
{
    struct ModContext;
}

namespace foundry::ui::options
{
    struct OptionPage;

    enum class ModSettingKind : std::uint8_t
    {
        Toggle,
        Range,
        Choice,
        // A button: a press runs it.
        Action,
        // A line of text.
        Status,
        // A page of the rows that follow it, up to the next tab.
        Tab
    };

    // One row of a mod's settings page. Every setting is a whole number: 0 or 1, a number,
    // or the index of a choice. Buttons, status lines and tabs hold no value and are not
    // kept.
    struct FOUNDRY_API ModSetting
    {
        // Its name in the mod's settings, in lowercase snake_case; a tab's names its page.
        std::string Key;
        // Its label: a translation key or English text.
        std::string Label;
        ModSettingKind Kind = ModSettingKind::Toggle;
        std::int32_t Default = 0;
        std::int32_t Minimum = 0;
        std::int32_t Maximum = 1;
        std::int32_t Step = 1;
        // A choice's names, by its index.
        std::vector<std::string> Names;
        // Shown after a number.
        std::string Suffix;

        static ModSetting toggle(std::string key, std::string label, bool on = false);
        static ModSetting range(std::string key, std::string label, std::int32_t value, std::int32_t minimum, std::int32_t maximum, std::int32_t step = 1, std::string suffix = {});
        static ModSetting choice(std::string key, std::string label, std::vector<std::string> names, std::int32_t chosen = 0);
        static ModSetting action(std::string key, std::string label);
        static ModSetting status(std::string key, std::string label);
        // The rows after it, up to the next tab, are on a page of their own, opened from a
        // row of the mod's page where the tab stands; a tab without rows is left out.
        static ModSetting tab(std::string key, std::string label);

        bool kept() const noexcept
        {
            return Kind != ModSettingKind::Action && Kind != ModSettingKind::Status && Kind != ModSettingKind::Tab;
        }

        // The nearest value the menu can show.
        std::int32_t nearest(std::int32_t value) const noexcept;
        // One press of left or right, going round at either end.
        std::int32_t stepped(std::int32_t value, int direction) const noexcept;
    };

    // What a page asks of its mod, on the title's thread, each frame the row shows. Any may
    // be null.
    struct ModSettingHooks
    {
        // The text beside a button or on a status line, by the row's index.
        std::function<std::string(std::size_t index)> Describe;
        // Whether the row can change now: greyed out where not.
        std::function<bool(std::size_t index)> Available;
        // A button was pressed.
        std::function<void(std::size_t index)> Activate;
    };

    // A mod's tab under the options menus' MOD SETTINGS, its values kept in settings.json in
    // the mod's data folder and read from any thread. Made in the mod's Start and destroyed
    // in its Stop at the latest, which removes the tab; set and restore run on the title's
    // thread.
    class FOUNDRY_API ModSettingsPage
    {
    public:
        // After a setting changed, by its index, on the title's thread.
        using Listener = std::function<void(std::size_t index)>;

        // Adds the tab, titled title, with a row for each of settings in their order, to the
        // runtime's options.
        ModSettingsPage(const ModContext& context, std::string title, std::vector<ModSetting> settings, Listener changed = {}, ModSettingHooks hooks = {});
        ~ModSettingsPage();
        ModSettingsPage(const ModSettingsPage&) = delete;
        ModSettingsPage& operator=(const ModSettingsPage&) = delete;

        std::int32_t value(std::size_t index) const noexcept;

        bool enabled(std::size_t index) const noexcept
        {
            return value(index) != 0;
        }

        // Keeps and applies a setting's value, at the nearest the menu can show: false for
        // a row that holds none.
        bool set(std::size_t index, std::int32_t value);

        // Every setting back to its default.
        void restore();

    private:
        void addRows(OptionPage& page, std::size_t first, std::size_t end);
        void apply(std::size_t index, std::int32_t value);

        std::vector<ModSetting> m_Settings;
        Listener m_Changed;
        ModSettingHooks m_Hooks;
        Settings m_File;
        std::string m_Section;
        std::unique_ptr<std::atomic<std::int32_t>[]> m_Values;
    };
}
