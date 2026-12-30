# Cross-level assets

[Runtime::GetAssets](../include/foundry/Runtime.hpp) exposes one [loader](../include/foundry/assets/Loader.hpp) to mods and the editor. All imports come from the mounted disc. Use [Source](../include/foundry/assets/Source.hpp) for the source file. Level numbers follow the folder names on disc, including the gap after level 1. Stage defaults to 1. Unit 0 means the shared cast in the stage file. Spatial units start at 1.

## Equipping an encounter

Check the destination in a [Preparing](unit-scripts.md) callback. Resolve the cast and equipment before appending a spawn and its triggers. The example prepares the armored Magnum soldier, shotgunner and riot officer from the fortress for a different unit.

```cpp
#include <foundry/Runtime.hpp>
#include <foundry/assets/Loader.hpp>
#include <foundry/black/ResourceKey.hpp>
#include <foundry/script/UnitEvents.hpp>

#include <array>

bool PrepareCast(foundry::script::Preparing& event)
{
    constexpr foundry::assets::Source Fortress{ 8 };
    constexpr std::array<std::uint32_t, 3> Types{ 42, 38, 40 };
    auto& assets = foundry::GetRuntime().GetAssets();
    for (const auto name : { "BG1_MGN", "BG1_SHG", "BG1_SM3" })
    {
        const auto key = black::ResourceKey::Encode(name);
        if (!key || !assets.RequireWeapon(*key))
            return false;
    }
    return assets.RequireCharacters(event, Fortress, Types);
}
```

Pass BLACK's character type indices to `RequireCharacters`. The spawn definition uses a separate numbering system. Convert a normal enemy class with `black::AIBrain::FirstEnemy + enemyClass`. Verify that the result fits `black::CharacterModels::TypeCount`. A repeat request can reuse a type supplied by the level or an earlier mod. For a type local to a unit, pass the unit number too. The loader can obtain shared animation sets from that unit's stage.

The loader checks the body, accessories, animation set, skeleton, optional clips and their named textures before exposing the added entries. It leaves the original dictionary headers in place. The native attachment lookup searches those registered addresses for helmets, masks and breakable shield stages. Each stage gets its own mutable rig and clip data because the game rebases it in place. Checkpoint retries can reuse the stage. Look up the entries again on the next preparation.

`RequireWeapon` supplies world and pickup models along with gunshot data. The first-person loader handles a newly equipped player's streams. Use `Equip` on the title thread for a living local player, `Supply` for a pickup catalog variant and `GetWeapon` to identify a native gun voice. Keep disc reads out of frame and draw callbacks.

## Placing objects

During loading, call [GetProps().Prepare](../include/foundry/assets/Props.hpp) with a source unit and the zero-based indices of the placements you need for the mission. For temporary selections, call `GetProps().Acquire(source, placements)` and keep the returned ticket until you finish placing those models. Check the ticket before use. Repeated selections can share models without another disc read.

Call `Place` in an active or retained destination unit with a unique instance key and a world transform. The matrix and key belong to the new placement. Its source only selects the model. Use the same key on all peers. Releasing a ticket leaves live objects intact. Mission exit expires all prop preparations and tickets.

The returned pointer is borrowed until removal, unit release or mission exit. See [standalone placements](prop-pools.md#standalone-placements) for damage, collision and removal. Some models reference scripted chains owned by the original unit. A failed preparation leaves existing placements alone. Skip the affected addition if its resources are unavailable.

## Lifetime

The runtime owns imported graphics. It can reclaim prop packages after the last selection, placement and queued draw have let go. A private package resolves full texture names during its own material pass. The active mission keeps its dictionaries and other loading threads keep their own bindings. After relocation the loader checks each named material slot against the address of the expected image. A missing binding fails the import before the model can be used.
