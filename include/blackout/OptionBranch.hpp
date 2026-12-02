#pragma once
#include <blackout/ModAPI.hpp>
#include <string>
#include <string_view>

namespace blackout
{
    struct OptionBranch
    {
        const char *Parent, *Child, *Label;
        int Order;
        static constexpr char Prefix[] = "menu.branch.";

        bool publish(const ModAPI& api) const
        {
            if (!Parent || !*Parent || !Child || !*Child || !Label || !*Label || std::string_view(Parent) == Child)
                return false;
            const auto service = std::string(Prefix) + Parent + "." + Child;
            return api.publishService(service.c_str(), this);
        }
    };
}
