#include <foundry/network/NetworkService.hpp>

#include <foundry/Logger.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/network/detail/TransportHost.hpp>

#include <algorithm>
#include <set>
#include <utility>

namespace foundry::network::detail
{
    /// One registered name and its optional endpoint. No handles own this object.
    struct Context
    {
        std::weak_ptr<Directory> Parent;                     ///< Expired as soon as removal begins.
        const ModIdentity* Owner;                            ///< Loader identity, never exposed to observers.
        Identifier ID;                                       ///< Qualified stable code.
        std::string Name;                                    ///< Full spelling for collision checks.
        DatagramOptions Datagrams;                           ///< Fixed UDP policy.
        NetworkSecurity Security;                            ///< Never included in the public context snapshot.
        NetworkOptions Options;                              ///< Immutable policy and advertised services.
        std::shared_ptr<const NetworkProperties> Properties; ///< Local snapshot.
        std::shared_ptr<PacketReceiver> Receiver;            ///< Stays installed across reconnects.
        std::shared_ptr<TransportHost> Host;                 ///< Current sockets, if any.
    };

    /// Isolated per runtime. All loader and network operations are serialized
    /// with title callbacks, including synchronous removal during dispatch.
    struct Directory
    {
        events::EventBus& Events;                                                             ///< Outlives this directory.
        std::set<const ModIdentity*> Owners;                                                  ///< Original identities, through Stop.
        std::map<Identifier, std::shared_ptr<Context>> Entries;                               ///< Live contexts.
        std::vector<std::pair<std::shared_ptr<TransportHost>, std::weak_ptr<Context>>> Ready; ///< Reusable polling snapshot.
        bool Polling = false;                                                                 ///< Guards nested polls.

        /// @param events Runtime event bus.
        explicit Directory(events::EventBus& events) :
            Events(events)
        {
        }

        /// @param event Lifecycle event. A failing handler must not unwind a token destructor.
        void Publish(events::Event& event) noexcept
        {
            try
            {
                Events.Publish(event);
            }
            catch (...)
            {
                Logger::Error("network: context event {} threw", event.GetName());
            }
        }

        /// @param entry Exact registration to withdraw, kept alive through callbacks.
        void Remove(std::shared_ptr<Context> entry) noexcept
        {
            entry->Parent.reset();
            Entries.erase(entry->ID);
            entry->Receiver->Close();
            if (entry->Host)
                entry->Host->Close();
            NetworkContextRemoved event;
            event.ID = entry->ID;
            Publish(event);
        }
    };
}

namespace foundry::network
{
    NetworkService::NetworkService(events::EventBus& events) :
        contexts(std::make_shared<detail::Directory>(events))
    {
    }

    NetworkService::~NetworkService()
    {
        auto& directory = *contexts.directory;
        directory.Owners.clear();
        while (!directory.Entries.empty())
            directory.Remove(directory.Entries.begin()->second);
    }

    bool NetworkService::Attach(const ModIdentity& self)
    {
        auto& owners = contexts.directory->Owners;
        if (!Identifier::IsName(self.Namespace) || std::ranges::any_of(owners, [&](const auto* mod)
        {
            return mod->Namespace == self.Namespace;
        }))
            return false;
        return owners.insert(&self).second;
    }

    void NetworkService::Detach(const ModIdentity& self) noexcept
    {
        auto& directory = *contexts.directory;
        if (!directory.Owners.erase(&self))
            return;
        // Captures destroyed during detach can release other registrations.
        auto next = directory.Entries.begin();
        while (next != directory.Entries.end())
        {
            const auto entry = next->second;
            entry->Receiver->Detach(self);
            next = directory.Entries.upper_bound(entry->ID);
        }
        for (;;)
        {
            const auto owned = std::ranges::find_if(directory.Entries, [&](const auto& pair)
            {
                return pair.second->Owner == &self;
            });
            if (owned == directory.Entries.end())
                return;
            directory.Remove(owned->second);
        }
    }

