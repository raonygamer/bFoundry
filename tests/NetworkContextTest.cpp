#include <foundry/Network.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/network/NetworkService.hpp>
#include <runner/tests/Suite.hpp>

#include <stdexcept>
#include <thread>

namespace
{
    using namespace foundry;
    using namespace foundry::network;

    constexpr ModIdentity Provider = { "sample-host", "first", "sample_host" }; ///< Loader instance.
    constexpr ModIdentity Observer = { "notice", "second", "notice" };          ///< Independent subscriber.
    constexpr Identifier Service("shared:session");                             ///< Contract shared by otherwise unrelated mods.
    constexpr Identifier Mode("shared:mode");                                   ///< Local metadata key.

    /// One packet type shared between independent consumers.
    struct Update final : PacketOf<Update>
    {
        static constexpr std::string_view Name = "sample_host:update"; ///< Owned by the provider.
        static inline int Reads = 0;                                   ///< Ensures one decode regardless of subscriber count.
        std::uint32_t Value = 0;                                       ///< Payload.

        /// @copydoc Packet::ReadPayload
        bool ReadPayload(Reader& reader) override
        {
            ++Reads;
            return reader.Read(Value);
        }

        /// @copydoc Packet::WritePayload
        bool WritePayload(Writer& writer) const override
        {
            return writer.Write(Value);
        }
    };

    /// Incompatible C++ type attempting to claim the same revision.
    struct Conflict final : PacketOf<Conflict>
    {
        static constexpr auto Name = Update::Name; ///< Intentional collision.

        /// @copydoc Packet::ReadPayload
        bool ReadPayload(Reader&) override
        {
            return true;
        }

        /// @copydoc Packet::WritePayload
        bool WritePayload(Writer&) const override
        {
            return true;
        }
    };

    /// A consumer that knows the wire layout but declares its own packet type.
    struct ObservedUpdate final : PacketOf<ObservedUpdate>
    {
        static constexpr auto Name = Update::Name; ///< Same wire identifier and revision.
        static inline int Reads = 0;               ///< Number of decodes in this module.
        std::uint16_t Low = 0;                     ///< Low half of the transmitted value.
        std::uint16_t High = 0;                    ///< High half of the transmitted value.

        /// @copydoc Packet::ReadPayload
        bool ReadPayload(Reader& reader) override
        {
            ++Reads;
            return reader.Read(Low) && reader.Read(High);
        }

        /// @copydoc Packet::WritePayload
        bool WritePayload(Writer& writer) const override
        {
            return writer.Write(Low) && writer.Write(High);
        }
    };

    /// An unregistered packet should still reach raw observers.
    struct Unknown final : PacketOf<Unknown>
    {
        static constexpr std::string_view Name = "other:unknown"; ///< No local decoder.

        /// @copydoc Packet::ReadPayload
        bool ReadPayload(Reader&) override
        {
            return true;
        }

        /// @copydoc Packet::WritePayload
        bool WritePayload(Writer&) const override
        {
            return true;
        }
    };

