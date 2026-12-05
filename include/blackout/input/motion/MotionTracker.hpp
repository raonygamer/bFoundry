#pragma once

#include <blackout/Export.hpp>

#include <brunner/Input.hpp>

#include <array>
#include <cstdint>

namespace blackout::input
{
    // Degrees the view turns since it was last taken, left and down positive, and whether
    // its pitch recentres.
    struct CameraTurn
    {
        float Yaw = 0.f;
        float Pitch = 0.f;
        bool Recenter = false;
    };

    struct GyroOptions
    {
        // Which of the controller's turns turns the view across.
        enum class Axis
        {
            Yaw,
            Roll,
            // About the up the accelerometer finds.
            World
        };

        // What the gyro button does.
        enum class Mode
        {
            OffWhileHeld,
            OnWhileHeld,
            Toggle
        };

        enum class Use
        {
            Always,
            AimOnly
        };

        // One of brunner::ControllerEvent's extra buttons, or none.
        static constexpr std::int32_t NoButton = -1;

        bool Enabled = false;
        bool InvertPitch = false;
        bool InvertYaw = false;
        bool InvertRoll = false;
        Use Activation = Use::Always;
        // The gain while aimed, in percent.
        std::int32_t Precision = 100;
        // Degrees a second the gyro ignores.
        float DeadZone = 0.f;
        float Sensitivity = 2.f;
        Axis Rotation = Axis::Yaw;
        std::int32_t Button = NoButton;
        std::int32_t Recenter = NoButton;
        Mode ButtonMode = Mode::OffWhileHeld;
    };

    // The first controller whose gyroscope reports, its turns gathered into the view's:
    // the gyroscope's drift found while it rests or as calibrated, its tremor smoothed, and
    // gravity found from its accelerometer.
    class BLACKOUT_API MotionTracker
    {
    public:
        using Sample = std::array<float, 3>;

        void receive(std::uint32_t device, bool gyroscope, Sample value, std::uint64_t nanoseconds, float deadZone);
        void button(std::uint32_t device, std::int32_t extra, bool down);
        void disconnect(std::uint32_t device);
        // Finds the drift over the next still two seconds.
        void calibrate();

        bool calibrating() const noexcept
        {
            return m_Calibrating;
        }

        // The turn gathered since it was last taken, at nanoseconds, by options.
        CameraTurn take(const GyroOptions& options, std::uint64_t nanoseconds, bool aiming);

    private:
        struct BLACKOUT_API Spread
        {
            Sample Low = {};
            Sample High = {};
            bool Empty = true;

            void include(Sample value);
            float width() const;
        };

        struct RestWindow
        {
            Spread Angular;
            Spread Acceleration;
            Sample Sum = {};
            std::uint32_t Count = 0;
            float Seconds = 0.f;
        };

        void updateDrift(Sample rate, float seconds);
        void integrate(Sample radians, float seconds, float deadZone);

        Sample m_Gravity = {};
        Sample m_Drift = {};
        Sample m_Smoothed = {};
        RestWindow m_Rest;
        std::uint32_t m_Device = 0;
        std::uint32_t m_Held = 0;
        std::uint32_t m_Pressed = 0;
        std::uint64_t m_LastGyro = 0;
        std::uint64_t m_LastAccel = 0;
        std::uint64_t m_LastTake = 0;
        Sample m_World = {};
        float m_Yaw = 0.f;
        float m_Roll = 0.f;
        float m_Pitch = 0.f;
        bool m_Calibrating = false;
        bool m_Calibrated = false;
        bool m_ToggledOff = false;
    };
}
