#pragma once

#include <foundry/Export.hpp>

#include <foundry/fixes/Weapons.hpp>
#include <foundry/input/camera/CameraInput.hpp>
#include <foundry/input/controls/ActiveDevice.hpp>
#include <foundry/input/controls/Bindings.hpp>
#include <foundry/input/controls/ControllerPorts.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/input/desktop/DesktopWindow.hpp>
#include <foundry/input/dualsense/AdaptiveTriggers.hpp>
#include <foundry/input/dualsense/TriggerSettings.hpp>
#include <foundry/input/keyboard/KeyboardMapping.hpp>
#include <foundry/input/keyboard/KeyboardPad.hpp>
#include <foundry/input/keyboard/ProfileKeyboard.hpp>
#include <foundry/input/motion/GyroSettings.hpp>
#include <foundry/input/pointer/MenuPointer.hpp>
#include <foundry/input/settings/ControllerSettings.hpp>
#include <foundry/input/settings/KeyboardSettings.hpp>
#include <foundry/interface/prompts/ControllerArtwork.hpp>

namespace runner
{
    class Input;
}

namespace foundry
{
    class HookGroup;
    class Settings;
}

namespace foundry::ui
{
    class FrontEndUpdate;
}

namespace foundry::input
{
    // The player's input: the keyboard and mouse played as the console's first controller,
    // the host's controllers on its ports with their bindings, adaptive triggers and gyro,
    // and the view they turn; with their settings, read from the settings. Made before the
    // title runs and destroyed once it has stopped, after the hooks have gone.
    class FOUNDRY_API Controls final : private fixes::WeaponEvents
    {
    public:
        Controls(runner::Input& input, Settings& settings);
        ~Controls();
        Controls(const Controls&) = delete;
        Controls& operator=(const Controls&) = delete;

        // Sets the controllers' filter, places the camera's hooks where the game's code is as
        // they expect, and runs the menus' pointer and typing on the front end's updates:
        // false where any is left out, when the rest still plays.
        bool install(HookGroup& hooks, ui::FrontEndUpdate& frontEnd);

        runner::Input& input() noexcept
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

        MenuPointer& menuPointer() noexcept
        {
            return m_Pointer;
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

        const interface::ControllerArtwork& artwork() const noexcept
        {
            return m_Artwork;
        }

        ControllerPorts& ports() noexcept
        {
            return m_Ports;
        }

    private:
        void zoom(fixes::layout::WeaponInstance& weapon, float previous, float& next, float frameShare) override;
        void shot(const fixes::layout::WeaponInstance& weapon, float interval) override;

        runner::Input& m_Input;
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
        interface::ControllerArtwork m_Artwork;
        CameraInput m_Camera;
        MenuPointer m_Pointer;
        ProfileKeyboard m_ProfileKeyboard;
        bool m_Installed = false;
    };
}
