#pragma once
#include <blackout/ControllerMotion.hpp>

namespace input
{
    struct GyroOptions
    {
        enum class Axis
        {
            Yaw,
            Roll,
            World
        };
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
        bool Enabled{}, InvertPitch{}, InvertYaw{}, InvertRoll{};
        Use Activation{};
        int Precision{ 100 };
        float DeadZone{};
        float Sensitivity{ 2.f };
        Axis Rotation{ Axis::Yaw };
        blackout::AuxiliaryButton Button{}, Recenter{};
        Mode ButtonMode{};
    };

    class MotionTracker
    {
        using Sample = blackout::SensorReading;

    public:
        void receive(std::uint32_t device, blackout::PadSensor sensor, Sample value, std::uint64_t ns, float deadZone = 0);
        void button(std::uint32_t device, blackout::AuxiliaryButton key, bool down);
        void disconnect(std::uint32_t device);
        void calibrate();

        bool calibrating() const
        {
            return m_Calibrating;
        }

        blackout::CameraTurn take(const GyroOptions& options, std::uint64_t ns, bool aiming = false);

    private:
        struct Spread
        {
            Sample Low{}, High{};
            bool Empty{ true };
            void include(Sample value);
            float width() const;
        };

        struct RestWindow
        {
            Spread Angular, Acceleration;
            Sample Sum{};
            unsigned Count{};
            float Seconds{};
        };

        void updateDrift(Sample rate, float dt);
        void integrate(Sample radians, float dt, float deadZone);
        Sample m_Gravity{}, m_Drift{}, m_Smoothed{};
        RestWindow m_Rest;
        std::uint32_t m_Device{}, m_Held{}, m_Pressed{};
        std::uint64_t m_LastGyro{}, m_LastAccel{}, m_LastTake{};
        Sample m_World{};
        float m_Yaw{}, m_Roll{}, m_Pitch{};
        bool m_Calibrating{}, m_Calibrated{}, m_ToggledOff{};
    };
}
