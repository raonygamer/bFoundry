#include <foundry/network/PacketReceiver.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>
#include <map>
#include <utility>

namespace foundry::network::detail
{
    /// Routes by packet ID, retaining the complete name and type for registration checks.
    /// Each binding owns its own decoder so unloading the first subscriber cannot
    /// leave the next subscriber calling code from an unloaded library.
    class ListenerTable final : public std::enable_shared_from_this<ListenerTable>
    {
        /// One subscriber and the code that belongs to its module.
        struct Entry
        {
            const ModIdentity* Owner = nullptr;                 ///< Checked until module detach.
            ConnectionListener::Handler ConnectionChanged = {}; ///< Optional peer handler.
            PacketListener::Handler Raw = {};                   ///< Optional raw packet observer.
            std::string Name = {};                              ///< Qualified name of a typed observer.
            std::uint16_t Version = 0;                          ///< Exact revision.
            const std::type_info* Type = nullptr;               ///< Checked before sharing a decoder.
            PacketListener::Decoder Decode = nullptr;           ///< Decoder in this module.
            PacketListener::TypedHandler Typed = {};            ///< Handler for the decoded object.
        };

        using Group = std::map<std::uint64_t, std::shared_ptr<Entry>>; ///< In subscription order.

    public:
        /// @param check Loader's identity check.
        explicit ListenerTable(PacketReceiver::OwnerCheck check) :
            active(std::move(check))
        {
        }

        /// @param self Observer identity.
        /// @param handler Listener for a peer change.
        /// @return Connection binding or registration error.
        PacketListener::Binding Connect(const ModIdentity& self, ConnectionListener::Handler handler)
        {
            if (!handler)
                return std::unexpected(Error::InvalidOptions);
            return Add(connections, { .Owner = &self, .ConnectionChanged = std::move(handler) });
        }

        /// @param self Observer identity.
        /// @param handler Observer for all application packets.
        /// @return Raw binding or registration error.
        PacketListener::Binding Observe(const ModIdentity& self, PacketListener::Handler handler)
        {
            if (!handler)
                return std::unexpected(Error::InvalidOptions);
            return Add(raw, { .Owner = &self, .Raw = std::move(handler) });
        }

        /// @param self Subscriber.
        /// @param name Complete packet name.
        /// @param id Wire identifier.
        /// @param version Payload revision.
        /// @param type Concrete payload.
        /// @param decode Observer's own decoder.
        /// @param handler Handler borrowing the decoded object.
        /// @return A subscription when the decoder can be shared safely.
        PacketListener::Binding Bind(const ModIdentity& self, std::string_view name, Identifier id, std::uint16_t version, const std::type_info& type, PacketListener::Decoder decode, PacketListener::TypedHandler handler)
        {
            if (!id || id != Identifier(name) || !version)
                return std::unexpected(Error::InvalidName);
            if (!active || !active(self))
                return std::unexpected(Error::InvalidOwner);
            auto& slot = typed[id];
            if (!slot)
                slot = std::make_shared<Group>();
            auto& group = *slot;
            for (const auto& [serial, existing] : group)
            {
                if (existing->Name != name || (existing->Version == version && *existing->Type != type))
                    return std::unexpected(Error::NameInUse);
            }
            return Add(group, { .Owner = &self, .Name = std::string(name), .Version = version, .Type = &type, .Decode = decode, .Typed = std::move(handler) });
        }

        /// @param event Logical peer change.
        void Notify(const ConnectionEvent& event) const
        {
            Visit(connections, nextID, [&](const Entry& entry)
            {
                entry.ConnectionChanged(event);
            });
        }

        /// @param view Received bytes, borrowed through delivery.
        /// @param source Reply target.
        /// @param via Negotiated transport used.
        void Receive(const PacketView& view, const Connection& source, Transport via) const
        {
            const auto limit = nextID;
            Visit(raw, limit, [&](const Entry& entry)
            {
                entry.Raw(view, source, via);
            });

            const auto found = typed.find(view.Type);
            if (found == typed.end())
                return;
            // Keep only the original group alive if a receiver replaces the type.
            const auto group = found->second;
            for (const auto& [serial, entry] : *group)
            {
                if (serial >= limit || entry->Version != view.Version)
                    continue;
                const auto decoder = entry;
                auto deliver = [&](const Packet& packet)
                {
                    Visit(*group, limit, [&](const Entry& listener)
                    {
                        if (listener.Version == view.Version)
                            listener.Typed(packet, source, via);
                    });
                };
                try
                {
                    decoder->Decode(view, std::ref(deliver));
                }
                catch (...)
                {
                    Logger::Error("network: decoder {} threw", decoder->Name);
                }
                return;
            }
        }

        /// @param id Subscription serial.
        /// @return Whether it still belongs to a live observer.
        bool Contains(std::uint64_t id) const noexcept
        {
            return connections.contains(id) || raw.contains(id) || std::ranges::any_of(typed, [id](const auto& group)
            {
                return group.second->contains(id);
            });
        }

        /// @param id Nonzero to remove one token.
        /// @param owner Remove all subscriptions from this mod when present.
        void Remove(std::uint64_t id, const ModIdentity* owner = nullptr) noexcept
        {
            // Destroy captures only after unlinking them. They can own other tokens.
            for (;;)
            {
                auto entry = Take(connections, id, owner);
                if (!entry)
                    entry = Take(raw, id, owner);
                if (!entry)
                {
                    for (auto it = typed.begin(); it != typed.end(); ++it)
                    {
                        entry = Take(*it->second, id, owner);
                        if (entry)
                        {
                            if (it->second->empty())
                                typed.erase(it);
                            break;
                        }
                    }
                }
                if (!entry || id)
                    return;
            }
        }

