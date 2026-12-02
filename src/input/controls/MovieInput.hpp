#pragma once
#include <blackout/InputPolling.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/MovieCommands.hpp>

namespace input
{
    class MovieInput
    {
    public:
        static const blackout::MovieCommands& commands();
        static bool publish(const blackout::ModAPI& api);

    private:
        static MovieInput s_Instance;
        const blackout::InputPolling* m_Polling{};
        bool m_Held{ true };
        bool pressed();
    };
}
