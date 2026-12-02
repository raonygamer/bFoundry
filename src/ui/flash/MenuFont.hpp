#pragma once
#include <blackout/MenuFont.hpp>
#include <blackout/ModAPI.hpp>

namespace ui
{
    class MenuFont
    {
    public:
        static const blackout::MenuFont& service();

    private:
        static float measure(std::uint32_t address, const char* text);
    };
}
