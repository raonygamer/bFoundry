#pragma once
#include "../animation/RowReveal.hpp"
#include "OptionLayout.hpp"
#include <blackout/FullscreenPage.hpp>
#include <blackout/ModAPI.hpp>
#include <chrono>
#include <string>
#include <vector>

namespace ui
{
    class FullscreenScenes
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static bool open(const char* screen, const OptionLayout& layout, const blackout::MenuScript& script);
        static bool active();
        static int legend(std::uint32_t clip);
        static void release();
        static blackout::SceneResult tick(const char* page, const blackout::MenuScript& script);
        static bool layout(const blackout::MenuFrame&, RowReveal&);

    private:
        using Clock = std::chrono::steady_clock;
        static FullscreenScenes s_Instance;
        static float opacity();
        const blackout::ModAPI* m_API{};
        blackout::ServiceLease m_Lease{};
        const blackout::FullscreenPage* page() const;
        const OptionLayout* m_Layout{};
        std::uint32_t m_Origin{}, m_Main{};
        Clock::time_point m_Start{};
        bool m_Leaving{}, m_Sent{}, m_Animated{}, m_TransitionObserved{};
        std::vector<blackout::movie::ClipHandle> m_Visible;
        unsigned m_Rate{ 1 };
        float m_ExitOpacity{ 1.f };
    };
}
