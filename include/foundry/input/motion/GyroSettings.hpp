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
    /// The gyro's settings, in the settings' "gyro" section, and the motion it gathers from the controllers'
    /// sensors while it aims. Thread-safe.
    class FOUNDRY_API GyroSettings
    {
    public:
        /// Editable gyro options and the calibration action.
        enum class Control
        {
            Enabled,     ///< Use controller motion for view rotation.
            Sensitivity, ///< Gain applied to measured rotation.
            Axis,        ///< Select yaw, roll or a gravity-relative horizontal axis.
            Button,      ///< Extra controller button controlling motion.
            Mode,        ///< Hold or toggle behavior of the chosen button.
            Recenter,    ///< Extra button for leveling the view.
            Calibrate,   ///< Begin stationary bias measurement.
            Activation,  ///< Restrict motion to aiming or allow it throughout play.
            Precision,   ///< Percentage gain during aiming.
            InvertPitch, ///< Reverse measured vertical rotation.
            InvertYaw,   ///< Reverse yaw contribution.
            InvertRoll,  ///< Reverse roll contribution.
            DeadZone     ///< Angular speed ignored in degrees per second.
        };

        /// Reads and normalizes the gyro section.
        ///
        /// @param store Runtime settings document retained for updates.
        explicit GyroSettings(Settings& store);

        /// Checks whether host sensors are needed.
        ///
        /// @return True when motion aiming is enabled.
        bool IsEnabled() const;

        /// Routes sensor readings, extra button changes and disconnections to the tracker.
        ///
        /// @param event Host controller event. Readings are ignored while disabled.
        void Receive(const foundry::host::ControllerEvent& event);

        /// Consumes motion gathered since the previous camera update.
        ///
        /// @param nanoseconds Monotonic time in nanoseconds.
        /// @param aiming Whether the player is aiming.
        /// @return Turn and recenter request allowed by the current settings.
        CameraTurn Take(std::uint64_t nanoseconds, bool aiming);

        /// Formats or adjusts one gyro option, starting calibration on a nonzero calibration step.
        ///
        /// @param control Setting to display or change.
        /// @param step Signed number of positions to move, zero to read without stepping.
        /// @return Current menu text including calibration status.
        std::string Value(Control control, std::int32_t step);
        /// Restores defaults and discards accumulated motion and calibration.
        void Reset();

    private:
        /// Copies current options to the settings document under exclusive access.
        void Save();

        Settings& settings;       ///< Borrowed document storing the gyro section.
        mutable std::mutex mutex; ///< Guards the options and motion integrator together.
        GyroOptions options;      ///< Active motion mapping and sensitivity.
        MotionTracker motion;     ///< Sensor integrator and calibration state.
    };
}
