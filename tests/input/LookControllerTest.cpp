#include "input/camera/LookController.hpp"
#include <cmath>
#include <stdexcept>

namespace
{
    void require(bool value, const char* message)
    {
        if (!value)
            throw std::runtime_error(message);
    }

    bool near(float a, float b)
    {
        return std::abs(a - b) < .0001f;
    }
}

int main()
{
    input::LookController look{};
    look.YawSpeed = 100;
    look.PitchSpeed = 25;
    look.StickCurve = 2;
    look.turn(-10, 5, {}, .02f);
    require(near(look.Yaw, .5f) && near(look.Pitch, .25f), "Mouse counts changed turn rate");
    require(near(look.StickYaw, .5f) && near(look.StickPitch, -std::sqrt(.5f)), "Sway must invert the retail speed curve");
    look.StickYaw = .2f;
    look.StickPitch = 0;
    look.InvertY = true;
    look.turn(0, 0, { 3, 2, true }, .02f);
    require(near(look.Yaw, 3.5f) && near(look.Pitch, -2), "Gyro recenter or inversion failed");
    require(near(look.StickYaw, .2f) && look.StickPitch == 0, "Mouse or gyro replaced an active stick");
    look.StickYaw = 0;
    look.turn(0, 0, { 361, 0, false }, 0);
    require(near(look.Yaw, 4.5f) && !look.StickYaw && !look.StickPitch, "Zero elapsed time or wrapped yaw was mishandled");

    look.AimHeld = 1;
    look.aim(true, true, true, { 0, false });
    require(look.AimWanted && look.zoomed(.8f) && !look.zoomed(1), "Keyboard hold or zoom sensitivity failed");
    look.AimHeld = 0;
    look.aim(true, true, true, { 1, true });
    require(!look.AimWanted && !look.zoomed(.8f), "Mouse release did not restore normal sensitivity");
    look.aim(false, false, true, { .3f, true });
    require(look.AimWanted, "Trigger did not engage aim");
    look.aim(false, false, true, { 0, false });
    require(!look.AimWanted, "Trigger release did not clear aim");
    look.aim(false, false, false, { .9f, true });
    require(!look.AimWanted, "Trigger forced an unsupported zoom");
    look.AimWanted = 1;
    look.aim(false, false, true, {});
    require(look.AimWanted, "Normal toggle aim was overwritten");
    look.aim(false, false, false, {});
    require(!look.AimWanted, "A non-zoom weapon carried toggle aim forward");
}
