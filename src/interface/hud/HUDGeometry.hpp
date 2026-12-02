#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class HUDGeometry
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void quads(X86Context* cpu, std::uint8_t* base, blackout::GuestFunction submit);
    };
}
