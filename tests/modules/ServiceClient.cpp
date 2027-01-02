#include <black/Symbols.hpp>
#include <foundry/Game.hpp>
#include <foundry/Mod.hpp>
#include <foundry/Package.hpp>
#include <foundry/graphics/Device.hpp>
#include <foundry/graphics/FilterAPI.hpp>
#include <foundry/graphics/SceneAPI.hpp>

#if __has_include(<foundry/Native.hpp>)
#error The standalone SDK must not include the linked engine
#endif

#include <cstddef>

namespace
{
    using namespace foundry;

    // Pin the loader prefix independently of the runtime build.
    static_assert(ModABIVersion.Pack() == 94);
    static_assert(sizeof(ModServices) == 5 * sizeof(void*));
    static_assert(offsetof(ModModule, Create) == 8 + 3 * sizeof(void*));
    static_assert(offsetof(ModModule, Stop) == 8 + 5 * sizeof(void*));

    /// Original service prefix understood by this module.
    struct Counter
    {
        static constexpr const char* Name = "example:counter";
        static constexpr foundry::Version Version = { 1, 3, 2 };
        void* Owner;
        void (*Record)(void*, std::uint32_t) noexcept;
    };

    // Keep the standalone tables usable without any engine headers.
    static_assert(ServiceOf<Package>().Size && ServiceOf<graphics::Device>().Size && ServiceOf<graphics::FilterAPI>().Size);

    /// Built without linking bFoundry, bRunner or bJIT.
    class Client final : public Mod
    {
    public:
        static constexpr auto Required = Require<Counter, Log, Symbols>;

        void OnLoad() override
        {
            const auto& counter = services.Get<Counter>();
            const auto& symbols = services.Get<Symbols>();
            constexpr black::symbols::Symbol Local = { "client::local", 0x100000, "AA BB", true };
            if (!symbols.Resolve(black::symbols::Game::Current) || symbols.Resolve(Local) != Local.Address + 32 || symbols.Resolve(Local.Address, "CC"))
                throw std::runtime_error("incorrect symbol resolution");
            counter.Record(counter.Owner, services.Find<graphics::SceneAPI>() ? 9 : 1);
        }

        void OnUnload() noexcept override
        {
            const auto& counter = services.Get<Counter>();
            counter.Record(counter.Owner, 2);
        }
    };
}

FOUNDRY_MOD(Client)
