#include <foundry/input/dualsense/Touchpad.hpp>

#include <cmath>

namespace foundry::input
{
    namespace
    {
        using namespace std::chrono_literals;
        constexpr auto TapTime = 260ms;    ///< Maximum contact for a tap.
        constexpr auto RepeatTime = 250ms; ///< Interval between taps.
        constexpr auto HoldTime = 420ms;   ///< Minimum duration for a hold.
        constexpr auto PulseTime = 75ms;   ///< Keep taps visible between game polls.
        constexpr float Drift = .065f;     ///< Stationary contact tolerance.
        constexpr float Distance = .23f;   ///< Minimum directional stroke.
        constexpr float Dominance = 1.35f; ///< Ignore ambiguous diagonals.

        /// @param from First event timestamp.
        /// @param to Second event timestamp.
        /// @param fallback Host interval when the device clock resets.
        /// @return Elapsed contact time even when both reports arrive in one game frame.
        auto Duration(std::uint64_t from, std::uint64_t to, Touchpad::Time::duration fallback) noexcept
        {
            if (from && to >= from && to - from < 60'000'000'000ULL)
                return std::chrono::nanoseconds(to - from);
            return std::chrono::duration_cast<std::chrono::nanoseconds>(fallback);
        }
    }

    void Touchpad::Cancel() noexcept
    {
        cancelled = true;
        pending = second = unseen = false;
        stroke = pulse = 0;
    }

    void Touchpad::Pulse(PadInput gesture, Time now) noexcept
    {
        pulse = ButtonBit(gesture);
        until = now + PulseTime;
        unseen = true;
    }

    void Touchpad::Move(Point position, unsigned finger, Time now) noexcept
    {
        if (cancelled || stroke)
            return;
        const float dx = position.X - origin[finger].X;
        const float dy = position.Y - origin[finger].Y;
        moved |= dx * dx + dy * dy > Drift * Drift;
        if (!moved || pair)
            return;
        if (std::abs(dx) >= Distance && std::abs(dx) > std::abs(dy) * Dominance)
            Pulse(dx > 0 ? PadInput::Right : PadInput::Left, now);
        else if (std::abs(dy) >= Distance && std::abs(dy) > std::abs(dx) * Dominance)
            Pulse(dy > 0 ? PadInput::Down : PadInput::Up, now);
        else
            return;
        stroke = pulse;
    }

    void Touchpad::Receive(const foundry::host::ControllerEvent& event, Time now) noexcept
    {
        using Kind = foundry::host::ControllerEvent::Kind;
        if (event.Type == Kind::ExtraButton)
        {
            if (event.Value < 0 || event.Value > foundry::host::ControllerEvent::LeftPaddle2)
                return;
            const auto bit = ButtonBit(static_cast<int>(PadInput::Click) + event.Value);
            if (event.Down)
            {
                buttons |= bit;
                if (event.Value == foundry::host::ControllerEvent::Touchpad)
                    Cancel();
            }
            else
                buttons &= ~bit;
            return;
        }
        if (event.Type != Kind::Touch && event.Type != Kind::ReleaseTouch)
            return;
        if (event.Value < 0)
        {
            if (event.Type == Kind::Touch)
                Cancel();
            return;
        }
        if (static_cast<std::size_t>(event.Value) >= origin.size())
        {
            Cancel();
            return;
        }
        const auto finger = static_cast<unsigned>(event.Value);
        const auto bit = 1u << finger;
        const Point here = { event.Reading[0], event.Reading[1] };
        const bool valid = here.X >= 0 && here.X <= 1 && here.Y >= 0 && here.Y <= 1;
        if (event.Type == Kind::Touch && event.Down)
        {
            if (fingers & bit)
            {
                // A new down replaces a lost release in the bounded host queue.
                Cancel();
                fingers &= ~bit;
            }
            if (!fingers)
            {
                const float dx = here.X - lastTap.X;
                const float dy = here.Y - lastTap.Y;
                second = pending && Duration(released, event.Nanoseconds, now - tap) <= RepeatTime && dx * dx + dy * dy < .04f;
                if (pending && !second)
                    Pulse(PadInput::Tap, now);
                pending = false;
                pair = moved = false;
                cancelled = !valid || (buttons & ButtonBit(PadInput::Click));
                start = now;
                stamp = event.Nanoseconds;
                stroke = 0;
            }
            else
            {
                pair = true;
                if (!valid || stroke || moved)
                    Cancel();
            }
            origin[finger] = here;
            fingers |= bit;
            return;
        }
        if (!(fingers & bit))
            return;
        if (!valid)
            Cancel();
        else
            Move(here, finger, now);
        if (event.Type != Kind::ReleaseTouch)
            return;
        fingers &= ~bit;
        if (fingers)
            return;
        const auto duration = Duration(stamp, event.Nanoseconds, now - start);
        if (!cancelled && !stroke && !moved)
        {
            if (duration <= TapTime)
            {
                if (pair)
                    Pulse(PadInput::Pair, now);
                else if (second)
                    Pulse(PadInput::DoubleTap, now);
                else
                {
                    pending = true;
                    lastTap = here;
                    tap = now;
                    released = event.Nanoseconds;
                }
            }
            else if (!pair && duration >= HoldTime)
                Pulse(PadInput::Hold, now);
        }
        stroke = 0;
    }

    ButtonMask Touchpad::Sample(Time now, bool doubleTap) noexcept
    {
        if (pending && (!doubleTap || now - tap >= RepeatTime))
        {
            Pulse(PadInput::Tap, now);
            pending = false;
        }
        if (fingers && !cancelled && !moved && !pair && !stroke && now - start >= HoldTime)
            stroke = ButtonBit(PadInput::Hold);
        if (!unseen && now >= until)
            pulse = 0;
        unseen = false;
        return buttons | pulse | stroke;
    }
}
