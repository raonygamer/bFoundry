#pragma once
#include <blackout/ModAPI.hpp>

namespace symbols
{
    struct FunctionSymbol
    {
        const char* QualifiedName;
        const char* ShortName;
        const char* Export;
        std::uint32_t GuestAddress;

        bool publish(const blackout::ModAPI& api) const
        {
            return api.registerSymbol(QualifiedName, Export, GuestAddress) &&
                   api.registerSymbol(ShortName, GuestAddress);
        }
    };
}
