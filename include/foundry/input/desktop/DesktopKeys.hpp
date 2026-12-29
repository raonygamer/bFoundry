#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <bitset>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::host
{
    class Input;
}

namespace foundry::input
{
    class ActiveDevice;

    /// A key a binding names: a keyboard key's USB HID usage, below MouseKeys, then the mouse's buttons and
    /// wheel, then the modifiers on either side.
    using KeyCode = std::uint32_t;

    /// Physical USB positions and synthetic mouse and modifier codes used by bindings.
    namespace keys
    {
        constexpr KeyCode A = 0x04;            ///< US position for moving left in free flight.
        constexpr KeyCode D = 0x07;            ///< US position for moving right in free flight.
        constexpr KeyCode S = 0x16;            ///< US position for moving backward in free flight.
        constexpr KeyCode W = 0x1A;            ///< US position for moving forward in free flight.
        constexpr KeyCode Enter = 0x28;        ///< Main return key used to confirm a menu choice.
        constexpr KeyCode Escape = 0x29;       ///< Cancels capture and backs out of menus.
        constexpr KeyCode Backspace = 0x2A;    ///< Menu back key outside text entry.
        constexpr KeyCode Space = 0x2C;        ///< Alternative menu confirm and free camera ascent.
        constexpr KeyCode F2 = 0x3B;           ///< Toggle the frame counter.
        constexpr KeyCode F3 = 0x3C;           ///< Toggle frame statistics.
        constexpr KeyCode F4 = 0x3D;           ///< Toggle input between the tools and the running game.
        constexpr KeyCode F5 = 0x3E;           ///< Continue all debugger-paused threads.
        constexpr KeyCode F6 = 0x3F;           ///< Request an instruction stop.
        constexpr KeyCode F10 = 0x43;          ///< Step over a guest call.
        constexpr KeyCode F11 = 0x44;          ///< Step into, or with Shift out of, a guest call.
        constexpr KeyCode F7 = 0x40;           ///< Debug overlay toggle.
        constexpr KeyCode F8 = 0x41;           ///< Log console toggle.
        constexpr KeyCode F9 = 0x42;           ///< Log notification toggle.
        constexpr KeyCode Delete = 0x4C;       ///< Clears a binding without activating its menu action.
        constexpr KeyCode Right = 0x4F;        ///< D-pad right in menus.
        constexpr KeyCode Left = 0x50;         ///< D-pad left in menus.
        constexpr KeyCode Down = 0x51;         ///< D-pad down in menus.
        constexpr KeyCode Up = 0x52;           ///< D-pad up in menus.
        constexpr KeyCode LeftControl = 0xE0;  ///< Left Ctrl position used to descend in free flight.
        constexpr KeyCode LeftShift = 0xE1;    ///< Left Shift position used to boost flight speed.
        constexpr KeyCode LeftAlt = 0xE2;      ///< Alt position to the left of Space.
        constexpr KeyCode RightControl = 0xE4; ///< Right Ctrl position for side-specific bindings.
        constexpr KeyCode RightShift = 0xE5;   ///< Right Shift position for side-specific bindings.
        constexpr KeyCode RightAlt = 0xE6;     ///< Right Alt or AltGr position.

        /// The mouse's buttons, in foundry::host::MouseButton's order, from here.
        constexpr KeyCode MouseKeys = 0x200;
        constexpr KeyCode LeftButton = MouseKeys;        ///< Primary mouse click.
        constexpr KeyCode MiddleButton = MouseKeys + 1;  ///< Mouse wheel click.
        constexpr KeyCode RightButton = MouseKeys + 2;   ///< Secondary mouse click, used for menu back.
        constexpr KeyCode BackButton = MouseKeys + 3;    ///< First auxiliary mouse button.
        constexpr KeyCode ForwardButton = MouseKeys + 4; ///< Second auxiliary mouse button.
        /// Wheel tap away from the user.
        constexpr KeyCode WheelUp = MouseKeys + 0x10;
        constexpr KeyCode WheelDown = MouseKeys + 0x11; ///< Wheel tap toward the user.
        /// Accepts either Shift position.
        constexpr KeyCode Shift = MouseKeys + 0x20;
        constexpr KeyCode Control = MouseKeys + 0x21; ///< Accepts either Ctrl position.
        constexpr KeyCode Alt = MouseKeys + 0x22;     ///< Accepts either Alt position.
    }

    /// The keyboard's keys and the mouse's buttons and wheel, by the names bindings give them, held as bRunner
    /// reads them. Keys are bound by where they sit, named as on a US keyboard, and labelled as the user's layout
    /// prints them. Thread-safe.
    class FOUNDRY_API DesktopKeys
    {
    public:
        /// Connects physical key queries to the active device tracker.
        ///
        /// @param hostInput Borrowed host keyboard and mouse state.
        /// @param activeDevice Tracker supplying touchpad button suppression.
        DesktopKeys(foundry::host::Input& hostInput, const ActiveDevice& activeDevice) noexcept;

        /// Resolves a binding name without regard to case.
        ///
        /// @param name Name as stored in settings.
        /// @return Physical or synthetic code, zero for an unknown name.
        static KeyCode Code(std::string_view name) noexcept;
        /// Finds the stable name used in settings.
        ///
        /// @param key Binding code to inspect.
        /// @return Static binding name, empty for an unknown code.
        static std::string_view Name(KeyCode key) noexcept;
        /// Tests the synthetic mouse range.
        ///
        /// @param key Binding code to inspect.
        /// @return True for a mouse button or either wheel direction.
        static bool IsMouse(KeyCode key) noexcept;

        /// Tests the short-lived scroll controls.
        ///
        /// @param key Binding code to inspect.
        /// @return True for either wheel direction.
        static bool IsWheel(KeyCode key) noexcept
        {
            return key == keys::WheelUp || key == keys::WheelDown;
        }

        /// Resolves a key against the user's keyboard layout.
        ///
        /// @param key Binding code to inspect.
        /// @return Printable label or its US binding name, empty for an unknown key.
        std::string Label(KeyCode key) const;

        /// Samples physical or synthesized input.
        ///
        /// @param key Binding code to inspect.
        /// @return True while held or during a wheel tap, excluding suppressed touchpad clicks.
        bool Held(KeyCode key) const noexcept;

        /// Searches the binding table in order.
        ///
        /// @return First held code or zero.
        KeyCode GetPressed() const noexcept;

        /// @return All pressed controls for a binding capture, with one code per modifier.
        std::bitset<keys::Alt + 1> GetCombination() const noexcept;

        /// Starts a short tap in the reported direction.
        ///
        /// @param notch Signed count of notches, positive away from the user and zero to ignore.
        void TurnWheel(std::int32_t notch) noexcept;

    private:
        /// Monotonic time base for short wheel presses.
        using Clock = std::chrono::steady_clock;

        foundry::host::Input& input; ///< Host keyboard layout and physical input state.
        const ActiveDevice& device;  ///< Source of suppressed mouse button bits.
        /// When the wheel last turned up and down.
        std::array<std::atomic<Clock::rep>, 2> notches = {};
    };
}
