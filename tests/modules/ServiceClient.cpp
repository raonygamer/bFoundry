#include <foundry/Mod.hpp>

#include <cstddef>

namespace
{
    using namespace foundry;

    // Pin the loader prefix independently of the runtime build.
    static_assert(ModABIVersion == 94);
    static_assert(sizeof(ModServices) == 5 * sizeof(void*));
    static_assert(offsetof(ModModule, Create) == 8 + 3 * sizeof(void*));
    static_assert(offsetof(ModModule, Stop) == 8 + 5 * sizeof(void*));

    /// Original service prefix understood by this module.
    struct Counter
    {
        static constexpr const char* Name = "example:counter";
        static constexpr std::uint32_t Version = 1;
        void* Owner;
        void (*Record)(void*, std::uint32_t) noexcept;
    };

    /// Optional service absent from the first runtime and incompatible in the next.
    struct Optional
    {
        static constexpr const char* Name = "example:optional";
        static constexpr std::uint32_t Version = 1;
        std::uint32_t Value;
    };

    /// Built without linking bFoundry, bRunner or bJIT.
    class Client final : public Mod
    {
    public:
        static constexpr auto Required = Require<Counter, Log>;

        void OnLoad() override
        {
            const auto& counter = services.Get<Counter>();
            counter.Record(counter.Owner, services.Find<Optional>() ? 9 : 1);
        }

        void OnUnload() noexcept override
        {
            const auto& counter = services.Get<Counter>();
            counter.Record(counter.Owner, 2);
        }
    };
}

FOUNDRY_MOD(Client)
