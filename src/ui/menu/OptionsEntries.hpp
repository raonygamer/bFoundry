#pragma once
#include <blackout/ModAPI.hpp>
#include <string>
#include <vector>

namespace ui
{
    struct OptionsLink
    {
        std::string Title, Screen;
        int Order;
        bool operator==(const OptionsLink&) const = default;
    };

    class OptionsEntries
    {
    public:
        static std::vector<OptionsLink> available(const blackout::ModAPI& api, const char* page);
    };
}
