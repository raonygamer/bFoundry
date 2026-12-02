#pragma once
#include <array>
#include <blackout/KeyboardPad.hpp>
#include <blackout/ModAPI.hpp>
#include <chrono>
#include <mutex>

namespace input
{
    class KeyboardPad
    {
    public:
        static void tapConfirm();
        static const blackout::KeyboardPad& service();
        static bool publish(const blackout::ModAPI& api, const blackout::KeyboardHardware& hardware, const blackout::KeyboardBindings& bindings);

    private:
        enum class PauseAction
        {
            Released,
            Start,
            Back
        };
        static KeyboardPad s_Instance;
        const blackout::KeyboardHardware* m_Hardware{};
        const blackout::KeyboardBindings* m_Bindings{};
        std::array<int, 4> m_Arrows{};
        int m_Enter{}, m_Space{}, m_Backspace{}, m_RightMouse{};
        std::mutex m_Mutex;
        bool m_WaitForRelease{};
        PauseAction m_Pause{};
        std::chrono::steady_clock::time_point m_ConfirmUntil{};
        blackout::KeyboardSample sample(bool playing, bool menu, bool typing);
        void applyPause(blackout::KeyboardSample& sample, bool menu);
    };
}
