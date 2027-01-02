# Mod SDK

ABI 94 separates the [loader](../include/foundry/Mod.hpp) from [service contracts](../include/foundry/Services.hpp). Rebuild ABI 93 mods once. Changing their manifest alone cannot update the compiled entry points.

## A standalone mod

Create the package as shown in the [build example](../README.md). A service-only project can include [FoundryMod.cmake](../cmake/FoundryMod.cmake) directly, link `bFoundry::ModSDK` and call `foundry_add_mod`. This target requires C++23 and has no engine library dependencies.

```cpp
#include <foundry/Mod.hpp>

class Example final : public foundry::Mod
{
public:
    static constexpr auto Required = foundry::Require<foundry::Log>;

    void OnLoad() override
    {
        services.Get<foundry::Log>().Info("example active");
    }

    void OnUnload() noexcept override
    {
        services.Get<foundry::Log>().Info("example stopped");
    }
};

FOUNDRY_MOD(Example)
```

The macro exports the query function once per library. The loader checks the compiled namespace, entry table and required services before construction. Each activation creates a fresh instance inside the mod library. Keep state on that instance. The constructor runs before service binding. Use `services.ID` and `services.Namespace` from `OnLoad` onwards.

Throw from `OnLoad` to reject startup. The SDK catches exceptions in the mod library. The loader withdraws registrations before destroying the failed instance. Only successful activations receive `OnUnload`. Use members with destructors for resources that also need cleanup after partial startup.

## Sharing a service

Put the contract in a header shared by both mods. This example belongs to a package with the namespace `score`.

```cpp
#include <cstdint>

struct Score
{
    static constexpr const char* Name = "score:points";
    static constexpr std::uint32_t Version = 1;

    const void* Owner;
    std::uint32_t (*Read)(const void*) noexcept;
};
```

The provider keeps the table alive as a member. In `OnLoad`, set its fields and call `services.Publish(table)`. A false return indicates rejection. Publication is synchronous and restricted to the provider's own namespace during startup. The same name can expose several revisions, each at most once.

The consumer declares the provider in its manifest's `dependencies` by ID or UUID. The loader imports only direct dependencies whose package versions match. Services are available when their provider has started. A required consumer declares `static constexpr auto Required = foundry::Require<Score>;` and uses `services.Get<Score>()`. For an optional integration, mark the package dependency optional and use `services.Find<Score>()`. The pointer is null if no compatible service was available at activation. The loader keeps the provider alive through consumer teardown. Resolve once and cache the table for repeated calls.

```cpp
if (const auto* score = services.Find<Score>())
    points = score->Read(score->Owner);
```

Keep table fields to fixed-width values, opaque pointers and function pointers with defined ownership, calling thread and lifetime. Never pass exceptions or transfer ownership of standard library objects across the boundary. Each library frees what it allocates. Document whether service callbacks can run concurrently and stop workers before releasing a borrowed table.

## Compatibility

The manifest's `api_version` and the library's query version select the loader contract. Package dependency ranges select releases. Each service separately checks its qualified name, exact revision and minimum table size. Keep existing fields at their offsets and preserve behaviour. Append operations past the old table size without reusing padding. Older consumers can read the original prefix. Consumers built with a larger table require that size. For optional additions, a separate service keeps the old baseline usable. Change the service revision when changing an existing contract. Providers can publish multiple revisions during migration.

## Porting native mods

The following facilities depend on native C++ layouts and a compatible compiler and SDK. These contracts have separate revisions. A revision change may require rebuilding their consumers. The loader cannot repair missing symbols from a directly linked shared library.

| Former entry point | ABI 94 |
| --- | --- |
| Manual query, Start, Stop and global instance | Derive from `foundry::Mod`, implement `OnLoad`, optionally implement `OnUnload`, export with `FOUNDRY_MOD` |
| `Mod::Initialize(context)` | Require [Native](../include/foundry/Native.hpp) and call `auto& context = services.Get<foundry::Native>().Open();` once in `OnLoad` |
| `context.Graphics`, `DrawOrder`, `DrawViews` | Require [SceneAPI](../include/foundry/graphics/SceneAPI.hpp) and call `services.Get<foundry::graphics::SceneAPI>().Attach(producer, order, views)` |
| `context.Filters` | Call `services.Get<foundry::graphics::SceneAPI>().Attach(filters, order)` |

Link `bFoundry::SDK` for direct access to the engine libraries. The native context still provides the package paths, title hooks, symbols, identity, runner and host. Check the result of each scene attachment and retain producers and filters as members. BLACK and mods submit through the same [scene composition](renderer-api.md).

On live disable, the loader withdraws owned hooks and scene registrations. A worker waits for outstanding title hooks. The title thread then runs teardown and another worker closes the library. If draining times out, the instance and its dependencies stay resident until shutdown. Release any subscriptions and observers acquired outside these registrations yourself.
