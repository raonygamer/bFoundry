#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/Touchpad.hpp>

#include <foundry/host/Input.hpp>

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>

namespace foundry::input
{
    /// A change of the mouse's, as polled: the buttons that went down and up, as foundry::host::MouseButton bits, and
    /// whether it moved or its wheel turned.
    struct PointerPacket
    {
        std::uint32_t Down = 0;     ///< MouseButton bits newly pressed.
        std::uint32_t Up = 0;       ///< MouseButton bits newly released.
        bool MotionOrWheel = false; ///< Whether the pointer moved or the wheel turned.
    };

    /// Which the player uses: the keyboard and mouse, or a controller, and which of the host's controllers was
    /// used last. A controller's touchpad moves the system's pointer as a mouse would, so the mouse's buttons
    /// pressed while a finger is on one count as the controller's. Thread-safe.
    class FOUNDRY_API ActiveDevice
    {
    public:
        /// Selects keyboard and mouse input.
        ///
        /// @return True if the active device class changed.
        bool Desktop() noexcept
        {
            return Select(true);
        }

        /// Selects a pad on a new press or stick excursion so held controls cannot steal the mouse.
        ///
        /// @param pad Current report after trigger startup filtering.
        /// @param previous Last physical report on the same port.
        /// @return True when activity switches control to the pad.
        bool Observe(const foundry::host::ControllerPad& pad, const foundry::host::ControllerPad& previous) noexcept;

        /// Tracks the last controller, touch contacts and disconnections.
        ///
        /// @param event Event from the host device queue.
        /// @return True when a touch event switches input to the controller.
        bool Gamepad(const foundry::host::ControllerEvent& event);

        /// @param device Current controller connection.
        /// @param doubleTap Whether a second tap can have a separate meaning.
        /// @param focused Whether the application accepts controller input.
        /// @return The extra controls active at this poll.
        ButtonMask Extra(std::uint32_t device, bool doubleTap, bool focused);

        /// Suppresses button presses generated while a controller touchpad is active.
        ///
        /// @param packet Changes since the previous pointer poll.
        /// @return True for mouse motion, presses or unsuppressed releases outside touchpad use.
        bool Pointer(const PointerPacket& packet);

        /// Reads the last device selection.
        ///
        /// @return True for keyboard and mouse input.
        bool IsKeyboardActive() const noexcept
        {
            return keyboard.load(std::memory_order_relaxed);
        }

        /// Identifies the most recently used host pad.
        ///
        /// @return Device ID or zero when none is selected.
        std::uint32_t GetSelectedGamepad() const noexcept
        {
            return gamepad.load(std::memory_order_relaxed);
        }

        /// Identifies touchpad-generated clicks.
        ///
        /// @return Mask of mouse buttons to exclude from desktop bindings.
        std::uint32_t GetSuppressedButtons() const noexcept
        {
            return mouseButtons.load(std::memory_order_relaxed);
        }

    private:
        /// Records which device class drives prompts and controls.
        ///
        /// @param useKeyboard True for desktop, false for controller.
        /// @return True when switching classes.
        bool Select(bool useKeyboard) noexcept
        {
            return keyboard.load(std::memory_order_relaxed) != useKeyboard && keyboard.exchange(useKeyboard, std::memory_order_relaxed) != useKeyboard;
        }

        std::atomic<bool> keyboard = true;           ///< Whether desktop input is selected.
        std::atomic<std::uint32_t> gamepad = 0;      ///< Device ID retained across desktop activity.
        std::atomic<std::uint32_t> mouseButtons = 0; ///< Touchpad-generated button bits awaiting release.
        std::mutex pointerMutex;                     ///< Serializes pointer transitions with touch contacts.

        /// Auxiliary buttons and contacts belong to one connection, even while the active device changes.
        struct Surface
        {
            std::uint64_t Contacts = 0; ///< Currently touching fingers, bit zero for a mechanical press.
            Touchpad Pad;               ///< Gesture history.
        };

        std::map<std::uint32_t, Surface> contacts; ///< Live touch surfaces by device.
    };
}
