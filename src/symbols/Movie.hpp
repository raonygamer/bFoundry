#pragma once
#include "FunctionSymbol.hpp"

namespace symbols
{
    class Movie
    {
    public:
        static constexpr FunctionSymbol Load{
            "Movie::loadGameMovie", "loadGameMovie", "__imp__sub_000D3620", 0x000D3620
        };
    };
}
