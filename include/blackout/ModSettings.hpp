#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <blackout/JSONPreferences.hpp>
#include <blackout/MenuItem.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/ModSettingsMenu.hpp>
#include <blackout/OptionBranch.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SettingActions.hpp>
#include <blackout/SettingAvailability.hpp>
#include <blackout/SettingProgress.hpp>
#include <blackout/SettingValues.hpp>
#include <blackout/SharedOptions.hpp>
#include <charconv>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace blackout
{
    enum class ModSettingKind
    {
        Toggle,
        Range,
        Choice,
        Action, // a button: Confirm runs it
        Status, // a line of text
        Tab     // a page of the rows that follow it
    };

    // One row of a mod's settings page. Every setting is an int: 0 or 1, a number, or the index of a choice. Buttons
    // and status lines hold no value and are not saved.
    struct ModSetting
    {
        const char* Key;   // member of the mod's preferences.json, lowercase snake_case
        const char* Label; // menu text or a localization key
        ModSettingKind Kind;
        int Default, Minimum, Maximum, Step;
        const char* const* Names; // text of each choice
        const char* Suffix;       // printed after a number

        static constexpr ModSetting toggle(const char* key, const char* label, bool enabled = false)
        {
            return { key, label, ModSettingKind::Toggle, enabled, 0, 1, 1, nullptr, "" };
        }

        static constexpr ModSetting range(const char* key, const char* label, int value, int minimum, int maximum, int step = 1, const char* suffix = "")
        {
            return { key, label, ModSettingKind::Range, value, minimum, maximum, step, nullptr, suffix };
        }

        template <std::size_t N>
        static constexpr ModSetting choice(const char* key, const char* label, const char* const (&names)[N], int selected = 0)
        {
            return { key, label, ModSettingKind::Choice, selected, 0, static_cast<int>(N) - 1, 1, names, "" };
        }

        static constexpr ModSetting action(const char* key, const char* label)
        {
            return { key, label, ModSettingKind::Action, 0, 0, 0, 1, nullptr, "" };
        }

        static constexpr ModSetting status(const char* key, const char* label)
        {
            return { key, label, ModSettingKind::Status, 0, 0, 0, 1, nullptr, "" };
        }

        // The rows after this one, up to the next tab, are on a page of their own, opened from a row on the mod's page.
        // The key names the page and is not saved. A tab with no rows is not shown.
        static constexpr ModSetting tab(const char* key, const char* label)
        {
            return { key, label, ModSettingKind::Tab, 0, 0, 0, 1, nullptr, "" };
        }

        constexpr bool saved() const
        {
            return Kind != ModSettingKind::Action && Kind != ModSettingKind::Status && Kind != ModSettingKind::Tab;
        }

        // the nearest value the menu can show
        constexpr int nearest(int value) const
        {
            const int bounded = value < Minimum ? Minimum : value > Maximum ? Maximum
                                                                            : value;
            return Minimum + (bounded - Minimum) / Step * Step;
        }

        // one press of left or right, wrapping at either end
        constexpr int stepped(int value, int direction) const
        {
            const int positions = (Maximum - Minimum) / Step + 1;
            const int position = (nearest(value) - Minimum) / Step;
            return Minimum + ((position + direction % positions + positions) % positions) * Step;
        }
    };

    // What a page asks of its mod, on the menu thread and every frame the row shows. Any member may be null.
    struct ModSettingHooks
    {
        // the text beside a button or on a status line
        void (*Describe)(std::size_t index, char* text, std::size_t size);
        // false greys the row out
        bool (*Available)(std::size_t index);
        // a button was confirmed
        void (*Activate)(std::size_t index);
        // 0 to 1 draws a bar in place of the text, negative none
        float (*Progress)(std::size_t index);
    };

    // A mod's tab under Options > MOD SETTINGS, saved in the mod's preferences.json. Declare an array with static storage,
    // name the page, call publish() from BlackoutLoad and read the values from any thread:
    //     constexpr ModSetting s_Settings[]{ ModSetting::toggle("glow", "GLOW", true) };
    //     using Settings = ModSettingsPage<s_Settings>;
    template <const auto& Declarations>
    class ModSettingsPage
    {
    public:
        static constexpr std::size_t Count = std::size(Declarations);
        static constexpr std::size_t Tabs = static_cast<std::size_t>(std::ranges::count(Declarations, ModSettingKind::Tab, &ModSetting::Kind));
        // after a setting changed, on the menu thread
        using Listener = void (*)(std::size_t index);

        // hooks needs static storage
        static bool publish(const ModAPI& api, const char* title, Listener changed = nullptr, const ModSettingHooks* hooks = nullptr)
        {
            if (!api.ID || !title || !*title)
                return false;
            s_API = &api;
            s_Changed = changed;
            s_Hooks = hooks;
            s_Title = title;
            s_Service = std::string(api.ID) + ".settings.1";
            for (std::size_t i = 0; i < Count; ++i) s_Values[i] = load(i);
            static const SettingValues s_Provider{ describe, restore };
            static const auto s_Rows = rows(std::make_index_sequence<Count>{});
            static const SharedOptions s_Tab{ api.ID, s_Title.c_str(), 0, s_Rows.data(), next(0) };
            ServiceRef<ModSettingsMenu> menu(api, ModSettingsMenuService);
            static constexpr SettingAvailability s_Availability{ [](int control)
            {
                return !s_Hooks || !s_Hooks->Available || !valid(control) || s_Hooks->Available(control);
            } };
            static constexpr SettingActions s_Actions{ [](int control)
            {
                return valid(control) && !Declarations[control].saved();
            }, [](int control)
            {
                if (!valid(control) || Declarations[control].Kind != ModSettingKind::Action || !s_Hooks || !s_Hooks->Activate)
                    return false;
                s_Hooks->Activate(control);
                return true;
            } };
            static constexpr SettingProgress s_Progress{ [](int control)
            {
                return s_Hooks && s_Hooks->Progress && valid(control) ? s_Hooks->Progress(control) : -1.f;
            } };
            // the companions go first: the menu looks for them when it finds the tab
            return menu && s_Availability.publish(api, s_Service.c_str()) && s_Actions.publish(api, s_Service.c_str()) && s_Progress.publish(api, s_Service.c_str()) &&
                   api.publishService(s_Service.c_str(), &s_Provider) && publishTabs(api, s_Rows.data()) && menu->addTab(api, s_Tab);
        }

        static int value(std::size_t index)
        {
            return index < Count ? s_Values[index].load(std::memory_order_relaxed) : 0;
        }

        static bool enabled(std::size_t index)
        {
            return value(index) != 0;
        }

        // saves and applies; false when the preferences cannot be written, leaving the value as it was
        static bool set(std::size_t index, int next)
        {
            if (index >= Count || !s_API || !Declarations[index].saved())
                return false;
            next = Declarations[index].nearest(next);
            if (!save("{" + member(index, next) + "}"))
                return false;
            apply(index, next);
            return true;
        }

        static void restore()
        {
            if (!s_API)
                return;
            std::string patch;
            for (std::size_t i = 0; i < Count; ++i)
                if (Declarations[i].saved())
                    patch += (patch.empty() ? "{" : ",") + member(i, Declarations[i].Default);
            if (patch.empty() || !save(patch + "}"))
                return;
            for (std::size_t i = 0; i < Count; ++i)
                if (Declarations[i].saved())
                    apply(i, Declarations[i].Default);
        }

    private:
        static inline const ModAPI* s_API{};
        static inline Listener s_Changed{};
        static inline const ModSettingHooks* s_Hooks{};
        static inline std::string s_Title;
        static inline std::string s_Service;
        static inline std::array<std::atomic<int>, Count> s_Values{};
        static inline std::array<std::string, Tabs> s_TabIDs, s_TabCategories;
        static inline std::array<SharedOptions, Tabs> s_TabPages{};
        static inline std::array<OptionBranch, Tabs> s_Branches{};
        static inline std::string s_Page;

        template <std::size_t... Index>
        static std::array<MenuItem, Count> rows(std::index_sequence<Index...>)
        {
            return { MenuItem(0, 0, static_cast<int>(Index), group(Index), Declarations[Index].Label, ControlKind::Value, static_cast<int>(Index), s_Service.c_str())... };
        }

        // the title of the page a row is on
        static const char* group(std::size_t index)
        {
            for (std::size_t i = index + 1; i-- > 0;)
                if (Declarations[i].Kind == ModSettingKind::Tab)
                    return Declarations[i].Label;
            return s_Title.c_str();
        }

        // the first tab at or after a row, Count when none is
        static std::size_t next(std::size_t index)
        {
            while (index < Count && Declarations[index].Kind != ModSettingKind::Tab) ++index;
            return index;
        }

        // each tab is a category of its rows, linked from the mod's page where the tab stands in the list
        static bool publishTabs(const ModAPI& api, const MenuItem* rows)
        {
            s_Page = ModSettingsMenu::page(api.ID, api.ID);
            std::size_t slot = 0;
            for (std::size_t i = next(0); i < Count; i = next(i + 1))
            {
                const std::size_t count = next(i + 1) - i - 1;
                if (!count)
                    continue;
                s_TabIDs[slot] = std::string(api.ID) + "." + Declarations[i].Key;
                s_TabCategories[slot] = "menu.shared." + s_TabIDs[slot];
                s_TabPages[slot] = { s_TabIDs[slot].c_str(), Declarations[i].Label, 0, rows + i + 1, count };
                s_Branches[slot] = { s_Page.c_str(), s_TabCategories[slot].c_str(), Declarations[i].Label, static_cast<int>(i) };
                if (!s_TabPages[slot].publish(api, api.ID) || !s_Branches[slot].publish(api))
                    return false;
                ++slot;
            }
            return true;
        }

        static std::string member(std::size_t index, int value)
        {
            const auto& setting = Declarations[index];
            return '"' + std::string(setting.Key) + "\":" + (setting.Kind == ModSettingKind::Toggle ? std::string(value ? "true" : "false") : std::to_string(value));
        }

        static bool valid(int control)
        {
            return control >= 0 && static_cast<std::size_t>(control) < Count;
        }

        static int load(std::size_t index)
        {
            int result = Declarations[index].Default;
            if (!Declarations[index].saved())
                return result;
            ServiceRef<JSONPreferences> storage(*s_API, JSONPreferencesService);
            if (!storage)
                return result;
            const auto pointer = '/' + std::string(Declarations[index].Key);
            storage->read(*s_API, pointer.c_str(), &result, [](void* target, const char* bytes, std::size_t size)
            {
                const std::string_view text(bytes, size);
                auto& number = *static_cast<int*>(target);
                if (text == "true" || text == "false")
                    number = text == "true";
                else
                    std::from_chars(text.data(), text.data() + text.size(), number);
            });
            return Declarations[index].nearest(result);
        }

        static bool save(const std::string& patch)
        {
            ServiceRef<JSONPreferences> storage(*s_API, JSONPreferencesService);
            if (storage && storage->merge(*s_API, patch) == PreferenceResult::Success)
                return true;
            s_API->log("Could not save the mod's settings");
            return false;
        }

        static void apply(std::size_t index, int next)
        {
            if (s_Values[index].exchange(next) != next && s_Changed)
                s_Changed(index);
        }

        static void describe(int control, int step, char* text, std::size_t size)
        {
            if (control < 0 || static_cast<std::size_t>(control) >= Count || !text || !size)
                return;
            const auto& setting = Declarations[control];
            if (!setting.saved())
            {
                *text = 0;
                if (s_Hooks && s_Hooks->Describe)
                    s_Hooks->Describe(control, text, size);
                return;
            }
            if (step)
                set(control, setting.stepped(value(control), step));
            const int current = value(control);
            if (setting.Kind == ModSettingKind::Toggle)
                std::snprintf(text, size, "%s", current ? "ON" : "OFF");
            else if (setting.Kind == ModSettingKind::Choice)
                std::snprintf(text, size, "%s", setting.Names[current]);
            else
                std::snprintf(text, size, "%d%s", current, setting.Suffix);
        }
    };
}
