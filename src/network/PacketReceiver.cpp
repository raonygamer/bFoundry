#include <foundry/network/PacketReceiver.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>
#include <map>
#include <utility>
#include <vector>

namespace foundry::network::detail
{
    /// One subscriber and the code that belongs to its module.
    struct ListenerBinding
    {
        std::weak_ptr<ListenerTable> Table = {};            ///< Cleared on revocation, even during dispatch.
        const ModIdentity* Owner = nullptr;                 ///< Checked until module detach.
        ConnectionListener::Handler ConnectionChanged = {}; ///< Optional peer handler.
        PacketListener::Handler Raw = {};                   ///< Optional raw packet observer.
        std::string Name = {};                              ///< Qualified name of a typed observer.
        std::uint16_t Version = 0;                          ///< Exact revision.
        const std::type_info* Type = nullptr;               ///< Checked before sharing a decoder.
        PacketListener::Decoder Decode = nullptr;           ///< Decoder in this module.
        PacketListener::TypedHandler Typed = {};            ///< Handler for the decoded object.
    };

    /// Routes by packet ID and revision. Only listeners with the same concrete
    /// type object borrow the same decoded packet. Hidden types in independent
    /// libraries can still read the same bytes without crossing a C++ ABI.
    /// Each binding owns its own decoder so unloading the first subscriber cannot
    /// leave the next subscriber calling code from an unloaded library.
    class ListenerTable final : public std::enable_shared_from_this<ListenerTable>
    {
        using Group = std::map<std::uint64_t, std::shared_ptr<ListenerBinding>>; ///< In subscription order.

        /// Decoder groups for one wire ID are visited in order of registration.
        /// The serial keeps that order stable when callbacks replace an entire group.
        struct Route
        {
            Identifier ID;       ///< Wire identifier.
            std::uint64_t First; ///< First registration in this group, never reused.

            /// @param other Another route.
            /// @return Order by identifier, then original registration.
            auto operator<=>(const Route& other) const noexcept = default;
        };

        /// A disconnect caused by an admission callback follows that admission
        /// for every other observer, including subscribers later in the list.
        struct Notification
        {
            ConnectionEvent Event; ///< Queued change, independent of socket lifetime.
            std::uint64_t Limit;   ///< Newer listeners did not exist at notification time.
        };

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
            Group* matching = nullptr;
            for (auto it = typed.lower_bound({ id, 0 }); it != typed.end() && it->first.ID == id; ++it)
            {
                auto& group = *it->second;
                const auto& existing = *group.begin()->second;
                if (existing.Name != name)
                    return std::unexpected(Error::NameInUse);
                if (existing.Version != version)
                    continue;

                // A private RTTI symbol can differ across shared libraries even
                // with the same header. Use identity only to share a decoder.
                if (existing.Type == &type)
                    matching = &group;
                else if (std::ranges::any_of(group, [&](const auto& item)
                {
                    return item.second->Owner == &self;
                }))
                    return std::unexpected(Error::NameInUse);
            }

            ListenerBinding entry = { .Owner = &self, .Name = std::string(name), .Version = version, .Type = &type, .Decode = decode, .Typed = std::move(handler) };
            if (matching)
                return Add(*matching, std::move(entry));
            const Route route = { id, nextID };
            auto group = std::make_shared<Group>();
            auto subscription = Add(*group, std::move(entry));
            if (subscription)
                typed.emplace(route, std::move(group));
            return subscription;
        }

        /// @param event Logical peer change.
        void Notify(const ConnectionEvent& event)
        {
            if (notifying)
            {
                queued.push_back({ event, nextID });
                return;
            }
            const auto publish = [&](const ConnectionEvent& change, std::uint64_t limit)
            {
                Visit(connections, limit, [&](const ListenerBinding& entry)
                {
                    entry.ConnectionChanged(change);
                });
            };
            notifying = true;
            publish(event, nextID);
            for (std::size_t index = 0; index < queued.size(); ++index)
            {
                // A listener can queue another change and reallocate the vector.
                const auto pending = std::move(queued[index]);
                publish(pending.Event, pending.Limit);
            }
            queued.clear();
            notifying = false;
        }

        /// @param view Received bytes, borrowed through delivery.
        /// @param source Reply target.
        /// @param via Negotiated transport used.
        void Receive(const PacketView& view, const Connection& source, Transport via) const
        {
            const auto limit = nextID;
            Visit(raw, limit, [&](const ListenerBinding& entry)
            {
                entry.Raw(view, source, via);
            });

            Route previous = { view.Type, 0 };
            for (;;)
            {
                const auto found = typed.upper_bound(previous);
                if (found == typed.end() || found->first.ID != view.Type || found->first.First >= limit)
                    return;
                previous = found->first;
                // Delivery may remove this group, later groups or the context.
                const auto group = found->second;
                const auto& [serial, first] = *group->begin();
                if (serial >= limit || first->Version != view.Version)
                    continue;
                const auto decoder = first;
                auto deliver = [&](const Packet& packet)
                {
                    Visit(*group, limit, [&](const ListenerBinding& listener)
                    {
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
            }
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
        PacketListener::Binding Add(Group& group, ListenerBinding entry)
        {
            if (!active)
                return std::unexpected(Error::Closed);
            if (!active(*entry.Owner))
                return std::unexpected(Error::InvalidOwner);
            const auto serial = nextID++;
            entry.Table = weak_from_this();
            auto binding = std::make_shared<ListenerBinding>(std::move(entry));
            group.emplace(serial, binding);
            return Subscription(binding, serial);
        }

        /// @param group Dispatch list.
        /// @param id Token, zero for owner or context cleanup.
        /// @param owner Optional unloading mod.
        /// @return Detached callback, or empty when none match.
        static std::shared_ptr<ListenerBinding> Take(Group& group, std::uint64_t id, const ModIdentity* owner)
        {
            const auto found = id ? group.find(id) : std::ranges::find_if(group, [owner](const auto& item)
            {
                return !owner || item.second->Owner == owner;
            });
            if (found == group.end())
                return {};
            auto binding = std::move(group.extract(found).mapped());
            binding->Table.reset();
            return binding;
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

        PacketReceiver::OwnerCheck active;             ///< Cleared before teardown.
        std::uint64_t nextID = 1;                      ///< Independent of transport restarts.
        bool notifying = false;                        ///< A peer change is currently being delivered.
        std::vector<Notification> queued;              ///< Used only for reentrant peer callbacks.
        Group connections;                             ///< Peer handlers.
        Group raw;                                     ///< All application packets.
        std::map<Route, std::shared_ptr<Group>> typed; ///< One group per wire ID, revision and concrete type.
    };
}

namespace foundry::network
{
    Subscription::Subscription(std::weak_ptr<detail::ListenerBinding> entry, std::uint64_t serial) noexcept :
        binding(std::move(entry)),
        id(serial)
    {
    }

    Subscription::Subscription(Subscription&& other) noexcept :
        binding(std::move(other.binding)),
        id(std::exchange(other.id, 0))
    {
    }

    Subscription& Subscription::operator=(Subscription&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            binding = std::move(other.binding);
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
        // Detach revokes the binding on the title thread. A forgotten token's
        // destructor can subsequently run on the library-unload worker.
        const auto entry = std::exchange(binding, {}).lock();
        const auto serial = std::exchange(id, 0);
        if (entry && serial)
        {
            if (const auto table = entry->Table.lock())
                table->Remove(serial);
        }
    }

    Subscription::operator bool() const noexcept
    {
        const auto entry = binding.lock();
        return entry && !entry->Table.expired();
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
