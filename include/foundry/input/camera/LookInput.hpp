#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>
#include <foundry/input/motion/MotionTracker.hpp>

namespace black
{
    struct LookController;
}

// What the player's input does to the game's look controller.
namespace foundry::input
{
    // Turns the view by the mouse's counts and the gyro's motion, in a frame the stick turns
    // for scaledSeconds of; the weapon's sway follows as it does the stick's.
    FOUNDRY_API void ApplyTurn(black::LookController& look, float mouseX, float mouseY, const CameraTurn& motion, float scaledSeconds);

    // Sets whether the view aims: by the aim trigger's pull where one aims, held where set or
    // where the weapon has no sight to zoom, otherwise as the game toggles it.
    FOUNDRY_API void Aim(black::LookController& look, bool keyboard, bool hold, bool supportsZoom, AimPressure trigger);
}
