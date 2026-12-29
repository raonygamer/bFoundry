#pragma once

#include <foundry/input/controls/Chord.hpp>

#include <foundry/host/Input.hpp>

#include <array>
#include <chrono>

namespace foundry::input
{
    /// Per-connection contact tracking for a normalized two-finger controller surface.
    class FOUNDRY_API Touchpad
    {
    public:
        /// Monotonic host time, used for holds and taps when no new packet arrives.
        using Time = std::chrono::steady_clock::time_point;

        /// @param event Finger, surface click or rear button event for this controller.
        /// @param now Time the host drained this report.
        void Receive(const foundry::host::ControllerEvent& event, Time now) noexcept;
        /// @param now Current monotonic time.
        /// @param doubleTap Wait for a possible second contact before emitting a tap.
        /// @return Extra physical buttons and recognized gestures as one binding sample.
        ButtonMask Sample(Time now, bool doubleTap) noexcept;
        /// Cancels gesture recognition until the next fresh contact.
        void Cancel() noexcept;

        /// @return Whether a tap decision or finger is outstanding.
        bool Busy() const noexcept
        {
            return fingers || pending;
        }

    private:
        /// Position of a finger when placed on the surface.
        struct Point
        {
            float X = 0; ///< Fraction of width.
            float Y = 0; ///< Fraction of height.
        };

        /// @param gesture One recognized action.
        /// @param now Time of recognition.
        void Pulse(PadInput gesture, Time now) noexcept;
        /// @param position Last known point of the finger.
        /// @param finger Finger slot.
        /// @param now Time of this sample.
        void Move(Point position, unsigned finger, Time now) noexcept;

        std::array<Point, 2> origin = {}; ///< Contact origins.
        Point lastTap;                    ///< Position of the previous single tap.
        Time start = {};                  ///< Host time at the first contact.
        Time tap = {};                    ///< Last tap release.
        Time until = {};                  ///< Minimum exposure of a short impulse.
        std::uint64_t stamp = 0;          ///< Device timestamp at the first contact.
        std::uint64_t released = 0;       ///< Device timestamp at the last tap.
        ButtonMask buttons = 0;           ///< Reported auxiliary switches.
        ButtonMask pulse = 0;             ///< Most recent impulse.
        ButtonMask stroke = 0;            ///< Active swipe or stationary hold.
        unsigned fingers = 0;             ///< Contacts currently present.
        bool cancelled = false;           ///< Ignore the remainder of this touch.
        bool pending = false;             ///< First tap waiting for a double tap.
        bool second = false;              ///< Second tap candidate.
        bool pair = false;                ///< Two fingers overlapped.
        bool moved = false;               ///< Lost stationary tap eligibility.
        bool unseen = false;              ///< Guarantee at least one poll for a completed gesture.
    };
}
