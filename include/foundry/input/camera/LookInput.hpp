#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>
#include <foundry/input/motion/MotionTracker.hpp>

namespace black
{
    struct LookController;
}

/// Applies player input to the game's look controller.
namespace foundry::input
{
    /// Combines mouse and gyro rotation and supplies equivalent stick deflection for sway when the stick is idle.
    ///
    /// @param look Controller whose yaw and pitch are updated.
    /// @param mouseX Horizontal counts after sensitivity and inversion.
    /// @param mouseY Vertical counts after sensitivity and inversion.
    /// @param motion Gyro turn in degrees and optional pitch recenter request.
    /// @param scaledSeconds Frame duration scaled by the camera for stick motion.
    FOUNDRY_API void ApplyTurn(black::LookController& look, float mouseX, float mouseY, const CameraTurn& motion, float scaledSeconds);

    /// Applies pressure-sensitive or held aim, preserving the game's toggle when appropriate.
    ///
    /// @param look Controller containing the held and requested states.
    /// @param keyboard Whether the desktop is active.
    /// @param hold Whether aiming should follow the held button.
    /// @param supportsZoom Whether the current sight changes magnification.
    /// @param trigger Controller pressure state, with negative zoom disabling pressure-based aim.
    FOUNDRY_API void Aim(black::LookController& look, bool keyboard, bool hold, bool supportsZoom, AimPressure trigger);
}
