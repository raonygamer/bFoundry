#include <foundry/input/camera/LookInput.hpp>

#include <foundry/black/LookController.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::input
{
    namespace
    {
        /// The degrees a count of the mouse turns the view at a sensitivity of 1.
        constexpr float DegreesPerCount = .05f;

        /// Inverts the stick response curve for one frame's rotation.
        ///
        /// @param degrees Requested turn in degrees.
        /// @param fullTurn Degrees covered at full deflection this frame.
        /// @param curve Positive response exponent or a nonpositive value for linear response.
        /// @return Signed deflection clamped to one in magnitude, zero without a positive full turn.
        float Deflection(float degrees, float fullTurn, float curve)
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

    void ApplyTurn(black::LookController& look, float mouseX, float mouseY, const CameraTurn& motion, float scaledSeconds)
    {
        const float yaw = std::remainder(motion.Yaw - mouseX * DegreesPerCount, 360.f);
        const float pitch = mouseY * DegreesPerCount + (look.InvertY != 0 ? -motion.Pitch : motion.Pitch);
        if (motion.Recenter)
        {
            look.Pitch = 0.f;
        }
        if (yaw == 0.f && pitch == 0.f)
        {
            return;
        }
        look.Yaw += yaw;
        look.Pitch += pitch;
        // The weapon's sway follows the stick's deflection; a stick in use keeps its own.
        if (look.StickYaw != 0.f || look.StickPitch != 0.f)
        {
            return;
        }
        look.StickYaw = Deflection(yaw, scaledSeconds * look.YawSpeed, look.StickCurve);
        look.StickPitch = Deflection(-pitch, scaledSeconds * look.PitchSpeed, look.StickCurve);
    }

    void Aim(black::LookController& look, bool keyboard, bool hold, bool supportsZoom, AimPressure trigger)
    {
        if (!keyboard && trigger.Zoom >= 0.f)
        {
            // The trigger owns the request, just like a held button. BLACK
            // decides whether to raise the weapon later, when a mod can
            // supply a sight even for a definition with unit magnification.
            look.AimWanted = trigger.Pressed ? 1 : 0;
        }
        else if (hold || !supportsZoom)
        {
            look.AimWanted = look.AimHeld;
        }
    }
}
