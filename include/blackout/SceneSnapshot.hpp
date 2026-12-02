#pragma once

namespace blackout
{
    // Hold the last rendered scene behind subsequent foreground draws until released.
    struct SceneSnapshot
    {
        void (*Hold)(bool);

        void hold(bool enabled) const
        {
            Hold(enabled);
        }
    };

    inline constexpr char SceneSnapshotService[] = "graphics.scene.snapshot.1";
}
