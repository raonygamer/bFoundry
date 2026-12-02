#pragma once
#include "MotionTracker.hpp"
#include <blackout/ModAPI.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/SettingValues.hpp>
#include <mutex>

namespace input
{
    class GyroSettings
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
        static constexpr char Service[] = "input.gyro.settings.1";
        static const blackout::SettingValues& controls();
        static blackout::CameraTurn take(std::uint64_t ns, bool aiming = false);
        static bool publish(const blackout::ModAPI& api);

    private:
        void load();
        void save() const;
        void value(Control control, int step, char* text, std::size_t size);
        void reset();
        static GyroSettings s_Instance;
        const blackout::Preferences* m_Preferences{};
        GyroOptions m_Options;
        MotionTracker m_Motion;
        std::mutex m_Mutex;
    };
}
