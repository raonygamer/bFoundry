#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::input
{
    class ActiveDevice;
    class AdaptiveTriggers;
    class ControllerSettings;
    class DesktopWindow;
    class GyroSettings;
    class KeyboardSettings;

    // The player's view as the input turns and aims it: the mouse and the gyro turn it as
    // the camera's update turns it by the right stick, the stick's turn scales by its
    // sensitivities, the aim holds or follows the aim trigger as set, and the game's aim
    // assist helps only a controller, as set. Its hooks run on the title's thread.
    class FOUNDRY_API CameraInput
    {
    public:
        struct Parts
        {
            ActiveDevice& Device;
            DesktopWindow& Window;
            GyroSettings& Gyro;
            AdaptiveTriggers& Triggers;
            const KeyboardSettings& Keyboard;
            const ControllerSettings& Controller;
        };

        explicit CameraInput(const Parts& components) noexcept;

        // Places the hooks where the game's code is as it expects; false where it is not.
        bool Install(HookGroup& hooks);

    private:
        Parts parts;
    };
}
