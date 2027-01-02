# Mod SDK

ABI 94.0.0 separates the [loader](../sdk/include/foundry/Mod.hpp) from [service contracts](../sdk/include/foundry/Services.hpp). Rebuild ABI 93.0.0 mods once. Changing their manifest alone cannot update the compiled entry points.

## A standalone mod

Create the package as shown in the [build example](../README.md). A service-only project can include [FoundryMod.cmake](../cmake/FoundryMod.cmake) directly, link `bFoundry::SDK` and call `foundry_add_mod`. This target requires C++23 and has no engine library dependencies.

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
#include <foundry/Services.hpp>
#include <cstdint>

struct Score
{
    static constexpr const char* Name = "score:points";
    static constexpr foundry::Version Version = { 1, 0, 0 };

    const void* Owner;
    std::uint32_t (*Read)(const void*) noexcept;
};
```

The provider keeps the table alive as a member. In `OnLoad`, set its fields and call `services.Publish(table)`. A false return indicates rejection. Publication is synchronous and restricted to the provider's own namespace during startup. The same name can expose one table per major version.

The consumer declares the provider in its manifest's `dependencies` by ID or UUID. The loader imports only direct dependencies whose package versions match. Services are available when their provider has started. A required consumer declares `static constexpr auto Required = foundry::Require<Score>;` and uses `services.Get<Score>()`. For an optional integration, mark the package dependency optional and use `services.Find<Score>()`. The pointer is null if no compatible service was available at activation. The loader keeps the provider alive through consumer teardown. Resolve once and cache the table for repeated calls.

```cpp
if (const auto* score = services.Find<Score>())
    points = score->Read(score->Owner);
```

Keep table fields to fixed-width values, opaque pointers and function pointers with defined ownership, calling thread and lifetime. Never pass exceptions or transfer ownership of standard library objects across the boundary. Each library frees what it allocates. Document whether service callbacks can run concurrently and stop workers before releasing a borrowed table.

## Compatibility

The manifest's `api_version` and the library's query version select the loader contract. Package dependency ranges select releases. Each service separately checks its qualified name, matching major, minimum minor and patch pair, and minimum table size. Keep existing fields at their offsets and preserve behaviour. Append operations past the old table size without reusing padding. Older consumers can read the original prefix. Consumers built with a larger table require that size. For optional additions, a separate service keeps the old baseline usable. Increment the major for an incompatible change. A 1.4.0 provider can satisfy 1.3.9, provided it implements the requested prefix. A 1.3.8 or 2.0.0 provider cannot. Providers can publish multiple revisions during migration.

The runtime and SDK release is 2.0.0. Use `"api_version": "@MOD_API_VERSION@"` in a manifest template. A packaged ABI 94.0.0 service-only binary with the old numeric manifest can be repackaged with `"94.0.0"`. The loader also checks its compiled version. The runner's runtime handshake and JSON schema identifiers are separate protocols.

## Title access

[Game.hpp](../sdk/include/foundry/Game.hpp) defines three independent services. Declare only the ones needed. `Symbols::Find` returns a registered runtime address. `Symbols::Resolve` maps a USA address and checks any supplied signature against the loaded executable. A mod can bring its own [catalogue](../symbols/README.md) or a single local description. Cache the result. A mismatch returns zero. An empty pattern only translates the address.

Use `Memory::Read` to copy a mapped title value into caller storage. Register `Hooks::Before(address, handler)` during startup. The callable must accept `const foundry::Instruction&` without throwing. Its register pointers are live only during that invocation. Keep the callable alive until unload and account for concurrent title threads. Hook callbacks may begin immediately. Use the linked engine for full typed guest calls and replacement functions.

## Package files and drawing

[Package](../sdk/include/foundry/Package.hpp) provides the UUID, UTF-8 data directory and relative reads inside an installed folder or archive. Use forward slashes. The host opens the file and reads directly into storage allocated by the calling module. An absent file, incomplete read or partial element raises a local exception.

The [device](../sdk/include/foundry/graphics/Device.hpp), [scene](../sdk/include/foundry/graphics/SceneAPI.hpp) and [filter](../sdk/include/foundry/graphics/FilterAPI.hpp) tables are independently negotiable. Declare just the required services. Upload persistent resources and attach callbacks synchronously during `OnLoad`. Each activation has its own handles. The loader drains filters, detaches producers and retires resources before destroying the instance, including failed starts.

This example adds a static pass after the screen tint. The package supplies both SPIR-V files at build time. The vertex program draws the fullscreen triangle and the fragment program samples the incoming colour at set 0, binding 2.

```cpp
#include <foundry/Mod.hpp>
#include <foundry/Package.hpp>
#include <foundry/graphics/Device.hpp>
#include <foundry/graphics/FilterAPI.hpp>

class Grade final : public foundry::Mod
{
public:
    static constexpr auto Required = foundry::Require<foundry::Package, foundry::graphics::Device, foundry::graphics::FilterAPI>;

    void OnLoad() override
    {
        using namespace foundry::graphics;
        const auto& files = services.Get<foundry::Package>();
        const auto& device = services.Get<Device>();
        const auto vertex = device.Program(files.Read<std::uint32_t>("assets/shaders/Grade.vert.spv"), false);
        const auto fragment = device.Program(files.Read<std::uint32_t>("assets/shaders/Grade.frag.spv"), true);
        const FilterNode pass = { foundry::Identifier(FOUNDRY_MOD_NAMESPACE, "grade"), { SceneColor }, fragment };
        if (!services.Get<FilterAPI>().Attach(ScreenTint, pass.Name, vertex, std::span(&pass, 1)))
            throw std::runtime_error("grade registration failed");
    }
};

FOUNDRY_MOD(Grade)
```

See [scene registration](renderer-api.md#registering-scene-filters) for ordering, motion demand and callback lifetimes. The old scene contract carried C++ objects across library boundaries. Its consumers require a rebuild for scene 2.0.0. A mod using only logging or title hooks has no scene dependency.

## Porting native mods

The following facilities depend on native C++ layouts and a compatible compiler and SDK. These contracts have separate revisions. A revision change may require rebuilding their consumers. The loader cannot repair missing symbols from a directly linked shared library.

| Former entry point | ABI 94.0.0 |
| --- | --- |
| Manual query, Start, Stop and global instance | Derive from `foundry::Mod`, implement `OnLoad`, optionally implement `OnUnload`, export with `FOUNDRY_MOD` |
| `Mod::Initialize(context)` | Require [Native](../include/foundry/Native.hpp) and call `auto& context = services.Get<foundry::Native>().Open();` once in `OnLoad` |
| `context.Graphics`, `DrawOrder`, `DrawViews` | Require [SceneAPI](../sdk/include/foundry/graphics/SceneAPI.hpp) and call `services.Get<foundry::graphics::SceneAPI>().Attach(producer, order, views)` |
| `context.Filters` | Require `graphics::FilterAPI` and call `Attach` once for each layer |

Link `bFoundry::Engine` for direct access to the engine libraries. The native context still provides the package paths, title hooks, symbols, identity, runner and host. Check the result of each scene attachment and retain producers and filters as members. BLACK and mods submit through the same [scene composition](renderer-api.md).

On live disable, the loader withdraws owned hooks and scene registrations. A worker waits for outstanding title hooks. The title thread then runs teardown and another worker closes the library. If draining times out, the instance and its dependencies stay resident until shutdown. Release any subscriptions and observers acquired outside these registrations yourself.
