#pragma once
#include "MoviePageState.hpp"
#include <blackout/ModAPI.hpp>

namespace ui
{
    class MoviePages
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void dispatch(X86Context& cpu, blackout::GPointer<MovieFrontend> frontend);

    private:
        static void input(X86Context* cpu, std::uint8_t* base);
        static void sound(X86Context* cpu, std::uint8_t* base);
        static const blackout::ModAPI* s_API;
        static blackout::GuestFunction s_Input, s_Sound;
    };
}
