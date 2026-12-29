#pragma once

#include <foundry/ModIdentity.hpp>
#include <foundry/network/Connection.hpp>
#include <foundry/network/Subscription.hpp>

#include <functional>
#include <optional>

namespace foundry::network
{
    /// Admission or termination of a logical peer, independent of socket count.
    struct ConnectionEvent
    {
        Connection Peer;             ///< Reply destination. Already inactive on termination.
        std::optional<Error> Reason; ///< Empty on admission, otherwise disconnect or connection failure.

        /// @return Whether the peer has just been admitted.
        bool IsConnected() const noexcept
        {
            return !Reason;
        }
    };

    /// Dedicated peer notifications for one network context. Nested changes
    /// are delivered after the current change reaches all remaining observers.
    class FOUNDRY_API ConnectionListener
    {
    public:
        /// An empty view refuses all subscriptions.
        ConnectionListener() = default;
        using Handler = std::function<void(const ConnectionEvent&)>; ///< Runs synchronously on the title thread.

        /// @param self Observing mod's original loader identity.
        /// @param handler Called once per admission or termination, including failed client attempts.
        /// @return Active subscription, or a closed context or invalid owner error.
        [[nodiscard]] std::expected<Subscription, Error> Subscribe(const ModIdentity& self, Handler handler) const;

    private:
        friend class PacketReceiver;
        /// @param table Directory owned by the context.
        explicit ConnectionListener(std::weak_ptr<detail::ListenerTable> table) noexcept;

        std::weak_ptr<detail::ListenerTable> listeners; ///< Context's peer handlers.
    };
}
