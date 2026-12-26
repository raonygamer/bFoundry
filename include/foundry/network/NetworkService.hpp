#pragma once

#include <foundry/network/NetworkContextRegistry.hpp>

namespace foundry::events
{
    class EventBus;
}

namespace foundry::network
{
    /// Owns the runtime's context directory and drives socket completions.
    /// Mods receive only its registry. Standalone tools can drive a separate service.
    class FOUNDRY_API NetworkService
    {
    public:
        /// @param events Bus for context lifecycle events, kept alive through shutdown.
        explicit NetworkService(events::EventBus& events);
        /// Invalidates active registrations, sockets and observers.
        ~NetworkService();
        /// Each service is a distinct mod loader domain.
        NetworkService(const NetworkService&) = delete;
        /// @return Never assigns a service.
        NetworkService& operator=(const NetworkService&) = delete;

        /// @return Directory used by mods.
        NetworkContextRegistry& GetContexts() noexcept
        {
            return contexts;
        }

        /// @param self Loader identity kept at a stable address through Detach.
        /// @return False for an invalid or already active namespace.
        bool Attach(const ModIdentity& self);
        /// @param self Mod shutting down or rolling back a failed start.
        void Detach(const ModIdentity& self) noexcept;
        /// Polls pending network work without blocking, once per title frame.
        void Poll();

    private:
        NetworkContextRegistry contexts; ///< Registrations and active owners.
    };
}
