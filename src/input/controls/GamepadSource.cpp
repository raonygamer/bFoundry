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

    bool GamepadSource::hasTouchpad(unsigned vendor, unsigned product)
    {
        blackout::GamepadModel model;
        if (!s_Transport->describe(vendor, product, model))
            return false;
        // A DualShock 4 or DualSense that is not open yet reports no touchpad. The DualShock 3 has none.
        constexpr unsigned dualShock3 = 0x0268;
        using enum blackout::GamepadFamily;
        return model.Touchpads || model.Family == DualSense || (model.Family == PlayStation && product != dualShock3);
    }

    bool GamepadSource::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::GamepadTransport> transport(api, blackout::GamepadTransportService);
        if (!transport)
            return false;
        s_Transport = &*transport;
        static const blackout::GamepadSource s_Source{ s_Transport->ReadPort, pressed, hasTouchpad };
        return api.publishService(blackout::GamepadSourceService, &s_Source);
    }
}
