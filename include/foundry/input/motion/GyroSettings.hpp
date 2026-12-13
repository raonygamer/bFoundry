#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/motion/MotionTracker.hpp>

#include <mutex>
#include <string>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    // The gyro's settings, in the settings' "gyro" section, and the motion it gathers from
    // the controllers' sensors while it aims. Thread-safe.
    class FOUNDRY_API GyroSettings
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

        explicit GyroSettings(Settings& store);

        // Whether the gyro aims, and so needs the sensors.
        bool IsEnabled() const;

        // Takes in a controller's event: its sensors' readings, its extra buttons, its
        // disconnection.
        void Receive(const runner::ControllerEvent& event);

        // The turn gathered since it was last taken.
        CameraTurn Take(std::uint64_t nanoseconds, bool aiming);

        std::string Value(Control control, std::int32_t step);
        void Reset();

    private:
        void Save();

        Settings& settings;
        mutable std::mutex mutex;
        GyroOptions options;
        MotionTracker motion;
    };
}
