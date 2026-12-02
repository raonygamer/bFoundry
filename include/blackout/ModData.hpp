#pragma once
#include <blackout/ModAPI.hpp>

namespace blackout
{
    struct ModData
    {
        using Visitor = void (*)(void*, const char* utf8);
        bool (*Visit)(const ModAPI*, void*, Visitor);

        bool visit(const ModAPI& owner, void* context, Visitor visitor) const
        {
            return Visit(&owner, context, visitor);
        }
    };

    inline constexpr char ModDataService[] = "runtime.mod.data.1";
}
