#pragma once
#include <blackout/FlashClip.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/NativeStage.hpp>

namespace ui
{
    class StageGeometry
    {
    public:
        static const blackout::NativeStage& service();
        static float horizontalInset();
        static blackout::ClipTransform parentTransform(blackout::movie::ClipHandle clip);

    private:
        static void place(std::uint32_t clip, float x, float y, float scale);
    };
}
