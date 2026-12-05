#include <blackout/input/camera/LookController.hpp>

#include <algorithm>
#include <cmath>

namespace blackout::input::layout
{
    namespace
    {
        // The degrees a count of the mouse turns the view at a sensitivity of 1.
        constexpr float DegreesPerCount = .05f;

        // A turn of degrees as the stick's deflection, from -1 to 1, that would make it in a
        // frame whose full deflection turns fullTurn degrees, by the stick's curve.
        float deflection(float degrees, float fullTurn, float curve)
        {
            if (!(fullTurn > 0.f))
            {
                return 0.f;
            }
            float fraction = std::min(std::abs(degrees) / fullTurn, 1.f);
            if (curve > 0.f)
            {
                fraction = std::pow(fraction, 1.f / curve);
            }
            return std::copysign(fraction, degrees);
        }
    }

    void LookController::turn(float mouseX, float mouseY, const CameraTurn& motion, float scaledSeconds)
    {
        const float yaw = std::remainder(motion.Yaw - mouseX * DegreesPerCount, 360.f);
        const float pitch = mouseY * DegreesPerCount + (InvertY != 0 ? -motion.Pitch : motion.Pitch);
        if (motion.Recenter)
        {
            Pitch = 0.f;
        }
        if (yaw == 0.f && pitch == 0.f)
        {
            return;
        }
        Yaw += yaw;
        Pitch += pitch;
        // The weapon's sway follows the stick's deflection; a stick in use keeps its own.
        if (StickYaw != 0.f || StickPitch != 0.f)
        {
            return;
        }
        StickYaw = deflection(yaw, scaledSeconds * YawSpeed, StickCurve);
        StickPitch = deflection(-pitch, scaledSeconds * PitchSpeed, StickCurve);
    }

    void LookController::aim(bool keyboard, bool hold, bool supportsZoom, AimPressure trigger)
    {
        if (!keyboard && trigger.Zoom >= 0.f)
        {
            AimWanted = trigger.Pressed && supportsZoom ? 1 : 0;
        }
        else if (hold || !supportsZoom)
        {
            AimWanted = AimHeld;
        }
    }
}
