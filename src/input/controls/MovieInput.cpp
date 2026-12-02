#include "MovieInput.hpp"
#include <blackout/MovieCommands.hpp>
#include <blackout/ServiceRef.hpp>
#include <utility>

namespace input
{
    MovieInput MovieInput::s_Instance;

    bool MovieInput::pressed()
    {
        bool held = m_Polling->leftMouse();
        for (int port = 0; port < 4; ++port)
        {
            const auto [raw, logical] = m_Polling->read(port);
            constexpr std::uint16_t start = 1u << 4;
            held |= raw.Connected && (raw.Analog[0] > 32 || (raw.Digital & start));
            held |= logical.Analog[0] != 0 || (logical.Digital & start);
        }
        const bool previous = std::exchange(m_Held, held);
        return held && !previous;
    }

    const blackout::MovieCommands& MovieInput::commands()
    {
        static constexpr blackout::MovieCommands s_Commands{ []
        {
            return s_Instance.pressed();
        } };
        return s_Commands;
    }

    bool MovieInput::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::InputPolling> polling(api, blackout::InputPollingService);
        if (!polling)
            return false;
        s_Instance.m_Polling = &*polling;
        s_Instance.m_Held = true;
        return api.publishService(blackout::MovieCommandsService, &commands());
    }
}
