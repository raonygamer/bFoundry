# Extending a unit script

Subscribe to [Preparing](../include/foundry/script/UnitEvents.hpp) during mod startup. BLACK has relocated the file and has yet to size its runtime object lists. At this point an area or timer can gain new outputs without changing the mission file on disk. One call to [Apply](../include/foundry/script/UnitScript.hpp) can add hold orders, enemy templates, timer relays and links together. Mods can share a trigger without hooking the load instruction themselves.

The following function wires a new enemy to an existing area, with a delay. The caller chooses a verified template, placement and unused keys for this unit. It must also check that the level has the models and weapon data it intends to use.

```cpp
std::expected<void, std::string_view> Reinforce(foundry::script::UnitScript& script, black::ScriptKey area,
                                                black::ScriptKey source, black::ScriptKey relay,
                                                black::ScriptKey soldier, std::array<float, 4> placement)
{
    using namespace foundry::script;
    const auto* original = script.GetSpawn(source);
    if (!original || !script.GetArea(area))
        return std::unexpected("missing encounter");

    auto spawn = *original;
    spawn.Placement = placement;
    spawn.Delay = black::SpawnRecord::Never;
    spawn.Count = 1;
    spawn.Links = 0;
    spawn.LinkCount = 0;
    const std::array spawns = { Addition<black::SpawnRecord>{ soldier, spawn } };
    const std::array timers = { Addition<black::TimerRecord>{ relay, { 0, 0, 1.5f, {} } } };
    const std::array links = { Link{ area, relay }, Link{ relay, soldier } };
    return script.Apply({ .Spawns = spawns, .Timers = timers, .Links = links });
}
```

The placement contains three world coordinates in metres and a heading in degrees. Reusing a template keeps its starting order, target and route lists. For a different post, add a hold order in the same batch and use its key in the spawn. Clear outgoing links on copies to avoid repeating authored objective logic. Choose keys deterministically across peers. A key is the pair of words stored in the unit, independent of the table index or address.

## Ordering and lifetime

- Keep the event subscription alive until shutdown. Lower order runs first. The event bus breaks ties by registration order.
- Inspect the mission level, stage and one-based unit number on the event. The player may still be in the previous unit. Preparation runs synchronously on the loading thread. Avoid blocking or touching unrelated game state there.
- Each success preserves earlier records and appends edges in order. Look up fresh views after a change. A rejected batch leaves all counts, edges and earlier edits intact. Check the returned diagnostic. A source can have at most 255 links and each runtime list has a 16-bit count.
- Keep keys or `Location.Load` after the callback. All pointers and spans from the editor are borrowed. The runtime owns the added data until BLACK releases the stage.
- Subscribe to `UnitChanged` to distinguish activation, deactivation and release. `Visits` counts activations of the same load. A checkpoint can activate the same objects again without preparing the file again. A prefetched file can be released with zero visits. Releasing a streaming slot only drops a reference. A retry can reuse the cached file, preserving its contributions and load ID.
- A script transferred to [mission residency](unit-residency.md) keeps running with the same load ID and visit count even when another file uses its old arena number. In this case `Deactivated` and `Released` arrive together at world teardown. For an ordinary cached stage, `Released` follows eviction of the stage arena. Release any external storage by load ID on `Released`.

When a script depends on a mod setting or difficulty, keep the original rule selection with its load ID. Subscribe to `Reusing` and call `Reload()` if that selection changed. BLACK then evicts the requested unit at `0x1EB875`, reloads the linked geometry and script together, and runs all contributors in order. An unchanged retry keeps the warm file. A reload requested by one mod cannot be cancelled by another.

BLACK USA relocates the script at `0x1DAF3E` and begins allocating its lists at `0x1DAF5E`. Preparation is registered only when the relocation site and the unit lifecycle functions resolve. Other runtime and mod hooks on the lifecycle functions remain in the normal hook chain.
