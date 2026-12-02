#include "input/dualsense/TriggerMotor.hpp"
#include "input/motion/MotionTracker.hpp"
#include "input/settings/InputValue.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
    void require(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    blackout::CameraTurn motion(const input::GyroOptions& options, bool aiming, float deadZone = 0)
    {
        input::MotionTracker tracker;
        constexpr std::uint64_t start = 1000000000;
        tracker.take(options, start, aiming);
        for (int i = 0; i < 6; ++i)
        {
            const auto ns = start + 10000000 * i;
            tracker.receive(1, blackout::PadSensor::AngularVelocity, { .2f, .3f, .4f }, ns, deadZone);
            tracker.receive(1, blackout::PadSensor::Acceleration, { 0, 0, 9.8f }, ns);
        }
        return tracker.take(options, start + 50000000, aiming);
    }

    void gyro()
    {
        input::GyroOptions options;
        options.Enabled = true;
        options.Sensitivity = .01f;
        auto base = motion(options, false);
        require(base.Yaw > 0 && base.Pitch < 0, "low sensitivity must retain small turns");
        options.InvertPitch = options.InvertYaw = true;
        auto inverse = motion(options, false);
        require(inverse.Pitch == -base.Pitch && inverse.Yaw == -base.Yaw, "pitch and yaw inversion");
        options.Rotation = input::GyroOptions::Axis::Roll;
        auto roll = motion(options, true);
        options.InvertRoll = true;
        require(motion(options, true).Yaw == -roll.Yaw, "roll inversion");
        options.Rotation = input::GyroOptions::Axis::World;
        require(motion(options, true).Yaw == -roll.Yaw, "inverted projection onto world up");
        options.Activation = input::GyroOptions::Use::AimOnly;
        require(motion(options, false).Yaw == 0, "aim-only mode leaked a turn");
        options.Precision = 25;
        require(std::abs(motion(options, true).Yaw + roll.Yaw * .25f) < 1e-6, "aim gain");
        require(motion(options, true, 100).Yaw == 0, "gyro deadzone");
    }

    std::array<std::uint8_t, 47> s_Report{};

    void recoil()
    {
        constexpr blackout::GamepadOutput output{ nullptr, [](std::uint32_t, const std::uint8_t* data, std::size_t size)
        {
            std::copy_n(data, size, s_Report.begin());
            return true;
        } };
        for (auto weapon : input::Weapons)
        {
            const auto point = (weapon.Defaults.FirePoint * 255 + 99) / 100;
            for (bool across : { false, true })
            {
                weapon.Defaults.CrossBreak = across;
                input::TriggerMotor motor;
                blackout::TriggerGauges gauges{};
                gauges[1].Travel = 1;
                gauges[1].Pressed = true;
                auto pulse = [&](int shot, int now)
                {
                    motor.update(output, 1, true, "0123456789abcdef", weapon.Defaults, shot, 60, now, gauges);
                };
                pulse(0, 0);
                pulse(1, 10);
                require(s_Report[10] == 1 && s_Report[11] < point && s_Report[12] == (weapon.Defaults.Recoil * 255 + 50) / 100, "kick must respect the weapon profile");
                pulse(1, 45);
                if (across)
                    require(s_Report[12] == 255, "held finger must get full return force");
                gauges[1].Pressed = false;
                pulse(1, 46);
                require((s_Report[10] != 1) == across, "cut drive after measured release only when enabled");
            }
        }
    }

    void deadzone()
    {
        input::InputValue field{ blackout::Preference::floating("test", .02), input::InputValue::Format::DeadZone };
        auto value = field.Default;
        char text[20]{};
        field.describe(value, -1, text, sizeof(text));
        require(std::abs(value.asFloat() - .01) < 1e-6 && std::string_view(text) == "0.01", "one percent stick deadzone");
    }
}

int main()
{
    gyro();
    recoil();
    deadzone();
}