    void NetworkService::Poll()
    {
        auto& directory = *contexts.directory;
        if (directory.Entries.empty() || directory.Polling)
            return;
        for (const auto& [id, entry] : directory.Entries)
        {
            if (entry->Host)
                directory.Ready.emplace_back(entry->Host, entry);
        }
        directory.Polling = true;
        for (const auto& [host, original] : directory.Ready)
        {
            if (host->GetState() != NetworkState::Closed)
            {
                try
                {
                    host->Poll();
                }
                catch (...)
                {
                    Logger::Error("network: endpoint poll threw");
                    host->Close();
                }
            }
            if (host->GetState() == NetworkState::Closed)
            {
                // Release the reactor and pending buffers on remote disconnect,
                // without touching a replacement opened inside a callback.
                if (auto entry = original.lock(); entry && entry->Host == host)
                    entry->Host.reset();
            }
        }
        directory.Ready.clear();
        directory.Polling = false;
    }

    NetworkContextRegistry::NetworkContextRegistry(std::shared_ptr<detail::Directory> entries) noexcept :
        directory(std::move(entries))
    {
    }

    std::expected<NetworkRegistration, Error> NetworkContextRegistry::Register(const ModIdentity& self, std::string_view name, NetworkOptions options)
    {
        return Register(self, name, std::move(options), {});
    }

    std::expected<NetworkRegistration, Error> NetworkContextRegistry::Register(const ModIdentity& self, std::string_view name, NetworkOptions options, DatagramOptions datagrams)
    {
        return Register(self, name, std::move(options), datagrams, {});
    }

    std::expected<NetworkRegistration, Error> NetworkContextRegistry::Register(const ModIdentity& self, std::string_view name, NetworkOptions options, DatagramOptions datagrams, NetworkSecurity security)
    {
        if ((security.Token && (!security.Local || security.Token->Bytes == AccessToken{}.Bytes)) ||
            (security.Local && security.Local->GetFingerprint() == Fingerprint{}) ||
            (security.ExpectedServer && (!security.Local || *security.ExpectedServer == Fingerprint{})))
            return std::unexpected(Error::InvalidOptions);
        if (datagrams.MaxPacketSize < PacketView::HeaderSize || datagrams.MaxPacketSize > MaxUDPPacket)
            return std::unexpected(Error::InvalidOptions);
        if (!directory->Owners.contains(&self))
            return std::unexpected(Error::InvalidOwner);
        const Identifier id = self.Identify(name);
        if (!id)
            return std::unexpected(Error::InvalidName);
        if (directory->Entries.contains(id))
            return std::unexpected(Error::NameInUse);
        if (options.DefaultTransport == Transport::None)
            options.DefaultTransport = options.Capabilities;
        if (!Supports(Transport::Both, options.Capabilities) || options.DefaultTransport == Transport::Both ||
            !Supports(options.Capabilities, options.DefaultTransport) || options.MaxClients == 0 || options.MaxClients > 256 ||
            options.Timeout < std::chrono::seconds(1) || options.Timeout > std::chrono::minutes(5))
            return std::unexpected(Error::InvalidOptions);
        std::ranges::sort(options.Services);
        if ((!options.Services.empty() && !options.Services.front()) ||
            std::ranges::adjacent_find(options.Services) != options.Services.end() || options.Properties.Values.contains(Identifier()))
            return std::unexpected(Error::InvalidName);

        const auto entry = std::make_shared<detail::Context>();
        entry->Parent = directory;
        entry->Owner = &self;
        entry->ID = id;
        entry->Name = std::string(self.Namespace) + ":" + std::string(name);
        entry->Properties = std::make_shared<const NetworkProperties>(std::move(options.Properties));
        entry->Datagrams = datagrams;
        entry->Security = std::move(security);
        entry->Options = std::move(options);
        entry->Receiver = std::make_shared<PacketReceiver>([parent = entry->Parent](const ModIdentity& observer)
        {
            const auto table = parent.lock();
            return table && table->Owners.contains(&observer);
        });
        directory->Entries.emplace(id, entry);

        NetworkContextCreated event;
        event.Context = NetworkContext(entry);
        directory->Publish(event);
        if (entry->Parent.expired())
            return std::unexpected(Error::Closed);
        return NetworkRegistration(NetworkContext(entry));
    }

