#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/motion/MotionTracker.hpp>

#include <mutex>
#include <string>

namespace blackout
{
    class Settings;
}

namespace blackout::input
{
    // The gyro's settings, in the settings' "gyro" section, and the motion it gathers from
    // the controllers' sensors while it aims. Thread-safe.
    class BLACKOUT_API GyroSettings
    {
    public:
        enum class Control
        {
            Enabled,
            Sensitivity,
            Axis,
            Button,
            Mode,
            Recenter,
            Calibrate,
            Activation,
            Precision,
            InvertPitch,
            InvertYaw,
            InvertRoll,
            DeadZone
        };

        explicit GyroSettings(Settings& settings);

        // Whether the gyro aims, and so needs the sensors.
        bool enabled() const;

        // Takes in a controller's event: its sensors' readings, its extra buttons, its
        // disconnection.
        void receive(const brunner::ControllerEvent& event);

        // The turn gathered since it was last taken.
        CameraTurn take(std::uint64_t nanoseconds, bool aiming);

        std::string value(Control control, std::int32_t step);
        void reset();

    private:
        void save();

        Settings& m_Settings;
        mutable std::mutex m_Mutex;
        GyroOptions m_Options;
        MotionTracker m_Motion;
    };
}
