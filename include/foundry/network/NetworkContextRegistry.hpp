#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/network/NetworkRegistration.hpp>

namespace foundry::network
{
    /// Published only after insertion. The owner can open an endpoint later.
    struct NetworkContextCreated final : events::EventOf<NetworkContextCreated>
    {
        static constexpr std::string_view Name = "foundry.network.context_created"; ///< Event bus name.
        NetworkContext Context;                                                     ///< Newly registered context.
    };

    /// Published after a provider replaces the local properties snapshot.
    struct NetworkContextUpdated final : events::EventOf<NetworkContextUpdated>
    {
        static constexpr std::string_view Name = "foundry.network.context_updated"; ///< Event bus name.
        NetworkContext Context;                                                     ///< Context with updated properties.
    };

    /// Published after the old registration and its listeners are inactive.
    struct NetworkContextRemoved final : events::EventOf<NetworkContextRemoved>
    {
        static constexpr std::string_view Name = "foundry.network.context_removed"; ///< Event bus name.
        Identifier ID;                                                              ///< Removed context's qualified identifier.
    };

    /// Runtime directory shared by mods on the title thread.
    /// @note No sockets are opened by registration or discovery.
    class FOUNDRY_API NetworkContextRegistry
    {
    public:
        /// The runtime lends its registry to mods.
        NetworkContextRegistry(const NetworkContextRegistry&) = delete;
        /// @return Never assigns a registry.
        NetworkContextRegistry& operator=(const NetworkContextRegistry&) = delete;

        /// @param self Original identity from the registering mod's context.
        /// @param name Local snake_case name, qualified by the loader's namespace.
        /// @param options Protocol policy, advertised services and initial metadata.
        /// @return Move-only lifetime token or the registration failure.
        [[nodiscard]] std::expected<NetworkRegistration, Error> Register(const ModIdentity& self, std::string_view name, NetworkOptions options = {});
        /// @param self Original identity from the registering mod's context.
        /// @param name Local name in the mod's namespace.
        /// @param options Context capabilities and policy.
        /// @param datagrams UDP bounds for both directions, fixed before opening sockets.
        /// @return Registration or an error for invalid policy, ownership or name.
        [[nodiscard]] std::expected<NetworkRegistration, Error> Register(const ModIdentity& self, std::string_view name, NetworkOptions options, DatagramOptions datagrams);
        /// @param self Original loader identity.
        /// @param name Local context name.
        /// @param options Capabilities and listener policy.
        /// @param datagrams Application payload bounds.
        /// @param security Address scope, local identity and server pin for every opening of this context.
        /// @return Owner token or the registration failure. Credentials remain private to the socket driver.
        [[nodiscard]] std::expected<NetworkRegistration, Error> Register(const ModIdentity& self, std::string_view name, NetworkOptions options, DatagramOptions datagrams, NetworkSecurity security);
        /// @param id Qualified context code.
        /// @return View of the matching registration or an empty handle.
        NetworkContext GetContext(Identifier id) const noexcept;
        /// @param qualified Full namespace and name separated by a colon.
        /// @return View of the exact name, or an empty handle.
        NetworkContext GetContext(std::string_view qualified) const noexcept;
        /// @param service Shared service identifier.
        /// @return Unique provider, or empty when absent or ambiguous.
        NetworkContext FindService(Identifier service) const noexcept;
        /// @param service Optional filter, zero for all.
        /// @return Snapshot of matching registrations in identifier order.
        std::vector<NetworkContext> GetContexts(Identifier service = {}) const;

    private:
        friend class NetworkService;
        /// @param entries Shared directory managed by the network service.
        explicit NetworkContextRegistry(std::shared_ptr<detail::Directory> entries) noexcept;

        std::shared_ptr<detail::Directory> directory; ///< Directory cleaned up by the runtime.
    };
}
