#pragma once

#include <foundry/input/desktop/DesktopKeys.hpp>

#include <array>
#include <bit>
#include <bitset>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

namespace foundry::input
{
    /// Physical desktop inputs in one poll.
    using KeyMask = std::bitset<keys::Alt + 1>;
    /// Physical pad buttons and gestures before mapping into the console's sixteen actions.
    using ButtonMask = std::uint32_t;
    /// Most simultaneous controls accepted for a single binding.
    inline constexpr unsigned ChordLimit = 3;

    /// The console's sixteen inputs come first, followed by foundry::host::ControllerEvent::Extra, then gestures.
    enum class PadInput : unsigned
    {
        Click = 16, ///< Mechanical touchpad click.
        Misc,       ///< Controller-specific auxiliary button.
        RightRear,  ///< First right paddle.
        LeftRear,   ///< First left paddle.
        RightLower, ///< Second right paddle.
        LeftLower,  ///< Second left paddle.
        Tap,        ///< Brief stationary touch.
        DoubleTap,  ///< Two close successive taps.
        Hold,       ///< Stationary touch held down.
        Up,         ///< Upward stroke.
        Down,       ///< Downward stroke.
        Left,       ///< Leftward stroke.
        Right,      ///< Rightward stroke.
        Pair,       ///< Two fingers tapping together.
        Count       ///< End of the assignable range.
    };

    /// @param button Physical index, including extra buttons.
    /// @return The corresponding bit or zero for an invalid input.
    constexpr ButtonMask ButtonBit(int button) noexcept
    {
        return button >= 0 && button < static_cast<int>(PadInput::Count) ? 1u << button : 0;
    }

    /// @param button Extra button or touch gesture.
    /// @return The corresponding bit.
    constexpr ButtonMask ButtonBit(PadInput button) noexcept
    {
        return ButtonBit(static_cast<int>(button));
    }

    /// All valid bits in a saved physical assignment.
    inline constexpr ButtonMask AllButtons = (1u << static_cast<unsigned>(PadInput::Count)) - 1;
    /// Gestures are mutually exclusive on one surface.
    inline constexpr ButtonMask Gestures = AllButtons & ~(ButtonBit(PadInput::Tap) - 1);

    /// @param mask Saved or captured button set.
    /// @return Whether this can be one binding, including an empty assignment.
    constexpr bool ValidButtons(ButtonMask mask) noexcept
    {
        return !(mask & ~AllButtons) && std::popcount(mask) <= static_cast<int>(ChordLimit) &&
               std::popcount(mask & Gestures) <= 1 && (!(mask & Gestures) || !(mask & ButtonBit(PadInput::Click)));
    }

    /// A single simultaneous keyboard or mouse assignment, stored separately from alternative bindings.
    struct FOUNDRY_API KeyChord
    {
        std::array<KeyCode, ChordLimit> Parts = {}; ///< Capture order, zero terminated unless full.

        /// @param text A plus-separated list of desktop key names.
        /// @return The chord or an empty assignment if any member is invalid.
        static KeyChord Parse(std::string_view text) noexcept;
        /// @param labels Keyboard layout used for display, null for persistent names.
        /// @return A plus-separated list of the members.
        std::string Text(const DesktopKeys* labels = nullptr) const;
        /// @return Set of participating inputs, empty for a malformed chord.
        KeyMask Mask() const noexcept;
        /// @return Number of members.
        unsigned Size() const noexcept;
        /// @return Whether any member is a mouse button or scroll direction.
        bool HasMouse() const noexcept;
    };

    /// One capture in the keyboard settings. The next input cannot inherit the activation key.
    class FOUNDRY_API KeyCapture
    {
    public:
        /// @param keys Physical controls held right now.
        /// @return True on completion, including cancellation or overflow.
        bool Update(const KeyMask& keys) noexcept;

        /// @return Peak simultaneous inputs. Empty on cancellation.
        KeyChord GetChord() const noexcept
        {
            return chord;
        }

        /// @return Whether too many controls were pressed.
        bool Overflow() const noexcept
        {
            return overflow;
        }

    private:
        bool armed = false;     ///< Wait for release of the initiating press.
        bool overflow = false;  ///< Invalid input must not silently bind a subset.
        bool cancelled = false; ///< Escape was held.
        KeyChord chord;         ///< Combination before the first member was released.
    };

    /// Captures one physical combination on a single controller, after the initiating press lifts.
    class FOUNDRY_API ButtonCapture
    {
    public:
        /// @param device Physical connection, zero if disconnected.
        /// @param down Buttons and gestures currently held.
        /// @param cancel External cancellation such as Escape.
        /// @param now Sample time for a long Back press.
        /// @return Whether capture has ended, including cancellation and invalid combinations.
        bool Update(std::uint32_t device, ButtonMask down, bool cancel, std::chrono::steady_clock::time_point now) noexcept;

        /// @return Combination being shown, zero when cancelled or invalid.
        ButtonMask GetButtons() const noexcept
        {
            return chord;
        }

        /// @return Whether the combination is impossible or exceeded the allowed size.
        bool Invalid() const noexcept
        {
            return invalid;
        }

    private:
        std::uint32_t connection = 0;                ///< Device that armed this capture.
        ButtonMask chord = 0;                        ///< Largest accepted combination.
        bool invalid = false;                        ///< Additional controls invalidated the candidate.
        bool cancelled = false;                      ///< Wait for release before resuming navigation.
        std::chrono::steady_clock::time_point began; ///< Beginning of a stand-alone Back press.
    };
}
