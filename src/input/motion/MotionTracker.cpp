#include <foundry/input/motion/MotionTracker.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::input
{
    namespace
    {
        /// Three components in controller coordinates.
        using Sample = MotionTracker::Sample;

        /// Combines two sensor vectors.
        ///
        /// @param a First vector.
        /// @param b Contribution to add.
        /// @return Componentwise sum.
        Sample Add(Sample a, Sample b)
        {
            return { a[0] + b[0], a[1] + b[1], a[2] + b[2] };
        }

        /// Removes a vector contribution.
        ///
        /// @param a Input sample.
        /// @param b Correction to subtract.
        /// @return Componentwise difference.
        Sample Subtract(Sample a, Sample b)
        {
            return { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
        }

        /// Applies one gain to all axes.
        ///
        /// @param a Input sample.
        /// @param factor Common multiplier.
        /// @return Scaled vector.
        Sample Scale(Sample a, float factor)
        {
            return { a[0] * factor, a[1] * factor, a[2] * factor };
        }

        /// Projects two readings onto one another.
        ///
        /// @param a First three-axis sample.
        /// @param b Second three-axis sample.
        /// @return Scalar product.
        float Dot(Sample a, Sample b)
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        /// Measures the strongest component.
        ///
        /// @param a Input sample.
        /// @return Largest absolute value across axes.
        float Largest(Sample a)
        {
            return std::max({ std::abs(a[0]), std::abs(a[1]), std::abs(a[2]) });
        }

        /// Computes elapsed sensor time without integrating stale motion.
        ///
        /// @param previous Previous nanoseconds replaced with @p current.
        /// @param current Current timestamp in nanoseconds.
        /// @return Seconds since the previous sample, zero on first use, nonincreasing time or gaps over 50 ms.
        float Interval(std::uint64_t& previous, std::uint64_t current)
        {
            const std::uint64_t delta = previous != 0 && current > previous ? current - previous : 0;
            previous = current;
            return delta <= 50'000'000 ? static_cast<float>(delta) * 1e-9f : 0.f;
        }

        /// Selects one extra controller button.
        ///
        /// @param extra Extra button index.
        /// @return Single-bit mask or zero for a negative or out-of-range index.
        std::uint32_t ButtonBit(std::int32_t extra)
        {
            return extra >= 0 && extra < 32 ? 1u << extra : 0;
        }
    }

    void MotionTracker::Spread::Include(Sample value)
    {
        if (Empty)
        {
            Low = value;
            High = value;
            Empty = false;
            return;
        }
        for (std::size_t i = 0; i < value.size(); i++)
        {
            Low[i] = std::min(Low[i], value[i]);
            High[i] = std::max(High[i], value[i]);
        }
    }

    float MotionTracker::Spread::GetWidth() const
    {
        return Empty ? 0.f : Largest(Subtract(High, Low));
    }

    void MotionTracker::UpdateDrift(Sample rate, float seconds)
    {
        rest.Angular.Include(rate);
        rest.Sum = Add(rest.Sum, rate);
        rest.Count++;
        rest.Seconds += seconds;
        if (rest.Seconds < 2.f)
        {
            return;
        }
        const Sample mean = Scale(rest.Sum, 1.f / static_cast<float>(rest.Count));
        // Two still seconds tell the gyroscope's drift from a turn.
        if (rest.Angular.GetWidth() < 1.f && rest.Acceleration.GetWidth() < .1f)
        {
            if (calibrating)
            {
                drift = mean;
                calibrated = true;
                calibrating = false;
            }
            else if (!calibrated && Largest(mean) < 1.5f)
            {
                drift = mean;
            }
        }
        rest = {};
    }

    void MotionTracker::Integrate(Sample radians, float seconds, float deadZone)
    {
        constexpr float DegreesPerRadian = 57.2957795f;
        Sample rate = Scale(radians, DegreesPerRadian);
        UpdateDrift(rate, seconds);
        if (calibrating)
        {
            return;
        }
        rate = Subtract(rate, drift);
        if (deadZone > 0.f)
        {
            const float speed = std::sqrt(Dot(rate, rate));
            rate = speed > deadZone ? Scale(rate, 1.f - deadZone / speed) : Sample{};
        }
        // The hand's tremor smoothed over 100 ms; fast turns pass as they are.
        const float fast = std::clamp(std::sqrt(Dot(rate, rate)) / 5.f - 1.f, 0.f, 1.f);
        smoothed = Add(smoothed, Scale(Subtract(Scale(rate, 1.f - fast), smoothed), seconds / (.1f + seconds)));
        rate = Add(Scale(rate, fast), smoothed);
        const float length = std::sqrt(Dot(gravity, gravity));
        const Sample up = length < 1.f ? Sample{ 0.f, 1.f, 0.f } : Scale(gravity, 1.f / length);
        yaw += rate[1] * seconds;
        roll += rate[2] * seconds;
        world = Add(world, { rate[0] * up[0] * seconds, rate[1] * up[1] * seconds, rate[2] * up[2] * seconds });
        pitch -= rate[0] * seconds;
    }

    void MotionTracker::Receive(std::uint32_t controller, bool gyroscope, Sample value, std::uint64_t nanoseconds, float deadZone)
    {
        if (device == 0 && gyroscope)
        {
            device = controller;
        }
        if (device == 0 || controller != device)
        {
            return;
        }
        if (gyroscope)
        {
            Integrate(value, Interval(lastGyro, nanoseconds), deadZone);
            return;
        }
        const bool first = lastAccel == 0;
        const float seconds = Interval(lastAccel, nanoseconds);
        gravity = Add(gravity, Scale(Subtract(value, gravity), first ? 1.f : seconds / (.25f + seconds)));
        rest.Acceleration.Include(value);
    }

    void MotionTracker::Button(std::uint32_t controller, std::int32_t extra, bool down)
    {
        if (controller != device)
        {
            return;
        }
        const std::uint32_t bit = ButtonBit(extra);
        if (down && (held & bit) == 0)
        {
            pressed |= bit;
        }
        held = down ? held | bit : held & ~bit;
    }

    void MotionTracker::Disconnect(std::uint32_t controller)
    {
        if (controller == device)
        {
            *this = {};
        }
    }

    void MotionTracker::Calibrate()
    {
        if (device != 0)
        {
            calibrating = true;
            rest = {};
        }
    }

    CameraTurn MotionTracker::Take(const GyroOptions& options, std::uint64_t nanoseconds, bool aiming)
    {
        const bool stale = lastTake == 0 || nanoseconds - lastTake > 100'000'000;
        lastTake = nanoseconds;
        if (stale)
        {
            pressed = 0;
        }
        const std::uint32_t bit = ButtonBit(options.Button);
        bool on = true;
        if (bit != 0)
        {
            const bool buttonHeld = (held & bit) != 0;
            switch (options.ButtonMode)
            {
            case GyroOptions::Mode::OnWhileHeld:
                on = buttonHeld;
                break;
            case GyroOptions::Mode::OffWhileHeld:
                on = !buttonHeld;
                break;
            case GyroOptions::Mode::Toggle:
                if ((pressed & bit) != 0)
                {
                    toggledOff = !toggledOff;
                }
                on = !toggledOff;
                break;
            }
        }
        CameraTurn result;
        if (!stale && on && options.Enabled && (options.Activation == GyroOptions::Use::Always || aiming))
        {
            const Sample sign = { options.InvertPitch ? -1.f : 1.f, options.InvertYaw ? -1.f : 1.f, options.InvertRoll ? -1.f : 1.f };
            float yawAngle = yaw * sign[1];
            if (options.Rotation == GyroOptions::Axis::Roll)
            {
                yawAngle = roll * sign[2];
            }
            if (options.Rotation == GyroOptions::Axis::World)
            {
                yawAngle = Dot(world, sign);
            }
            const float gain = options.Sensitivity * (aiming ? static_cast<float>(options.Precision) * .01f : 1.f);
            result.Yaw = yawAngle * gain;
            result.Pitch = pitch * sign[0] * gain;
        }
        result.Recenter = options.Enabled && !stale && (pressed & ButtonBit(options.Recenter)) != 0;
        world = {};
        yaw = 0.f;
        roll = 0.f;
        pitch = 0.f;
        pressed = 0;
        return result;
    }
}
