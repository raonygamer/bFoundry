#pragma once
#include <blackout/MenuItem.hpp>
#include <blackout/OptionScreen.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SettingValues.hpp>
#include <iterator>
#include <string>

namespace blackout
{
    // Draw a native screen from an ordered list of value controls.
    template <const auto& Items>
    class ValueScreen
    {
    public:
        static bool publish(const ModAPI& api, const char* screenID, const SettingValues& controls)
        {
            static_assert(std::size(Items) > 0);
            static_assert([]
            {
                for (std::size_t i = 0; i < std::size(Items); ++i)
                    if (Items[i].Kind != ControlKind::Value || !Items[i].Provider || Items[i].GroupOrder != Items[0].GroupOrder || Items[i].Page != Items[0].Page)
                        return false;
                return true;
            }());

            static constexpr OptionScreen s_Screen{ Items[0].Group, nullptr, nullptr, std::size(Items), row, activate };
            s_API = &api;
            s_Controls = &controls;
            return api.publishService(screenID, &s_Screen);
        }

    private:
        static inline const ModAPI* s_API{};
        static inline const SettingValues* s_Controls{};

        static OptionRow row(std::size_t index)
        {
            if (index >= std::size(Items))
                return { "", "" };
            const auto& item = Items[index];
            thread_local char text[96];
            text[0] = 0;
            s_Controls->value(item.Control, 0, text, sizeof(text));
            return { item.Label, text };
        }

        static bool activate(std::size_t index, OptionAction action)
        {
            if (index >= std::size(Items))
                return false;
            const auto& item = Items[index];
            char text[96];
            s_Controls->value(item.Control, action == OptionAction::Previous ? -1 : 1, text, sizeof(text));
            if (ServiceRef<PreferenceFile> file(*s_API, PreferenceFileService); file)
                file->save();
            return true;
        }
    };
}
