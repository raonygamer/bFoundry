#pragma once

#include <foundry/network/ConnectionListener.hpp>
#include <foundry/network/PacketListener.hpp>
#include <foundry/network/Server.hpp>

#include <chrono>
#include <map>
#include <variant>
#include <vector>

namespace foundry::network
{
    namespace detail
    {
        struct Context;
        struct Directory;
    }

    /// Named, process-local values shared with other mods. Nothing here is
    /// implicitly transmitted to a peer. The provider defines the schema.
    struct NetworkProperties
    {
        using Bytes = std::vector<std::uint8_t>;                                                   ///< Opaque, owned extension data.
        using Value = std::variant<bool, std::int64_t, std::uint64_t, double, std::string, Bytes>; ///< Supported fields.
        std::map<Identifier, Value> Values;                                                        ///< Values by qualified key.

        /// @tparam T Expected field type.
        /// @param key Qualified property code.
        /// @return Borrowed value, or null for a missing key or different type.
        template <typename T>
        const T* Get(Identifier key) const noexcept
        {
            const auto it = Values.find(key);
            return it == Values.end() ? nullptr : std::get_if<T>(&it->second);
        }
    };

    /// Context policy fixed at registration. Opening the endpoint is a separate operation.
    struct NetworkOptions
    {
        Transport Capabilities = Transport::UDP;                      ///< Upper bound on protocols permitted to open.
        Transport DefaultTransport = Transport::None;                 ///< One protocol. Inferred for single-protocol contexts.
        std::vector<Identifier> Services = {};                        ///< Shared contracts advertised to other mods.
        NetworkProperties Properties = {};                            ///< Initial local metadata.
        std::size_t MaxClients = 16;                                  ///< Remote clients including handshakes, from 1 to 256.
        std::chrono::milliseconds Timeout = std::chrono::seconds(15); ///< Peer silence limit, from 1 s to 5 min.
    };

    /// State of the current endpoint. The context survives a closed endpoint.
    enum class NetworkState : std::uint8_t
    {
        Closed,     ///< No active endpoint.
        Listening,  ///< Local server, with or without an in-process player.
        Connecting, ///< A remote server has been requested.
        Connected   ///< All requested protocols have been established.
    };

    /// A copyable, non-owning view of one registration. Reusing its name never
    /// revives the old handle. All operations run on the title thread.
    class FOUNDRY_API NetworkContext
    {
    public:
        /// Creates an empty view.
        NetworkContext() = default;

        /// @return True while this exact registration exists.
        explicit operator bool() const noexcept;

        /// @return Stable context ID, retained even after removal.
        Identifier GetID() const noexcept
        {
            return id;
        }

        /// @return Qualified name or an empty string for a removed context.
        std::string GetName() const;
        /// @return Current endpoint state, or Closed after removal.
        NetworkState GetState() const noexcept;
        /// @return Allowed transports, including those not currently open.
        Transport GetCapabilities() const noexcept;
        /// @return Configured maximum serialized UDP size or zero when UDP is unavailable.
        std::size_t GetMaxUDPPacket() const noexcept;
        /// @return Preferred transport for dual-protocol peers, or None after removal.
        Transport GetDefaultTransport() const noexcept;
        /// @return Protocols actually opened by the owner.
        Transport GetTransports() const noexcept;
        /// @param service Well-known contract identifier.
        /// @return Whether the owner advertises this contract.
        bool HasService(Identifier service) const noexcept;
        /// @return Immutable local metadata snapshot, or null after removal.
        std::shared_ptr<const NetworkProperties> GetProperties() const noexcept;
        /// @return Local or remote server, if present.
        std::shared_ptr<const Server> GetServer() const noexcept;
        /// @return Host view only on the listening machine.
        std::shared_ptr<const LocalServer> GetLocalServer() const noexcept;
        /// @return Local player on a guest or listen server. Empty on a dedicated host.
        std::shared_ptr<const LocalClient> GetLocalClient() const noexcept;
        /// @return Listener for packets, available even before opening any sockets.
        PacketListener GetPacketListener() const noexcept;
        /// @return Listener for peer changes, independent of the event bus.
        ConnectionListener GetConnectionListener() const noexcept;

    private:
        friend class NetworkRegistration;
        friend class NetworkContextRegistry;
        friend struct detail::Directory;
        /// @param entry Context owned by a registry.
        explicit NetworkContext(const std::shared_ptr<detail::Context>& entry) noexcept;
        /// @return The active context, or null during and after removal.
        std::shared_ptr<detail::Context> Lock() const noexcept;

        std::weak_ptr<detail::Context> context; ///< Registration generation.
        Identifier id;                          ///< Stable name even in removal events.
    };
}
