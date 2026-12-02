#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class MenuLegends
    {
    public:
        static void update();
        static bool start(const blackout::ModAPI& api);

    private:
        static void decorate(std::uint32_t root);
    };
}
