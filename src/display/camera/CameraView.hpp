#pragma once
#include <blackout/CameraProjection.hpp>
#include <blackout/ModAPI.hpp>

namespace display
{
    class CameraView
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        static const blackout::Projection& current();
    };
}
