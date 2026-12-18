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

    /// The player's view as the input turns and aims it: the mouse and the gyro turn it as the camera's update
    /// turns it by the right stick, the stick's turn scales by its sensitivities, the aim holds or follows the
    /// aim trigger as set, and the game's aim assist helps only a controller, as set. Its hooks run on the
    /// title's thread.
    class FOUNDRY_API CameraInput
    {
    public:
        /// Services sampled by the camera's instruction hooks.
        struct Parts
        {
            ActiveDevice& Device;                 ///< Selects desktop or controller behavior.
            DesktopWindow& Window;                ///< Delivers relative mouse counts and tracks capture.
            GyroSettings& Gyro;                   ///< Supplies accumulated rotation and recenter requests.
            AdaptiveTriggers& Triggers;           ///< Supplies current aim pressure.
            const KeyboardSettings& Keyboard;     ///< Mouse sensitivity, inversion and aim behavior.
            const ControllerSettings& Controller; ///< Stick sensitivity, aim behavior and assist preference.
        };

        /// Retains the dependencies used by camera hooks.
        ///
        /// @param components Borrowed services that must outlive the hooks.
        explicit CameraInput(const Parts& components) noexcept;

        /// Intercepts stick scaling, camera turn, aim latch and both assist paths.
        ///
        /// @param hooks Group to remove before this object is destroyed.
        /// @return False with no hooks installed if any instruction site differs.
        bool Install(HookGroup& hooks);

        /// Tilts the view at the next camera update.
        ///
        /// @param radians Angle above the horizon.
        /// @note Title thread only. Needs an installed camera input.
        static void SetPitch(float radians) noexcept;

        /// Turns the view about the vertical at the next camera update.
        ///
        /// @param radians Change of heading, positive from +Z towards +X.
        /// @note Title thread only. Needs an installed camera input.
        static void Turn(float radians) noexcept;

        /// Turns the view steadily at every camera update, for tests in motion.
        ///
        /// @param radiansPerSecond Rate of heading change in game time, positive from +Z towards +X; 0 stops.
        /// @note Title thread only. Needs an installed camera input.
        static void Spin(float radiansPerSecond) noexcept;

    private:
        Parts parts; ///< Borrowed input and settings services.
    };
}
