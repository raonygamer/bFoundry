#pragma once
#include <blackout/ModAPI.hpp>
#include <cstdint>

namespace presentation
{
    struct SpritePlacement
    {
        float Anchor = -1.f, Width{}, Narrow = 1.f, Inset{};
    };

    class HUDPlacement
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        static void drawList(X86Context* cpu, std::uint8_t* base, blackout::GuestFunction original, bool player);
        static const SpritePlacement& placement();
    };
}
