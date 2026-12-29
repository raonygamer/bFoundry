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
#include <foundry/input/motion/GyroSettings.hpp>
#include <foundry/input/pointer/MenuPointer.hpp>
#include <foundry/input/settings/ControllerSettings.hpp>
#include <foundry/input/settings/KeyboardSettings.hpp>
#include <foundry/interface/prompts/ControllerArtwork.hpp>

namespace foundry::host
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

/// The player's input as the game reads it: the keyboard and mouse played as the console's first
/// controller, the host's controllers on the console's ports with their bindings, adaptive
/// triggers and gyro, the view they turn and the menus' pointer, with their settings.
namespace foundry::input
{
    /// The player's input: the keyboard and mouse played as the console's first controller,
    /// the host's controllers on its ports with their bindings, adaptive triggers and gyro,
    /// and the view they turn; with their settings, read from the settings.
    ///
    /// @note Made before the title runs and destroyed once it has stopped, after the hooks have
    ///       gone.
    class FOUNDRY_API Controls final : private fixes::WeaponEvents
    {
    public:
        /// Reads the input's settings and joins its parts; nothing reaches the game before
        /// Install().
        ///
        /// @param hostInput bRunner's keyboard, mouse and controllers, which outlive it.
        /// @param settings The settings the parts read and save theirs in, which outlive it.
        Controls(foundry::host::Input& hostInput, Settings& settings);

        /// Takes the controllers' filter and the weapons' listener back, and turns the
        /// controllers' motion sensors off.
        ~Controls();
        /// Keeps the port filter and title callbacks attached to a single owner.
        Controls(const Controls&) = delete;
        /// Keeps the port filter and title callbacks attached to a single owner.
        Controls& operator=(const Controls&) = delete;

        /// Sets the controllers' filter and the weapons' listener, places the camera's hooks
        /// where the game's code is as they expect, and runs the menus' pointer on the front
        /// end's updates.
        ///
        /// @param hooks The group the camera's hooks are placed in.
        /// @param frontEnd The front end's update the menus' pointer runs on.
        /// @return False where the camera's hooks or the pointer are left out, when the rest
        ///         still plays.
        bool Install(HookGroup& hooks, ui::FrontEndUpdate& frontEnd);

        /// bRunner's keyboard, mouse and controllers.
        ///
        /// @return The host's input given at construction.
        foundry::host::Input& GetInput() noexcept
        {
            return input;
        }

        /// Which device the player uses.
        ///
        /// @return The active device's tracker.
        ActiveDevice& GetDevice() noexcept
        {
            return device;
        }

        /// The keyboard's keys and the mouse's buttons, by the names bindings give them.
        ///
        /// @return The desktop's keys.
        DesktopKeys& GetKeys() noexcept
        {
            return keys;
        }

        /// The title's window as the keyboard and mouse reach the game.
        ///
        /// @return The desktop's window.
        DesktopWindow& GetWindow() noexcept
        {
            return window;
        }

        /// The keyboard and mouse's settings.
        ///
        /// @return The keyboard's settings.
        KeyboardSettings& GetKeyboardSettings() noexcept
        {
            return keyboardSettings;
        }

        /// The controllers' settings: their sticks' dead zones, rumble and aim.
        ///
        /// @return The controllers' settings.
        ControllerSettings& GetControllerSettings() noexcept
        {
            return controllerSettings;
        }

        /// The keys bound to each of the game's actions.
        ///
        /// @return The keyboard's bindings.
        KeyboardMapping& GetMapping() noexcept
        {
            return mapping;
        }

        /// The mouse in the front end's menus.
        ///
        /// @return The menus' pointer.
        MenuPointer& GetMenuPointer() noexcept
        {
            return pointer;
        }

        /// The keyboard and mouse as the console's first controller.
        ///
        /// @return The keyboard's pad.
        KeyboardPad& Pad() noexcept
        {
            return pad;
        }

        /// The controller's button bindings.
        ///
        /// @return The controller's bindings.
        Bindings& GetBindings() noexcept
        {
            return bindings;
        }

        /// The adaptive triggers' settings.
        ///
        /// @return The triggers' settings.
        TriggerSettings& GetTriggerSettings() noexcept
        {
            return triggerSettings;
        }

        /// The DualSense's adaptive triggers.
        ///
        /// @return The adaptive triggers.
        AdaptiveTriggers& GetTriggers() noexcept
        {
            return triggers;
        }

        /// The gyro's settings and the motion it gathers.
        ///
        /// @return The gyro.
        GyroSettings& GetGyro() noexcept
        {
            return gyro;
        }

        /// The names and glyphs of the buttons of the controller the player uses.
        ///
        /// @return The controller's artwork.
        const interface::ControllerArtwork& GetArtwork() const noexcept
        {
            return artwork;
        }

        /// The console's ports as the title reads them.
        ///
        /// @return The ports.
        ControllerPorts& GetPorts() noexcept
        {
            return ports;
        }

    private:
        /// Lets the adaptive triggers follow the weapon's zoom, as a controller zooms it.
        ///
        /// @param weapon The local player's weapon in hand.
        /// @param previous Its zoom before the step.
        /// @param next Its zoom after the step, which may be changed.
        /// @param frameShare The step's share of the console's frame.
        void Zoom(black::WeaponInstance& weapon, float previous, float& next, float frameShare) override;
        /// Lets the adaptive triggers feel the weapon's shot.
        ///
        /// @param weapon The local player's weapon in hand.
        /// @param interval The seconds before it may fire again.
        void Shot(const black::WeaponInstance& weapon, float interval) override;

        foundry::host::Input& input;           ///< bRunner's keyboard, mouse and controllers.
        ActiveDevice device;                   ///< Which device the player uses.
        DesktopKeys keys;                      ///< The keyboard's keys and the mouse's buttons.
        KeyboardSettings keyboardSettings;     ///< The keyboard and mouse's settings.
        ControllerSettings controllerSettings; ///< The controllers' settings.
        KeyboardMapping mapping;               ///< The keys bound to each action.
        KeyboardPad pad;                       ///< The keyboard and mouse as the first controller.
        DesktopWindow window;                  ///< The title's window as the keyboard and mouse reach the game.
        TriggerSettings triggerSettings;       ///< The adaptive triggers' settings.
        AdaptiveTriggers triggers;             ///< The DualSense's adaptive triggers.
        GyroSettings gyro;                     ///< The gyro's settings and motion.
        Bindings bindings;                     ///< The controller's button bindings.
        ControllerPorts ports;                 ///< The console's ports, the controllers' filter.
        interface::ControllerArtwork artwork;  ///< The buttons' names and glyphs.
        CameraInput camera;                    ///< The view as the input turns and aims it.
        MenuPointer pointer;                   ///< The mouse in the front end's menus.
        bool installed = false;                ///< Whether Install() ran, so the weapons' listener is taken back.
    };
}
