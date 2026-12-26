#pragma once

#include <foundry/network/ConnectionListener.hpp>
#include <foundry/network/PacketListener.hpp>

namespace foundry::network
{
    /// Dispatches transport input without holding references into unloaded mods.
    /// @note The context owns this object. Observers only receive listener views.
    class FOUNDRY_API PacketReceiver
    {
    public:
        using OwnerCheck = std::function<bool(const ModIdentity&)>; ///< Validates against the active mod table.

        /// @param active Registration check for new subscriptions.
        explicit PacketReceiver(OwnerCheck active);
        /// Invalidates remaining listener views.
        ~PacketReceiver();
        /// One context owns its delivery table.
        PacketReceiver(const PacketReceiver&) = delete;
        /// @return Never assigns a receiver.
        PacketReceiver& operator=(const PacketReceiver&) = delete;

        /// @return View for subscribing to packets.
        PacketListener GetPacketListener() const noexcept;
        /// @return View for subscribing to connections.
        ConnectionListener GetConnectionListener() const noexcept;
        /// @param view Complete and well-framed application packet.
        /// @param source Peer from which the packet came.
        /// @param via Actual transport.
        void Receive(const PacketView& view, const Connection& source, Transport via) const;
        /// @param event Change in one logical connection.
        void Notify(const ConnectionEvent& event) const;
        /// @param self Mod about to unload.
        void Detach(const ModIdentity& self) noexcept;
        /// Disarms every callback and refuses new subscriptions.
        void Close() noexcept;

    private:
        std::shared_ptr<detail::ListenerTable> listeners; ///< Keeps dispatch alive through reentrant removal.
    };
}
