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
            if (!ID || !*ID || !Title || !Rows || !Count || !contributor || !*contributor)
                return false;
            return api.publishService((std::string(Prefix) + contributor + "." + ID).c_str(), this);
        }
    };
}
