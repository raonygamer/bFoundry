#pragma once
#include <blackout/MenuDraw.hpp>

namespace blackout
{
    // The caller brackets one outer display-list draw. end() restores native poses.
    struct ClipMotion
    {
        void (*Begin)(const MenuDraw&, bool enabled);
        void (*End)();

        void begin(const MenuDraw& draw, bool enabled) const
        {
            Begin(draw, enabled);
        }

        void end() const
        {
            End();
        }
    };

    inline constexpr char ClipMotionService[] = "blackout-ui.motion.1";
}
