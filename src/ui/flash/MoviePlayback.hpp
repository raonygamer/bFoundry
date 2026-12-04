#pragma once
#include <blackout/FlashClip.hpp>
#include <blackout/MenuFrame.hpp>
#include <blackout/ModAPI.hpp>

namespace ui
{
    class MoviePlayback
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static blackout::MenuFrame frame(X86Context& cpu, std::uint32_t root, std::uint32_t main);

    private:
        static void step(X86Context* cpu, std::uint8_t* base);
        static void draw(X86Context* cpu, std::uint8_t* base);
        static void bridge(blackout::movie::ClipHandle page);
        static const blackout::ModAPI* s_API;
        static blackout::GuestFunction s_Step, s_Draw;
    };
}
