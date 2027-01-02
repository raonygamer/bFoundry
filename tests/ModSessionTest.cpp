#include <foundry/mods/ModSession.hpp>
#include <runner/platform/SharedLibrary.hpp>
#include <runner/tests/Suite.hpp>

#include <memory>
#include <stdexcept>

namespace
{
    using namespace foundry;
    using mods::ModSession;

    /// Newer provider retains the original prefix and appends an operation.
    struct Extended
    {
        static constexpr const char* Name = "example:counter";
        static constexpr std::uint32_t Version = 1;
        void* Owner;
        void (*Record)(void*, std::uint32_t) noexcept;
        void (*Reset)(void*) noexcept;
    };

    struct Optional
    {
        static constexpr const char* Name = "example:optional";
        static constexpr std::uint32_t Version = 2;
        std::uint32_t Value;
    };

    const runner::tests::Suite Binary(BRUNNER_TEST_NAME, "One client library against two different service sets", []
    {
        auto library = runner::platform::SharedLibrary::Open(FOUNDRY_TEST_MODULE);
        if (!library)
            throw std::runtime_error(library.error());
        const auto query = library->FindFunction<QueryMod>(QueryModSymbol);
        if (!query)
            throw std::runtime_error("client entry point missing");
        RUNNER_CHECK(!query(93));
        const auto* entry = query(ModABIVersion);
        if (!entry || !entry->IsCompatible())
            throw std::runtime_error("invalid client entry table");
        for (bool extra : { false, true })
        {
            std::uint32_t sequence = 0;
            ModSession session("client", "client");
            auto counter = std::make_shared<Extended>();
            counter->Owner = &sequence;
            counter->Record = [](void* owner, std::uint32_t value) noexcept
            {
                auto& result = *static_cast<std::uint32_t*>(owner);
                result = 10 * result + value;
            };
            session.Provide(counter, [&]
            {
                sequence = 10 * sequence + 3;
            });
            if (extra)
                session.Provide(std::make_shared<Optional>());
            RUNNER_CHECK(session.Start(*entry));
            RUNNER_CHECK(sequence == 1);
            session.Withdraw();
            RUNNER_CHECK(sequence == 13);
            session.Stop();
            session.Stop();
            RUNNER_CHECK(sequence == 132);
        }
        ModSession missing("client", "client");
        RUNNER_CHECK(!missing.Start(*entry));
        auto invalid = *entry;
        invalid.Size -= 1;
        RUNNER_CHECK(!invalid.IsCompatible());
        invalid = *entry;
        invalid.Required = nullptr;
        RUNNER_CHECK(!invalid.IsCompatible());
    });

    struct Value
    {
        static constexpr const char* Name = "provider:value";
        static constexpr std::uint32_t Version = 1;
        std::uint32_t Number = 42;
    };

    struct WrongVersion : Value
    {
        static constexpr std::uint32_t Version = 2;
    };

    struct TooLarge
    {
        static constexpr const char* Name = Value::Name;
        static constexpr std::uint32_t Version = Value::Version;
        std::uint64_t Number;
    };

    class Provider final : public Mod
    {
        Value value;

        void OnLoad() override
        {
            Optional foreign = {};
            if (!services.Publish(value) || services.Publish(value) || services.Publish(foreign))
                throw std::runtime_error("incorrect service publication");
        }
    };

    class Consumer final : public Mod
    {
    public:
        static constexpr auto Required = Require<Value>;
        static inline unsigned Created = 0;

        Consumer()
        {
            ++Created;
        }

        void OnLoad() override
        {
            if (services.Get<Value>().Number != 42 || services.Find<WrongVersion>() || services.Find<TooLarge>())
                throw std::runtime_error("incorrect service resolution");
        }
    };

    const runner::tests::Suite Contracts(BRUNNER_TEST_NAME, "Preflight checks, namespace ownership and direct imports", []
    {
        Consumer::Created = 0;
        ModSession provider("provider", "provider");
        RUNNER_CHECK(provider.Start(*Mod::Query<Provider>(ModABIVersion, "provider")));
        const auto* entry = Mod::Query<Consumer>(ModABIVersion, "consumer");
        ModSession unrelated("consumer", "consumer");
        RUNNER_CHECK(!unrelated.Start(*entry));
        for (auto incompatible : { ServiceOf<WrongVersion>(), ServiceOf<TooLarge>() })
        {
            ModSession rejected("consumer", "consumer");
            rejected.Import(provider);
            auto request = *entry;
            request.Required = &incompatible;
            RUNNER_CHECK(!rejected.Start(request));
        }
        RUNNER_CHECK(Consumer::Created == 0);
        ModSession consumer("consumer", "consumer");
        consumer.Import(provider);
        RUNNER_CHECK(consumer.Start(*entry));
        ModSession indirect("consumer", "consumer");
        indirect.Import(consumer);
        RUNNER_CHECK(!indirect.Start(*entry));
        RUNNER_CHECK(Consumer::Created == 1);
    });

    class Failing final : public Mod
    {
    public:
        static inline unsigned Sequence = 0;

        void OnLoad() override
        {
            Sequence = 1;
            throw std::runtime_error("expected failure");
        }

        void OnUnload() noexcept override
        {
            Sequence = 9;
        }

        ~Failing() override
        {
            Sequence = Sequence * 10 + 3;
        }
    };

    const runner::tests::Suite Failed(BRUNNER_TEST_NAME, "Failed startup withdraws callbacks before destruction", []
    {
        ModSession session("failure", "failure");
        session.Provide(std::make_shared<Optional>(), []
        {
            Failing::Sequence = Failing::Sequence * 10 + 2;
        });
        RUNNER_CHECK(!session.Start(*Mod::Query<Failing>(ModABIVersion, "failure")));
        session.Stop();
        RUNNER_CHECK(Failing::Sequence == 123);
    });
}