    NetworkContext NetworkContextRegistry::GetContext(Identifier id) const noexcept
    {
        const auto found = directory->Entries.find(id);
        return found == directory->Entries.end() ? NetworkContext() : NetworkContext(found->second);
    }

    NetworkContext NetworkContextRegistry::GetContext(std::string_view qualified) const noexcept
    {
        const auto found = directory->Entries.find(Identifier(qualified));
        if (found == directory->Entries.end() || found->second->Name != qualified)
            return {};
        return NetworkContext(found->second);
    }

    NetworkContext NetworkContextRegistry::FindService(Identifier service) const noexcept
    {
        NetworkContext match;
        for (const auto& [id, entry] : directory->Entries)
        {
            if (std::ranges::binary_search(entry->Options.Services, service))
            {
                if (match)
                    return {};
                match = NetworkContext(entry);
            }
        }
        return match;
    }

    std::vector<NetworkContext> NetworkContextRegistry::GetContexts(Identifier service) const
    {
        std::vector<NetworkContext> result;
        for (const auto& [id, entry] : directory->Entries)
        {
            if (!service || std::ranges::binary_search(entry->Options.Services, service))
                result.push_back(NetworkContext(entry));
        }
        return result;
    }

    NetworkContext::NetworkContext(const std::shared_ptr<detail::Context>& entry) noexcept :
        context(entry),
        id(entry->ID)
    {
    }

    std::shared_ptr<detail::Context> NetworkContext::Lock() const noexcept
    {
        auto entry = context.lock();
        if (entry && !entry->Parent.expired())
            return entry;
        return {};
    }

    NetworkContext::operator bool() const noexcept
    {
        return Lock() != nullptr;
    }

    std::string NetworkContext::GetName() const
    {
        const auto entry = Lock();
        return entry ? entry->Name : std::string();
    }

    NetworkState NetworkContext::GetState() const noexcept
    {
        const auto entry = Lock();
        return entry && entry->Host ? entry->Host->GetState() : NetworkState::Closed;
    }

    Transport NetworkContext::GetCapabilities() const noexcept
    {
        const auto entry = Lock();
        return entry ? entry->Options.Capabilities : Transport::None;
    }

    std::size_t NetworkContext::GetMaxUDPPacket() const noexcept
    {
        const auto entry = Lock();
        return entry && Supports(entry->Options.Capabilities, Transport::UDP) ? entry->Datagrams.MaxPacketSize : 0;
    }

    Transport NetworkContext::GetDefaultTransport() const noexcept
    {
        const auto entry = Lock();
        return entry ? entry->Options.DefaultTransport : Transport::None;
    }

    Transport NetworkContext::GetTransports() const noexcept
    {
        const auto entry = Lock();
        return entry && entry->Host ? entry->Host->GetProtocols() : Transport::None;
    }

    bool NetworkContext::HasService(Identifier service) const noexcept
    {
        const auto entry = Lock();
        return entry && std::ranges::binary_search(entry->Options.Services, service);
    }

    std::shared_ptr<const NetworkProperties> NetworkContext::GetProperties() const noexcept
    {
        const auto entry = Lock();
        return entry ? entry->Properties : nullptr;
    }

    std::shared_ptr<const Server> NetworkContext::GetServer() const noexcept
    {
        const auto entry = Lock();
        return entry && entry->Host ? entry->Host->GetServer() : nullptr;
    }

    std::shared_ptr<const LocalServer> NetworkContext::GetLocalServer() const noexcept
    {
        const auto view = GetServer();
        if (!view || !view->IsLocal())
            return {};
        return std::static_pointer_cast<const LocalServer>(view);
    }

