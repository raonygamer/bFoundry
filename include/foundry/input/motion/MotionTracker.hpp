#pragma once

#include <foundry/Export.hpp>

#include <foundry/host/Input.hpp>

#include <array>
#include <cstdint>

namespace foundry::input
{
    /// The degrees the view turns since it was last taken, left and down positive, and whether
    /// its pitch recentres.
    struct CameraTurn
    {
        float Yaw = 0.f;       ///< The turn across, in degrees, left positive.
        float Pitch = 0.f;     ///< The tilt, in degrees, down positive.
        bool Recenter = false; ///< Whether the recentre button was pressed: the view's pitch levels.
    };

    /// How the gyro turns the view: whether and when it aims, which of the controller's turns
    /// it reads, how strongly, and what its buttons do.
    struct GyroOptions
    {
        /// Which of the controller's turns turns the view across.
        enum class Axis
        {
            Yaw,  ///< About the controller's own up, its y axis.
            Roll, ///< About the axis out of its face, its z axis.
            World ///< About the up the accelerometer finds.
        };

        /// What the gyro button does.
        enum class Mode
        {
            OffWhileHeld, ///< The gyro stops while the button is held.
            OnWhileHeld,  ///< The gyro turns the view only while the button is held.
            Toggle        ///< Each press stops or restarts the gyro.
        };

        /// When the gyro turns the view.
        enum class Use
        {
            Always, ///< Whenever it is enabled.
            AimOnly ///< Only while the player aims down the sight.
        };

        /// One of foundry::host::ControllerEvent's extra buttons, or none.
        static constexpr std::int32_t NoButton = -1;

        bool Enabled = false;         ///< Whether the gyro turns the view at all.
        bool InvertPitch = false;     ///< Whether the controller's tilt turns the view the other way.
        bool InvertYaw = false;       ///< Whether its yaw turns the view the other way.
        bool InvertRoll = false;      ///< Whether its roll turns the view the other way.
        Use Activation = Use::Always; ///< When the gyro turns the view.
        /// The gain while aimed, in percent, from 1 to 100.
        std::int32_t Precision = 100;
        /// Degrees a second the gyro ignores.
        float DeadZone = 0.f;
        /// The degrees the view turns for each degree the controller turns.
        float Sensitivity = 2.f;
        Axis Rotation = Axis::Yaw; ///< Which of the controller's turns turns the view across.
        /// The foundry::host::ControllerEvent::Extra button that ButtonMode acts on, or NoButton.
        std::int32_t Button = NoButton;
        /// The foundry::host::ControllerEvent::Extra button that levels the view's pitch, or NoButton.
        std::int32_t Recenter = NoButton;
        Mode ButtonMode = Mode::OffWhileHeld; ///< What Button does.
    };

    /// The first controller whose gyroscope reports, its turns gathered into the view's:
    /// the gyroscope's drift found while it rests or as calibrated, its tremor smoothed, and
    /// gravity found from its accelerometer.
    ///
    /// @note Not thread-safe: GyroSettings guards it with its mutex.
    class FOUNDRY_API MotionTracker
    {
    public:
        /// A sensor's reading about or along the controller's x, y and z axes, as SDL lays them out.
        using Sample = std::array<float, 3>;

        /// Takes in a reading of a controller's motion sensors.
        ///
        /// The first controller whose gyroscope reports is the one tracked; readings from any
        /// other are ignored until it disconnects. A reading more than 50 ms after the one
        /// before it from the same sensor counts as no time passing.
        ///
        /// @param controller The controller's device, as foundry::host::ControllerEvent numbers it.
        /// @param gyroscope Whether @p value is the gyroscope's reading; otherwise it is the
        ///        accelerometer's.
        /// @param value The gyroscope's turn in radians a second, or the accelerometer's
        ///        reading in metres a second squared.
        /// @param nanoseconds When the reading was taken, on the sensor's clock.
        /// @param deadZone The degrees a second of the gyroscope's turn to ignore.
        void Receive(std::uint32_t controller, bool gyroscope, Sample value, std::uint64_t nanoseconds, float deadZone);
        /// Takes in one of the tracked controller's extra buttons going down or up, for the
        /// gyro and recentre buttons.
        ///
        /// @param controller The controller's device; other controllers' buttons are ignored.
        /// @param extra The button, a foundry::host::ControllerEvent::Extra.
        /// @param down Whether it went down.
        void Button(std::uint32_t controller, std::int32_t extra, bool down);
        /// Forgets everything gathered, its drift included, if @p controller is the one tracked,
        /// so that the next controller whose gyroscope reports is tracked instead.
        ///
        /// @param controller The controller that disconnected.
        void Disconnect(std::uint32_t controller);
        /// Finds the drift over the next still two seconds.
        ///
        /// Until then the gyroscope turns nothing. Without a tracked controller it does nothing.
        void Calibrate();