    /// Verifies registration, service discovery and metadata independent of endpoints.
    void TestDirectory()
    {
        events::EventBus events;
        NetworkService service(events);
        auto& registry = service.GetContexts();
        const auto copy = Provider;
        if (registry.Register(Provider, "lobby") || !service.Attach(Provider) || service.Attach(copy) ||
            registry.Register(copy, "lobby") || !service.Attach(Observer))
            throw std::runtime_error("Accepted a copied or inactive identity");
        if (registry.Register(Provider, "notice:lobby") || registry.Register(Provider, "badName") ||
            registry.Register(Provider, "lobby", { .Capabilities = Transport::Both }) ||
            registry.Register(Provider, "lobby", { .DefaultTransport = Transport::TCP }) ||
            registry.Register(Provider, "lobby", { .Services = { Service, Service } }) ||
            registry.Register(Provider, "lobby", { .MaxClients = 0 }))
            throw std::runtime_error("Accepted invalid context name or policy");

        constexpr Identifier Lobby("sample_host:lobby");
        int created = 0;
        int updated = 0;
        int removed = 0;
        auto create = events.Subscribe<NetworkContextCreated>([&](const NetworkContextCreated& event)
        {
            if (event.Context && registry.GetContext(event.Context.GetID()))
                ++created;
        });
        auto update = events.Subscribe<NetworkContextUpdated>([&](const NetworkContextUpdated& event)
        {
            if (event.Context.GetID() == Lobby)
                ++updated;
        });
        auto remove = events.Subscribe<NetworkContextRemoved>([&](const NetworkContextRemoved& event)
        {
            if (!registry.GetContext(event.ID))
                ++removed;
        });
        auto registered = registry.Register(Provider, "lobby", { .Services = { Service } });
        if (!registered || registry.Register(Provider, "lobby") || created != 1)
            throw std::runtime_error("Registration did not enforce owner name uniqueness");
        auto room = registry.GetContext("sample_host:lobby");
        if (!room || room.GetID() != Lobby || room.GetName() != "sample_host:lobby" || !room.HasService(Service) ||
            registry.FindService(Service).GetID() != Lobby || room.GetServer() || room.GetLocalClient() ||
            room.GetState() != NetworkState::Closed || room.GetTransports() != Transport::None ||
            room.GetCapabilities() != Transport::UDP)
            throw std::runtime_error("Incorrect dormant context view");
        {
            auto other = registry.Register(Observer, "lobby", { .Services = { Service } });
            if (!other || registry.FindService(Service) || registry.GetContexts(Service).size() != 2)
                throw std::runtime_error("Selected an ambiguous provider");
        }
        const auto first = room.GetProperties();
        NetworkProperties properties;
        properties.Values[Mode] = std::string("test");
        if (!registered->Update(properties) || !registered->Update(properties) || updated != 1 ||
            first->Get<std::string>(Mode) || room.GetProperties()->Get<bool>(Mode))
            throw std::runtime_error("Metadata snapshots mutated or redundant updates published");
        const auto value = room.GetProperties()->Get<std::string>(Mode);
        if (!value || *value != "test")
            throw std::runtime_error("Local metadata was not published");
        NetworkRegistration owner = std::move(*registered);
        if (*registered || !owner || !room)
            throw std::runtime_error("Moving a registration lost its context");
        service.Detach(Provider);
        if (owner || room || owner.Listen() || owner.Update({}) || removed != 2 || created != 2 || !registry.GetContexts().empty())
            throw std::runtime_error("Loader cleanup did not revoke a registration");
        if (!service.Attach(Provider))
            throw std::runtime_error("Namespace not reusable after stop");
        auto replacement = registry.Register(Provider, "lobby");
        owner.Reset();
        if (room || !replacement || !registry.GetContext(Lobby))
            throw std::runtime_error("Stale handle reached a replacement context");
    }

    /// Verifies in-process dispatch, observer teardown and reentrant replacement.
    void TestListeners()
    {
        events::EventBus events;
        NetworkService service(events);
        service.Attach(Provider);
        service.Attach(Observer);
        auto registration = service.GetContexts().Register(Provider, "room").value();
        const auto room = registration.GetContext();
        const auto packets = room.GetPacketListener();
        int raw = 0;
        int first = 0;
        int second = 0;
        Update::Reads = 0;
        auto all = packets.Subscribe(Observer, [&](const PacketView& view, const Connection& peer, Transport via)
        {
            if (peer.IsLocal() && peer.IsConnected() && via == Transport::UDP && (view.Type == Update::GetID() || view.Type == Unknown::GetID()))
                ++raw;
        });
        if (!all || packets.Register<Update>(Observer, [](const Update&)
        {
        }))
            throw std::runtime_error("Packet registration ignored namespace ownership");
        Subscription once;
        once = packets.Register<Update>(Provider, [&](const Update& packet, const Connection& peer)
        {
            if (peer.IsConnected() && packet.Value == 42)
                ++first;
            once.Reset();
        }).value();
        auto typed = packets.Subscribe<Update>(Observer, [&](const Update& packet)
        {
            if (packet.Value == 42)
                ++second;
        });
        if (!typed || packets.Register<Conflict>(Provider, [](const Conflict&)
        {
        }))
            throw std::runtime_error("Two unrelated C++ payloads shared a decoder");
        const auto disabled = registration.Listen({}, Transport::Both);
        if (disabled || disabled.error() != Error::UnsupportedTransport || room.GetServer())
            throw std::runtime_error("Transport capability was widened");
        if (!registration.Listen() || registration.Listen() || !room.GetLocalClient() ||
            !room.GetLocalServer() || !room.GetLocalServer()->GetClients().empty())
            throw std::runtime_error("In-process player missing or counted as remote");
        const auto player = room.GetLocalClient();
        Update update;
        update.Value = 42;
        if (!player->Send(update) || !player->Send(Unknown()) || player->Send(update, Transport::TCP) || first || raw)
            throw std::runtime_error("Loopback queue or protocol selection failed");
        service.Poll();
        if (first != 1 || second != 1 || Update::Reads != 1 || raw != 2 || once)
            throw std::runtime_error("Expected a single shared decode and raw unknown delivery");
        if (!player->Send(update))
            throw std::runtime_error("Loopback stopped after unsubscribe");
        service.Poll();
        if (first != 1 || second != 2 || Update::Reads != 2)
            throw std::runtime_error("Surviving observer did not retain its decoder");
        service.Detach(Observer);
        if (*all || *typed || packets.Subscribe<Update>(Observer, [](const Update&)
        {
        }))
            throw std::runtime_error("Unloaded observer retained a network callback");
        auto close = packets.Register<Update>(Provider, [&](const Update&)
        {
            registration.Reset();
            service.Poll();
        });
        auto skipped = packets.Register<Update>(Provider, [&](const Update&)
        {
            ++second;
        });
        if (!close || !skipped || !player->Send(update) || !player->Send(update))
            throw std::runtime_error("Could not queue teardown test");
        service.Poll();
        if (*close || *skipped || room || raw != 3 || second != 2 || player->GetConnection().IsConnected() ||
            player->Send(update) || packets.Register<Update>(Provider, [](const Update&)
        {
        }))
            throw std::runtime_error("Removal during dispatch leaked a callback or socket");
    }

