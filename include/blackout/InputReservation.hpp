#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    // A binding screen reports its capture state on the menu thread. Runtime publishes
    // the active screen's reservation for desktop event consumers on any thread.
    struct InputReservation
    {
        bool (*Active)();

        bool active() const
        {
            return Active();
        }

        static std::string serviceName(const char* screen)
        {
            return std::string(screen) + ".input_reservation";
        }

        bool publish(const ModAPI& api, const char* screen) const
        {
            return api.publishService(serviceName(screen).c_str(), this);
        }
    };

    inline constexpr char InputReservationService[] = "input.reservation.1";
}