        /// Whether a calibration started by Calibrate is still waiting for two still seconds.
        ///
        /// @return True while calibrating.
        bool IsCalibrating() const noexcept
        {
            return calibrating;
        }

        /// The turn gathered since it was last taken, which starts gathering anew.
        ///
        /// @param options How the gyro turns the view.
        /// @param nanoseconds The time now, on the clock of the last call's.
        /// @param aiming Whether the player aims down the sight.
        /// @return The turn by @p options; none where the gyro is off or does not turn the view
        ///         unaimed, and none, its button presses dropped, where this is the first call or
        ///         the last was over 100 ms before.
        CameraTurn Take(const GyroOptions& options, std::uint64_t nanoseconds, bool aiming);

    private:
        /// The smallest box that holds a series of readings, to tell whether they keep still.
        struct FOUNDRY_API Spread
        {
            Sample Low = {};   ///< The smallest reading on each axis.
            Sample High = {};  ///< The largest reading on each axis.
            bool Empty = true; ///< Whether it holds no reading yet.

            /// Widens the box to hold @p value.
            ///
            /// @param value The reading.
            void Include(Sample value);
            /// The box's widest side.
            ///
            /// @return The largest of its widths over the three axes; 0 while it is empty.
            float GetWidth() const;
        };

        /// The readings of the last two seconds or less, which tell whether the controller
        /// rests and its gyroscope's drift.
        struct RestWindow
        {
            Spread Angular;          ///< The gyroscope's readings, in degrees a second.
            Spread Acceleration;     ///< The accelerometer's readings.
            Sample Sum = {};         ///< The gyroscope's readings added up, for their mean.
            std::uint32_t Count = 0; ///< The number of readings in Sum.
            float Seconds = 0.f;     ///< The seconds the window spans.
        };

        /// Adds a gyroscope reading to the rest window and, once it spans two seconds, takes
        /// its mean as the drift if the controller kept still in it.
        ///
        /// While calibrating, a still window sets the drift and ends the calibration. Otherwise
        /// it does so only before a calibration has, and only for a mean under 1.5 degrees a
        /// second. Still means the gyroscope's readings within 1 degree a second of each other
        /// and the accelerometer's within 0.1 m/s².
        ///
        /// @param rate The gyroscope's reading, in degrees a second.
        /// @param seconds The time since the reading before it.
        void UpdateDrift(Sample rate, float seconds);
        /// Gathers a gyroscope reading into the turns: its drift taken off, its dead zone
        /// ignored, its slow part smoothed over 100 ms.
        ///
        /// @param radians The gyroscope's reading, in radians a second.
        /// @param seconds The time since the reading before it.
        /// @param deadZone The degrees a second to ignore.
        void Integrate(Sample radians, float seconds, float deadZone);

        Sample gravity = {};         ///< The accelerometer's reading smoothed over 250 ms, which points down.
        Sample drift = {};           ///< The gyroscope's reading at rest, in degrees a second.
        Sample smoothed = {};        ///< The slow part of the gyroscope's turn, smoothed over 100 ms.
        RestWindow rest;             ///< The readings that tell the drift.
        std::uint32_t device = 0;    ///< The tracked controller's device, or 0 for none yet.
        std::uint32_t held = 0;      ///< The extra buttons held, a bit for each.
        std::uint32_t pressed = 0;   ///< The extra buttons pressed since the turn was last taken.
        std::uint64_t lastGyro = 0;  ///< When the gyroscope last reported, or 0.
        std::uint64_t lastAccel = 0; ///< When the accelerometer last reported, or 0.
        std::uint64_t lastTake = 0;  ///< When the turn was last taken, or 0.
        /// The turn gathered about each axis weighted by how far up it points, which adds up to
        /// the turn about the world's up.
        Sample world = {};
        float yaw = 0.f;          ///< The degrees gathered about the controller's y axis.
        float roll = 0.f;         ///< The degrees gathered about its z axis.
        float pitch = 0.f;        ///< The degrees gathered about its x axis, down positive.
        bool calibrating = false; ///< Whether Calibrate waits for two still seconds.
        bool calibrated = false;  ///< Whether a calibration found the drift, which no rest then replaces.
        bool toggledOff = false;  ///< Whether the gyro button, in Toggle mode, has stopped the gyro.
    };
}
