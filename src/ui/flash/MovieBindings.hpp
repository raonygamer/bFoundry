#pragma once
#include "MovieScript.hpp"
#include <blackout/FlashText.hpp>

namespace ui
{
    class MovieBindings
    {
    public:
        static std::uint32_t field(std::uint32_t clip, const char* variable = nullptr, unsigned depth = 0);
        static blackout::FlashText bind(X86Context& cpu, std::uint32_t clip, const char* original, const char* name);
        static void write(blackout::FlashText binding, const char* text);
        static MovieScript& script();
    };
}
