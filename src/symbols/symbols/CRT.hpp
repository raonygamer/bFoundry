#pragma once
#include "FunctionSymbol.hpp"

namespace symbols
{
    class CRT
    {
    public:
        static constexpr FunctionSymbol Malloc{
            "CRT::malloc", "crtMalloc", "__imp__sub_000A1E2F", 0x000A1E2F
        };
        static constexpr FunctionSymbol Realloc{
            "CRT::realloc", "crtRealloc", "__imp__sub_000A394A", 0x000A394A
        };
        static constexpr FunctionSymbol Free{
            "CRT::free", "crtFree", "__imp__sub_000A3791", 0x000A3791
        };
    };
}
