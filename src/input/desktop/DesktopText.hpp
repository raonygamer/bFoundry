#pragma once
#include <array>
#include <atomic>
#include <blackout/TextInput.hpp>
#include <mutex>

namespace input
{
    class DesktopText
    {
    public:
        static const blackout::TextInput& service();
        static bool active();
        static void push(unsigned value);
        static void clear();

    private:
        static DesktopText s_Instance;
        std::mutex m_Mutex;
        std::atomic<bool> m_Enabled{};
        std::array<char16_t, 64> m_Buffer{};
        std::size_t m_Head{}, m_Count{};
        void capture(bool enabled);
        bool read(char16_t* unit);
    };
}
