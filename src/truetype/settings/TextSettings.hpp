#pragma once
#include <blackout/ModAPI.hpp>

namespace fonts
{
    class TextSettings
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static void value(int control, int step, char* text, std::size_t size);
        static void reset();
        static void setReconstruction(bool enabled);
        static const blackout::ModAPI* s_API;
    };
}
