#pragma once
#include <blackout/ModAPI.hpp>

namespace mods
{
    class GameFrames
    {
    public:
        static bool start(const blackout::ModAPI& api);

    private:
        static void update(X86Context* cpu, std::uint8_t* base);
        static blackout::GuestFunction s_Update;
    };
}
