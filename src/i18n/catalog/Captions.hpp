#pragma once
#include <blackout/ModAPI.hpp>
#include <string>
#include <string_view>

namespace localization
{
    class Captions
    {
    public:
        static std::string render(std::string_view text, bool caps);
        static bool publish(const blackout::ModAPI& api);
    };
}
