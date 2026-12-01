#pragma once
#include <blackout/CameraProjection.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/SettingValues.hpp>

namespace display
{
    class CameraLens
    {
    public:
        enum class Control
        {
            World,
            Model
        };
        static bool publish(const blackout::ModAPI& api);
        static const blackout::SettingValues& controls();

    private:
        static void reset();
        static void value(int control, int step, char* text, std::size_t size);
        static void transform(float zoom, float aimedZoom, blackout::Projection& projection);
    };
}
