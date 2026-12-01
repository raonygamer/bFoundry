#pragma once
#include <blackout/InputPolling.hpp>
#include <blackout/ModAPI.hpp>
namespace input
{
    class MovieInput
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static MovieInput s_Instance;
        const blackout::InputPolling* m_Polling{};
        bool m_Held{ true };
        bool pressed();
    };
}
