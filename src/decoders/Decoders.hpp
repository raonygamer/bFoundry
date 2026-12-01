#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/VideoDecoder.hpp>

namespace decoders
{
    class Decoders
    {
    public:
        static const blackout::BufferedVideoDecoder& video();
        static bool start(const blackout::ModAPI& api);
    };
}
