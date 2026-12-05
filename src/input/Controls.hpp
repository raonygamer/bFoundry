#pragma once

#include "fixes/Weapons.hpp"
#include "input/camera/CameraInput.hpp"
#include "input/controls/ActiveDevice.hpp"
#include "input/controls/Bindings.hpp"
#include "input/controls/ControllerPorts.hpp"
#include "input/desktop/DesktopKeys.hpp"
#include "input/desktop/DesktopWindow.hpp"
#include "input/dualsense/AdaptiveTriggers.hpp"
#include "input/dualsense/TriggerSettings.hpp"
#include "input/keyboard/KeyboardMapping.hpp"
#include "input/keyboard/KeyboardPad.hpp"
#include "input/motion/GyroSettings.hpp"
#include "input/pointer/MenuPointer.hpp"
#include "input/settings/ControllerSettings.hpp"
#include "input/settings/KeyboardSettings.hpp"

namespace brunner
{
    class Input;
}

namespace blackout
{
    class HookGroup;
    class Settings;
}

namespace blackout::input
{
    // The player's input: the keyboard and mouse played as the console's first controller,
    // the host's controllers on its ports with their bindings, adaptive triggers and gyro,
    // and the view they turn; with their settings, read from the settings. Made before the
    // title runs and destroyed once it has stopped, after the hooks have gone.
    class Controls final : private fixes::WeaponEvents
    {
    public:
        Controls(brunner::Input& input, Settings& settings, const GSymbolTable& symbols);
        ~Controls();
        Controls(const Controls&) = delete;
        Controls& operator=(const Controls&) = delete;

        // Sets the controllers' filter, and places the camera's hooks where the game's code
        // is as they expect: false where it is not, when the rest still plays.
        bool install(HookGroup& hooks);

        brunner::Input& input() noexcept
        {
            return m_Input;
        }

        ActiveDevice& device() noexcept
        {
            return m_Device;
        }

        DesktopKeys& keys() noexcept
        {
            return m_Keys;
        }

        DesktopWindow& window() noexcept
        {
            return m_Window;
        }

        KeyboardSettings& keyboardSettings() noexcept
        {
            return m_KeyboardSettings;
        }

        ControllerSettings& controllerSettings() noexcept
        {
            return m_ControllerSettings;
        }

        KeyboardMapping& mapping() noexcept
        {
            return m_Mapping;
        }

        KeyboardPad& pad() noexcept
        {
            return m_Pad;
        }

        Bindings& bindings() noexcept
        {
            return m_Bindings;
        }

        TriggerSettings& triggerSettings() noexcept
        {
            return m_TriggerSettings;
        }

        AdaptiveTriggers& triggers() noexcept
        {
            return m_Triggers;
        }

        GyroSettings& gyro() noexcept
        {
            return m_Gyro;
        }

        ControllerPorts& ports() noexcept
        {
            return m_Ports;
        }

    private:
        void zoom(fixes::layout::WeaponInstance& weapon, float previous, float& next, float frameShare) override;
        void shot(const fixes::layout::WeaponInstance& weapon, float interval) override;

        brunner::Input& m_Input;
        ActiveDevice m_Device;
        DesktopKeys m_Keys;
        KeyboardSettings m_KeyboardSettings;
        ControllerSettings m_ControllerSettings;
        KeyboardMapping m_Mapping;
        KeyboardPad m_Pad;
        DesktopWindow m_Window;
        TriggerSettings m_TriggerSettings;
        AdaptiveTriggers m_Triggers;
        GyroSettings m_Gyro;
        Bindings m_Bindings;
        ControllerPorts m_Ports;
        CameraInput m_Camera;
        MenuPointer m_Pointer;
        bool m_Installed = false;
    };
}
