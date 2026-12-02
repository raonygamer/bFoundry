#include "GamepadSource.hpp"
#include <blackout/ServiceRef.hpp>

namespace input
{
    const blackout::GamepadTransport* GamepadSource::s_Transport{};

    int GamepadSource::pressed()
    {
        const auto pressures = s_Transport->readActive();
        constexpr std::int16_t capturePressure = 8192;
        for (int i = 0; i < static_cast<int>(pressures.size()); ++i)
            if (pressures[i] > capturePressure)
                return i;
        return -1;
    }

    bool GamepadSource::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::GamepadTransport> transport(api, blackout::GamepadTransportService);
        if (!transport)
            return false;
        s_Transport = &*transport;
        static const blackout::GamepadSource source{ s_Transport->ReadPort, pressed, s_Transport->HasTouchpad };
        return api.publishService(blackout::GamepadSourceService, &source);
    }
}
