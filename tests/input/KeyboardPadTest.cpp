#include "input/keyboard/KeyboardPad.hpp"
#include <array>
#include <stdexcept>
#include <string_view>

namespace
{
    constexpr std::array<std::string_view, 8> s_Keys{ "Up", "Down", "Left", "Right", "Enter", "Space", "Backspace", "RMB" };
    std::array<bool, s_Keys.size()> s_Down{};
    bool s_Pause{};
    const blackout::KeyboardPad* s_Pad{};

    void require(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }
}

int main()
{
    blackout::KeyboardHardware hardware{};
    hardware.Code = [](const char* name)
    {
        for (std::size_t i = 0; i < s_Keys.size(); ++i)
            if (s_Keys[i] == name)
                return static_cast<int>(i + 1);
        throw std::runtime_error("Unknown key");
    };
    hardware.Held = [](int key)
    {
        return s_Down.at(key - 1);
    };
    blackout::KeyboardBindings bindings{};
    bindings.AnyHeld = []
    {
        return s_Pause;
    };
    bindings.Sample = [](bool, bool, bool)
    {
        blackout::KeyboardSample sample{};
        sample.Pause = s_Pause;
        sample.LX = 1024;
        return sample;
    };
    blackout::ModAPI api{};
    api.PublishService = [](void*, const char* name, const void* service)
    {
        if (name != std::string_view(blackout::KeyboardPadService))
            return false;
        s_Pad = static_cast<const blackout::KeyboardPad*>(service);
        return true;
    };
    require(input::KeyboardPad::publish(api, hardware, bindings), "Could not publish the pad");
    for (std::size_t i = 0; i < 4; ++i)
    {
        s_Down[i] = true;
        auto sample = s_Pad->sample(false, true, false);
        require(sample.Buttons == (1u << i) && sample.Used && sample.LX == 1024, "Menu navigation lost the direction or mapped stick");
        require(s_Pad->sample(true, false, false).Buttons == 0, "A menu arrow leaked into gameplay");
        s_Down[i] = false;
    }
    for (auto key : { 4, 5, 6, 7 })
    {
        s_Down[key] = true;
        auto button = key < 6 ? 0 : 1;
        require(s_Pad->sample(false, true, false).Analog[button] == 255, "Missing default menu action");
        require(!s_Pad->sample(true, false, false).Analog[button], "Menu action leaked into gameplay");
        if (key != 7)
            require(!s_Pad->sample(false, true, true).Analog[button], "Name entry triggered a menu action");
        s_Pad->suspend();
        require(!s_Pad->sample(false, true, false).Analog[button] && !s_Pad->ready(), "Refocusing accepted a held key");
        s_Down[key] = false;
        s_Pad->sample(false, true, false);
        require(s_Pad->ready(), "Released keys did not restore focus");
    }
    s_Pause = true;
    require(s_Pad->sample(true, false, false).Buttons == 16, "Pause did not send Start");
    auto opening = s_Pad->sample(false, true, false);
    require(opening.Buttons == 16 && !opening.Analog[1], "Holding pause also cancelled the new menu");
    s_Pause = false;
    s_Pad->sample(false, true, false);
    s_Pause = true;
    require(s_Pad->sample(false, true, false).Analog[1] == 255, "A fresh pause press did not go back");
    auto leaving = s_Pad->sample(true, false, false);
    require(!leaving.Buttons && !leaving.Analog[1], "Holding back reopened pause");
    s_Pad->suspend();
    require(!s_Pad->sample(true, false, false).LX && !s_Pad->ready(), "A held binding leaked on focus regain");
    s_Pause = false;
    s_Pad->sample(false, true, false);
    s_Pad->tapConfirm();
    require(s_Pad->sample(false, true, false).Analog[0] == 255, "The synthetic confirm pulse was lost");
    s_Pad->suspend();
    require(!s_Pad->sample(false, true, false).Analog[0], "Focus loss retained a pending confirm");
}
