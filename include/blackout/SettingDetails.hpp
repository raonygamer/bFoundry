#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    // Optional companion to a SettingValues provider, for rows that keep their value and also have a page of
    // settings, such as an effect's switch. The footer offers the page while such a row is focused and enabled.
    // The page is a shared category that SharedOptions declares; name it "menu.shared.<ID>". It is listed only here.
    struct SettingDetails
    {
        // null for a row without a page
        const char* (*Page)(int control);

        const char* page(int control) const
        {
            return Page(control);
        }

        static std::string serviceName(const char* provider)
        {
            return std::string(provider) + ".details";
        }

        bool publish(const ModAPI& api, const char* provider) const
        {
            return api.publishService(serviceName(provider).c_str(), this);
        }
    };
}