    std::shared_ptr<const LocalClient> NetworkContext::GetLocalClient() const noexcept
    {
        const auto entry = Lock();
        return entry && entry->Host ? entry->Host->GetLocalClient() : nullptr;
    }

    PacketListener NetworkContext::GetPacketListener() const noexcept
    {
        const auto entry = Lock();
        return entry ? entry->Receiver->GetPacketListener() : PacketListener();
    }

    ConnectionListener NetworkContext::GetConnectionListener() const noexcept
    {
        const auto entry = Lock();
        return entry ? entry->Receiver->GetConnectionListener() : ConnectionListener();
    }

    NetworkRegistration::NetworkRegistration(NetworkContext view) noexcept :
        context(std::move(view))
    {
    }

    NetworkRegistration::NetworkRegistration(NetworkRegistration&& other) noexcept :
        context(std::exchange(other.context, {}))
    {
    }

    NetworkRegistration& NetworkRegistration::operator=(NetworkRegistration&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            context = std::exchange(other.context, {});
        }
        return *this;
    }

    NetworkRegistration::~NetworkRegistration()
    {
        Reset();
    }

    void NetworkRegistration::Reset() noexcept
    {
        if (auto entry = std::exchange(context, {}).Lock())
        {
            if (auto parent = entry->Parent.lock())
                parent->Remove(std::move(entry));
        }
    }

    Result NetworkRegistration::Update(NetworkProperties properties)
    {
        const auto entry = context.Lock();
        if (!entry)
            return std::unexpected(Error::Closed);
        if (properties.Values.contains(Identifier()))
            return std::unexpected(Error::InvalidName);
        if (entry->Properties->Values != properties.Values)
        {
            entry->Properties = std::make_shared<const NetworkProperties>(std::move(properties));
            NetworkContextUpdated event;
            event.Context = context;
            entry->Parent.lock()->Publish(event);
        }
        return {};
    }

    Result NetworkRegistration::Listen(const Endpoint& address, Transport transports, bool dedicated)
    {
        return Open(address, transports, true, dedicated);
    }

    Result NetworkRegistration::Connect(const Endpoint& address, Transport transports)
    {
        return Open(address, transports, false, false);
    }

    Result NetworkRegistration::Open(const Endpoint& address, Transport transports, bool listen, bool dedicated)
    {
        const auto entry = context.Lock();
        if (!entry)
            return std::unexpected(Error::Closed);
        if (entry->Host && entry->Host->GetState() != NetworkState::Closed)
            return std::unexpected(Error::AlreadyOpen);
        const auto& policy = entry->Options;
        if (transports == Transport::None)
            transports = policy.DefaultTransport;
        if (!Supports(policy.Capabilities, transports))
            return std::unexpected(Error::UnsupportedTransport);
        if (address.Address.empty() || (!listen && !address.Port))
            return std::unexpected(Error::InvalidEndpoint);
        const detail::OpenOptions options = { entry->ID, address, transports, policy.DefaultTransport, policy.MaxClients, policy.Timeout, listen, entry->Datagrams, dedicated, entry->Security };
        auto host = detail::TransportHost::Open(options, entry->Receiver);
        if (!host)
            return std::unexpected(host.error());
        entry->Host = std::move(*host);
        return {};
    }

    Result NetworkRegistration::Advertise(const Packet* packet)
    {
        const auto entry = context.Lock();
        const auto host = entry ? entry->Host : nullptr;
        if (!host || host->GetState() != NetworkState::Listening)
            return std::unexpected(Error::Closed);
        return host->Advertise(packet);
    }

    bool NetworkRegistration::Disconnect(const Connection& peer)
    {
        const auto entry = context.Lock();
        auto host = peer.transport.lock();
        return entry && host && entry->Host == host && host->Disconnect(peer.peer);
    }

    void NetworkRegistration::Close() noexcept
    {
        const auto entry = context.Lock();
        if (entry && entry->Host)
            std::exchange(entry->Host, {})->Close();
    }
}
