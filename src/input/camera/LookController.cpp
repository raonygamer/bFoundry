#include "LookController.hpp"
#include <algorithm>
#include <cmath>

namespace input
{
    namespace
    {
        float deflection(float degrees, float fullTurn, float curve)
        {
            if (!(fullTurn > 0))
                return 0;
            auto fraction = std::min(std::abs(degrees) / fullTurn, 1.f);
            if (curve > 0)
                fraction = std::pow(fraction, 1.f / curve);
            return std::copysign(fraction, degrees);
        }
    }

    bool LookController::zoomed(float scale) const
    {
        return AimWanted && scale < 1.f;
    }

    void LookController::turn(float mouseX, float mouseY, const blackout::CameraTurn& motion, float scaledSeconds)
    {
        constexpr float degreesPerCount = .05f;
        const float yaw = std::remainder(motion.Yaw - mouseX * degreesPerCount, 360.f);
        const float pitch = mouseY * degreesPerCount + (InvertY ? -motion.Pitch : motion.Pitch);
        if (motion.Recenter)
            Pitch = 0;
        if (!yaw && !pitch)
            return;
        Yaw += yaw;
        Pitch += pitch;
        // Original weapon sway consumes stick deflection. Respect either axis of a moving physical stick.
        if (StickYaw != 0 || StickPitch != 0)
            return;
        StickYaw = deflection(yaw, scaledSeconds * YawSpeed, StickCurve);
        StickPitch = deflection(-pitch, scaledSeconds * PitchSpeed, StickCurve);
    }

    void LookController::aim(bool keyboard, bool hold, bool supportsZoom, blackout::AimPressure trigger)
    {
        if (!keyboard && trigger.Zoom >= 0)
            AimWanted = trigger.Pressed && supportsZoom;
        else if (hold || !supportsZoom)
            AimWanted = AimHeld;
    }
}
