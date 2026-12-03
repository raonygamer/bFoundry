#pragma once
#include <array>
#include <blackout/HUDLayer.hpp>
#include <blackout/ModAPI.hpp>
#include <chrono>
#include <mutex>

namespace ui
{
    // The bars of option rows. The menu places them on its tick and a HUD layer draws them over the page.
    class ProgressBars
    {
    public:
        struct Bar
        {
            float Left, Top, Width, Height; // stage units, 640 by 480
            float Value;                    // 0 to 1
        };

        static bool publish(const blackout::ModAPI& api);
        // starts the bars of a frame, then add() places each
        static void clear();
        static void add(const Bar& bar);

    private:
        static constexpr std::size_t s_Maximum = 8;
        // a menu that stopped ticking takes its bars with it
        static constexpr std::chrono::milliseconds s_Lifetime{ 100 };
        static bool visible();
        static void draw(const blackout::HUDCanvas& canvas);
        static ProgressBars s_Instance;

        std::mutex m_Mutex;
        std::array<Bar, s_Maximum> m_Bars{};
        std::size_t m_Count{};
        std::chrono::steady_clock::time_point m_Placed;
    };
}