    /// Separate libraries can have private C++ types for one wire revision.
    void TestIndependentDecoders()
    {
        events::EventBus events;
        NetworkService service(events);
        service.Attach(Provider);
        service.Attach(Observer);
        auto owner = service.GetContexts().Register(Provider, "decoders").value();
        const auto room = owner.GetContext();
        if (!owner.Listen())
            throw std::runtime_error("Local endpoint unavailable for decoder test");
        const auto packets = room.GetPacketListener();
        int observed = 0;
        int provided = 0;
        Update::Reads = ObservedUpdate::Reads = 0;
        auto observer = [&](const ObservedUpdate& packet)
        {
            if (packet.Low == 0x4321 && packet.High == 0x7654)
                ++observed;
        };
        auto first = packets.Subscribe<ObservedUpdate>(Observer, observer);
        auto provider = packets.Register<Update>(Provider, [&](const Update& packet)
        {
            if (packet.Value == 0x76544321)
                ++provided;
        });
        auto second = packets.Subscribe<ObservedUpdate>(Observer, observer);
        if (!first || !provider || !second)
            throw std::runtime_error("An independent mod could not use its own decoder");
        Update update;
        update.Value = 0x76544321;
        if (!room.GetLocalClient()->Send(update))
            throw std::runtime_error("Could not send to independent decoders");
        service.Poll();
        if (observed != 2 || provided != 1 || Update::Reads != 1 || ObservedUpdate::Reads != 1)
            throw std::runtime_error("Decoded object crossed C++ types or got decoded per subscriber");
        // The first decoder can remove itself and replace a later group. Neither
        // replacement may see the packet that caused the change.
        int replacement = 0;
        auto swap = packets.Subscribe<ObservedUpdate>(Observer, [&](const ObservedUpdate&)
        {
            service.Detach(Observer);
            provider->Reset();
            *provider = packets.Register<Update>(Provider, [&](const Update&)
            {
                ++replacement;
            }).value();
        });
        if (!swap || !room.GetLocalClient()->Send(update))
            throw std::runtime_error("Could not queue decoder replacement");
        service.Poll();
        if (*first || *second || *swap || !*provider || observed != 4 || provided != 1 || replacement)
            throw std::runtime_error("Decoder change leaked delivery into the current packet");
        if (!room.GetLocalClient()->Send(update))
            throw std::runtime_error("Detaching an observer disturbed the provider");
        service.Poll();
        if (observed != 4 || provided != 1 || replacement != 1 || Update::Reads != 2 || ObservedUpdate::Reads != 2)
            throw std::runtime_error("Detached decoder received another packet");
    }

    /// A reloadable observer may leave token destruction to its library finalizer.
    /// The loader must first revoke those tokens on the title thread.
    void TestObserverReload()
    {
        events::EventBus events;
        NetworkService service(events);
        service.Attach(Provider);
        service.Attach(Observer);
        auto owner = service.GetContexts().Register(Provider, "survivor").value();
        const auto room = owner.GetContext();
        if (!owner.Listen())
            throw std::runtime_error("Local endpoint unavailable for reload test");
        const auto packets = room.GetPacketListener();
        unsigned stale = 0;
        unsigned live = 0;
        auto old = packets.Subscribe<Update>(Observer, [&](const Update&)
        {
            ++stale;
        }).value();
        service.Detach(Observer);
        if (old || !service.Attach(Observer))
            throw std::runtime_error("Loader did not revoke the stopped observer");
        auto replacement = packets.Subscribe<Update>(Observer, [&](const Update&)
        {
            ++live;
        }).value();
        {
            std::jthread finalizer([forgotten = std::move(old)]() mutable
            {
                forgotten.Reset();
            });
            for (int i = 0; i < 64; ++i)
            {
                const auto transient = packets.Subscribe<Update>(Provider, [](const Update&)
                {
                });
                if (!transient)
                    throw std::runtime_error("Retired observer blocked a new subscription");
            }
        }
        if (!room.GetLocalClient()->Send(Update()))
            throw std::runtime_error("Failed to queue a packet after reload");
        service.Poll();
        if (!replacement || live != 1 || stale)
            throw std::runtime_error("Library finalizer reached the replacement handler");
    }

    /// @return Zero after exercising both context and endpoint lifetimes.
    int Run()
    {
        TestDirectory();
        TestListeners();
        TestIndependentDecoders();
        TestObserverReload();
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< Public SDK registration and delivery.
}
