#pragma once
#include <blackout/MenuItem.hpp>
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    struct SharedOptions
    {
        const char *ID, *Title;
        int Order;
        const MenuItem* Rows;
        std::size_t Count;
        void (*Begin)(){};

        void begin() const
        {
            if (Begin)
                Begin();
        }

        static constexpr char Prefix[] = "blackout-ui.contribution.options.";

        bool publish(const ModAPI& api, const char* contributor) const
        {
            if (!ID || !*ID || !Title || (Count && !Rows) || !contributor || !*contributor)
                return false;
            return api.publishService((std::string(Prefix) + contributor + "." + ID).c_str(), this);
        }
    };

    // A category that several contributors fill. It is get-or-add: each one declares it, with its rows
    // or with none when it only branches into pages of its own, and the declarations merge.
    struct SharedCategory
    {
        const char *ID, *Title;
        int Order;
        const char* Screen; // the parent or child of an OptionBranch

        // Publish the result from static storage. Rows use Title as their group.
        constexpr SharedOptions options(const MenuItem* rows = nullptr, std::size_t count = 0) const
        {
            return { ID, Title, Order, rows, count };
        }
    };

    // Options > DISPLAY > GRAPHICS
    inline constexpr SharedCategory GraphicsCategory{ "graphics", "GRAPHICS", 1, "menu.shared.graphics" };

    // Options > DISPLAY > MONITOR
    inline constexpr SharedCategory MonitorCategory{ "monitor", "MONITOR", 0, "menu.shared.monitor" };
}
