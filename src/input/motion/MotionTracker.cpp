#include <blackout/input/motion/MotionTracker.hpp>

#include <algorithm>
#include <cmath>

namespace blackout::input
{
    namespace
    {
        using Sample = MotionTracker::Sample;

        Sample add(Sample a, Sample b)
        {
            return { a[0] + b[0], a[1] + b[1], a[2] + b[2] };
        }

        Sample subtract(Sample a, Sample b)
        {
            return { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
        }

        Sample scale(Sample a, float factor)
        {
            return { a[0] * factor, a[1] * factor, a[2] * factor };
        }

        float dot(Sample a, Sample b)
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        float largest(Sample a)
        {
            return std::max({ std::abs(a[0]), std::abs(a[1]), std::abs(a[2]) });
        }

        // The seconds since previous, which becomes current; none after a gap of 50 ms.
        float interval(std::uint64_t& previous, std::uint64_t current)
        {
            const std::uint64_t delta = previous != 0 && current > previous ? current - previous : 0;
            previous = current;
            return delta <= 50'000'000 ? static_cast<float>(delta) * 1e-9f : 0.f;
        }

        std::uint32_t buttonBit(std::int32_t extra)
        {
            return extra >= 0 && extra < 32 ? 1u << extra : 0;
        }
    }

    void MotionTracker::Spread::include(Sample value)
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

    float MotionTracker::Spread::width() const
    {
        return Empty ? 0.f : largest(subtract(High, Low));
    }

    void MotionTracker::updateDrift(Sample rate, float seconds)
    {
        m_Rest.Angular.include(rate);
        m_Rest.Sum = add(m_Rest.Sum, rate);
        m_Rest.Count++;
        m_Rest.Seconds += seconds;
        if (m_Rest.Seconds < 2.f)
        {
            return;
        }
        const Sample mean = scale(m_Rest.Sum, 1.f / static_cast<float>(m_Rest.Count));
        // Two still seconds tell the gyroscope's drift from a turn.
        if (m_Rest.Angular.width() < 1.f && m_Rest.Acceleration.width() < .1f)
        {
            if (m_Calibrating)
            {
                m_Drift = mean;
                m_Calibrated = true;
                m_Calibrating = false;
            }
            else if (!m_Calibrated && largest(mean) < 1.5f)
            {
                m_Drift = mean;
            }
        }
        m_Rest = {};
    }

    void MotionTracker::integrate(Sample radians, float seconds, float deadZone)
    {
        constexpr float DegreesPerRadian = 57.2957795f;
        Sample rate = scale(radians, DegreesPerRadian);
        updateDrift(rate, seconds);
        if (m_Calibrating)
        {
            return;
        }
        rate = subtract(rate, m_Drift);
        if (deadZone > 0.f)
        {
            const float speed = std::sqrt(dot(rate, rate));
            rate = speed > deadZone ? scale(rate, 1.f - deadZone / speed) : Sample{};
        }
        // The hand's tremor smoothed over 100 ms; fast turns pass as they are.
        const float fast = std::clamp(std::sqrt(dot(rate, rate)) / 5.f - 1.f, 0.f, 1.f);
        m_Smoothed = add(m_Smoothed, scale(subtract(scale(rate, 1.f - fast), m_Smoothed), seconds / (.1f + seconds)));
        rate = add(scale(rate, fast), m_Smoothed);
        const float length = std::sqrt(dot(m_Gravity, m_Gravity));
        const Sample up = length < 1.f ? Sample{ 0.f, 1.f, 0.f } : scale(m_Gravity, 1.f / length);
        m_Yaw += rate[1] * seconds;
        m_Roll += rate[2] * seconds;
        m_World = add(m_World, { rate[0] * up[0] * seconds, rate[1] * up[1] * seconds, rate[2] * up[2] * seconds });
        m_Pitch -= rate[0] * seconds;
    }

    void MotionTracker::receive(std::uint32_t device, bool gyroscope, Sample value, std::uint64_t nanoseconds, float deadZone)
    {
        if (m_Device == 0 && gyroscope)
        {
            m_Device = device;
        }
        if (m_Device == 0 || device != m_Device)
        {
            return;
        }
        if (gyroscope)
        {
            integrate(value, interval(m_LastGyro, nanoseconds), deadZone);
            return;
        }
        const bool first = m_LastAccel == 0;
        const float seconds = interval(m_LastAccel, nanoseconds);
        m_Gravity = add(m_Gravity, scale(subtract(value, m_Gravity), first ? 1.f : seconds / (.25f + seconds)));
        m_Rest.Acceleration.include(value);
    }

    void MotionTracker::button(std::uint32_t device, std::int32_t extra, bool down)
    {
        if (device != m_Device)
        {
            return;
        }
        const std::uint32_t bit = buttonBit(extra);
        if (down && (m_Held & bit) == 0)
        {
            m_Pressed |= bit;
        }
        m_Held = down ? m_Held | bit : m_Held & ~bit;
    }

    void MotionTracker::disconnect(std::uint32_t device)
    {
        if (device == m_Device)
        {
            *this = {};
        }
    }

    void MotionTracker::calibrate()
    {
        if (m_Device != 0)
        {
            m_Calibrating = true;
            m_Rest = {};
        }
    }

    CameraTurn MotionTracker::take(const GyroOptions& options, std::uint64_t nanoseconds, bool aiming)
    {
        const bool stale = m_LastTake == 0 || nanoseconds - m_LastTake > 100'000'000;
        m_LastTake = nanoseconds;
        if (stale)
        {
            m_Pressed = 0;
        }
        const std::uint32_t bit = buttonBit(options.Button);
        bool on = true;
        if (bit != 0)
        {
            const bool held = (m_Held & bit) != 0;
            switch (options.ButtonMode)
            {
            case GyroOptions::Mode::OnWhileHeld:
                on = held;
                break;
            case GyroOptions::Mode::OffWhileHeld:
                on = !held;
                break;
            case GyroOptions::Mode::Toggle:
                if ((m_Pressed & bit) != 0)
                {
                    m_ToggledOff = !m_ToggledOff;
                }
                on = !m_ToggledOff;
                break;
            }
        }
        CameraTurn result;
        if (!stale && on && options.Enabled && (options.Activation == GyroOptions::Use::Always || aiming))
        {
            const Sample sign = { options.InvertPitch ? -1.f : 1.f, options.InvertYaw ? -1.f : 1.f, options.InvertRoll ? -1.f : 1.f };
            float yaw = m_Yaw * sign[1];
            if (options.Rotation == GyroOptions::Axis::Roll)
            {
                yaw = m_Roll * sign[2];
            }
            if (options.Rotation == GyroOptions::Axis::World)
            {
                yaw = dot(m_World, sign);
            }
            const float gain = options.Sensitivity * (aiming ? static_cast<float>(options.Precision) * .01f : 1.f);
            result.Yaw = yaw * gain;
            result.Pitch = m_Pitch * sign[0] * gain;
        }
        result.Recenter = options.Enabled && !stale && (m_Pressed & buttonBit(options.Recenter)) != 0;
        m_World = {};
        m_Yaw = 0.f;
        m_Roll = 0.f;
        m_Pitch = 0.f;
        m_Pressed = 0;
        return result;
    }
}