        /// Refuses new registrations before tearing down captures.
        void Close() noexcept
        {
            active = {};
            Remove(0);
        }

    private:
        /// @param group Dispatch list.
        /// @param entry Observer being installed.
        /// @return Binding when both mod and context are live.
        PacketListener::Binding Add(Group& group, Entry entry)
        {
            if (!active)
                return std::unexpected(Error::Closed);
            if (!active(*entry.Owner))
                return std::unexpected(Error::InvalidOwner);
            const auto serial = nextID++;
            group.emplace(serial, std::make_shared<Entry>(std::move(entry)));
            return Subscription(weak_from_this(), serial);
        }

        /// @param group Dispatch list.
        /// @param id Token, zero for owner or context cleanup.
        /// @param owner Optional unloading mod.
        /// @return Detached callback, or empty when none match.
        static std::shared_ptr<Entry> Take(Group& group, std::uint64_t id, const ModIdentity* owner)
        {
            const auto found = id ? group.find(id) : std::ranges::find_if(group, [owner](const auto& item)
            {
                return !owner || item.second->Owner == owner;
            });
            if (found == group.end())
                return {};
            return std::move(group.extract(found).mapped());
        }

        /// @tparam Callback Synchronous handler adapter.
        /// @param group Stable dispatch list.
        /// @param limit First subscription created after delivery started.
        /// @param call Visitor that may release any token, including itself.
        template <typename Callback>
        static void Visit(const Group& group, std::uint64_t limit, Callback call)
        {
            std::uint64_t previous = 0;
            for (;;)
            {
                const auto at = group.upper_bound(previous);
                if (at == group.end() || at->first >= limit)
                    return;
                previous = at->first;
                const auto entry = at->second;
                try
                {
                    call(*entry);
                }
                catch (...)
                {
                    Logger::Error("network: listener {} threw", previous);
                }
            }
        }

        PacketReceiver::OwnerCheck active;                  ///< Cleared before teardown.
        std::uint64_t nextID = 1;                           ///< Independent of transport restarts.
        Group connections;                                  ///< Peer handlers.
        Group raw;                                          ///< All application packets.
        std::map<Identifier, std::shared_ptr<Group>> typed; ///< Subscribers by stable wire code.
    };
}

namespace foundry::network
{
    Subscription::Subscription(std::weak_ptr<detail::ListenerTable> table, std::uint64_t serial) noexcept :
        listeners(std::move(table)),
        id(serial)
    {
    }

    Subscription::Subscription(Subscription&& other) noexcept :
        listeners(std::move(other.listeners)),
        id(std::exchange(other.id, 0))
    {
    }

    Subscription& Subscription::operator=(Subscription&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            listeners = std::move(other.listeners);
            id = std::exchange(other.id, 0);
        }
        return *this;
    }

    Subscription::~Subscription()
    {
        Reset();
    }

    void Subscription::Reset() noexcept
    {
        if (const auto table = listeners.lock(); table && id)
            table->Remove(std::exchange(id, 0));
        listeners.reset();
    }

    Subscription::operator bool() const noexcept
    {
        const auto table = listeners.lock();
        return table && id && table->Contains(id);
    }

    PacketListener::PacketListener(std::weak_ptr<detail::ListenerTable> table) noexcept :
        listeners(std::move(table))
    {
    }

    PacketListener::Binding PacketListener::Subscribe(const ModIdentity& self, Handler handler) const
    {
        if (const auto table = listeners.lock())
            return table->Observe(self, std::move(handler));
        return std::unexpected(Error::Closed);
    }

    PacketListener::Binding PacketListener::Bind(const ModIdentity& self, std::string_view name, Identifier id, std::uint16_t version, const std::type_info& type, Decoder decode, TypedHandler handler) const
    {
        if (const auto table = listeners.lock())
            return table->Bind(self, name, id, version, type, decode, std::move(handler));
        return std::unexpected(Error::Closed);
    }

    ConnectionListener::ConnectionListener(std::weak_ptr<detail::ListenerTable> table) noexcept :
        listeners(std::move(table))
    {
    }

    std::expected<Subscription, Error> ConnectionListener::Subscribe(const ModIdentity& self, Handler handler) const
    {
        if (const auto table = listeners.lock())
            return table->Connect(self, std::move(handler));
        return std::unexpected(Error::Closed);
    }

    PacketReceiver::PacketReceiver(OwnerCheck active) :
        listeners(std::make_shared<detail::ListenerTable>(std::move(active)))
    {
    }

    PacketReceiver::~PacketReceiver()
    {
        Close();
    }

    PacketListener PacketReceiver::GetPacketListener() const noexcept
    {
        return PacketListener(listeners);
    }

    ConnectionListener PacketReceiver::GetConnectionListener() const noexcept
    {
        return ConnectionListener(listeners);
    }

    void PacketReceiver::Receive(const PacketView& view, const Connection& source, Transport via) const
    {
        const auto table = listeners;
        table->Receive(view, source, via);
    }

    void PacketReceiver::Notify(const ConnectionEvent& event) const
    {
        const auto table = listeners;
        table->Notify(event);
    }

    void PacketReceiver::Detach(const ModIdentity& self) noexcept
    {
        listeners->Remove(0, &self);
    }

    void PacketReceiver::Close() noexcept
    {
        listeners->Close();
    }
}
