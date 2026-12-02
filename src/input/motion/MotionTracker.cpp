#include "MotionTracker.hpp"
#include <algorithm>
#include <cmath>

namespace input
{
    namespace
    {
        using Sample = blackout::SensorReading;

        Sample add(Sample a, Sample b)
        {
            return { a.X + b.X, a.Y + b.Y, a.Z + b.Z };
        }

        Sample subtract(Sample a, Sample b)
        {
            return { a.X - b.X, a.Y - b.Y, a.Z - b.Z };
        }

        Sample scale(Sample a, float factor)
        {
            return { a.X * factor, a.Y * factor, a.Z * factor };
        }

        float dot(Sample a, Sample b)
        {
            return a.X * b.X + a.Y * b.Y + a.Z * b.Z;
        }

        float largest(Sample a)
        {
            return std::max({ std::abs(a.X), std::abs(a.Y), std::abs(a.Z) });
        }

        float interval(std::uint64_t& previous, std::uint64_t current)
        {
            const auto delta = previous && current > previous ? current - previous : 0;
            previous = current;
            return delta <= 50000000 ? float(delta) * 1e-9f : 0.f;
        }

        std::uint32_t buttonBit(blackout::AuxiliaryButton key)
        {
            return key > blackout::AuxiliaryButton::None && key <= blackout::AuxiliaryButton::LeftPaddle2 ? 1u << static_cast<unsigned>(key) : 0;
        }
    }

    void MotionTracker::Spread::include(Sample v)
    {
        if (Empty)
        {
            Low = High = v;
            Empty = false;
            return;
        }
        Low = { std::min(Low.X, v.X), std::min(Low.Y, v.Y), std::min(Low.Z, v.Z) };
        High = { std::max(High.X, v.X), std::max(High.Y, v.Y), std::max(High.Z, v.Z) };
    }

    float MotionTracker::Spread::width() const
    {
        return Empty ? 0.f : largest(subtract(High, Low));
    }

    void MotionTracker::updateDrift(Sample rate, float dt)
    {
        m_Rest.Angular.include(rate);
        m_Rest.Sum = add(m_Rest.Sum, rate);
        ++m_Rest.Count;
        m_Rest.Seconds += dt;
        if (m_Rest.Seconds < 2.f)
            return;
        const auto mean = scale(m_Rest.Sum, 1.f / float(m_Rest.Count));
        // A two-second still window distinguishes bias from intentional rotation.
        if (m_Rest.Angular.width() < 1.f && m_Rest.Acceleration.width() < .1f)
        {
            if (m_Calibrating)
            {
                m_Drift = mean;
                m_Calibrated = true;
                m_Calibrating = false;
            }
            else if (!m_Calibrated && largest(mean) < 1.5f)
                m_Drift = mean;
        }
        m_Rest = {};
    }

    void MotionTracker::integrate(Sample radians, float dt, float deadZone)
    {
        constexpr float degreesPerRadian = 57.2957795f;
        auto rate = scale(radians, degreesPerRadian);
        updateDrift(rate, dt);
        if (m_Calibrating)
            return;
        rate = subtract(rate, m_Drift);
        if (deadZone > 0)
        {
            const float speed = std::sqrt(dot(rate, rate));
            rate = speed > deadZone ? scale(rate, 1.f - deadZone / speed) : Sample{};
        }
        // Smooth hand tremor over 100 ms. Fast turns bypass the filter.
        const float fast = std::clamp(std::sqrt(dot(rate, rate)) / 5.f - 1.f, 0.f, 1.f);
        m_Smoothed = add(m_Smoothed, scale(subtract(scale(rate, 1.f - fast), m_Smoothed), dt / (.1f + dt)));
        rate = add(scale(rate, fast), m_Smoothed);
        const float length = std::sqrt(dot(m_Gravity, m_Gravity));
        const auto up = length < 1.f ? Sample{ 0, 1, 0 } : scale(m_Gravity, 1.f / length);
        m_Yaw += rate.Y * dt;
        m_Roll += rate.Z * dt;
        m_World = add(m_World, { rate.X * up.X * dt, rate.Y * up.Y * dt, rate.Z * up.Z * dt });
        m_Pitch -= rate.X * dt;
    }

    void MotionTracker::receive(std::uint32_t device, blackout::PadSensor sensor, Sample value, std::uint64_t ns, float deadZone)
    {
        if (!m_Device && sensor == blackout::PadSensor::AngularVelocity)
            m_Device = device;
        if (!m_Device || device != m_Device)
            return;
        if (sensor == blackout::PadSensor::AngularVelocity)
            integrate(value, interval(m_LastGyro, ns), deadZone);
        else
        {
            const bool first = !m_LastAccel;
            const float dt = interval(m_LastAccel, ns);
            m_Gravity = add(m_Gravity, scale(subtract(value, m_Gravity), first ? 1.f : dt / (.25f + dt)));
            m_Rest.Acceleration.include(value);
        }
    }

    void MotionTracker::button(std::uint32_t device, blackout::AuxiliaryButton key, bool down)
    {
        if (device != m_Device)
            return;
        const auto bit = buttonBit(key);
        if (down && !(m_Held & bit))
            m_Pressed |= bit;
        m_Held = down ? m_Held | bit : m_Held & ~bit;
    }

    void MotionTracker::disconnect(std::uint32_t device)
    {
        if (device == m_Device)
            *this = {};
    }

    void MotionTracker::calibrate()
    {
        if (m_Device)
        {
            m_Calibrating = true;
            m_Rest = {};
        }
    }

    blackout::CameraTurn MotionTracker::take(const GyroOptions& options, std::uint64_t ns, bool aiming)
    {
        const bool stale = !m_LastTake || ns - m_LastTake > 100000000;
        m_LastTake = ns;
        if (stale)
            m_Pressed = 0;
        const auto bit = buttonBit(options.Button);
        bool on = true;
        if (bit)
        {
            const bool held = m_Held & bit;
            switch (options.ButtonMode)
            {
            case GyroOptions::Mode::OnWhileHeld:
                on = held;
                break;
            case GyroOptions::Mode::OffWhileHeld:
                on = !held;
                break;
            case GyroOptions::Mode::Toggle:
                if (m_Pressed & bit)
                    m_ToggledOff = !m_ToggledOff;
                on = !m_ToggledOff;
                break;
            }
        }
        blackout::CameraTurn result{};
        if (!stale && on && options.Enabled && (options.Activation == GyroOptions::Use::Always || aiming))
        {
            const Sample sign{ options.InvertPitch ? -1.f : 1.f, options.InvertYaw ? -1.f : 1.f, options.InvertRoll ? -1.f : 1.f };
            float yaw = m_Yaw * sign.Y;
            if (options.Rotation == GyroOptions::Axis::Roll)
                yaw = m_Roll * sign.Z;
            if (options.Rotation == GyroOptions::Axis::World)
                yaw = dot(m_World, sign);
            const float gain = options.Sensitivity * (aiming ? options.Precision * .01f : 1.f);
            result.Yaw = yaw * gain;
            result.Pitch = m_Pitch * sign.X * gain;
        }
        result.Recenter = options.Enabled && !stale && (m_Pressed & buttonBit(options.Recenter));
        m_World = {};
        m_Yaw = m_Roll = m_Pitch = 0.f;
        m_Pressed = 0;
        return result;
    }
}
