# Mission residency

BLACK USA, default.xbe SHA-1 `c5bfed25449c8212d7a976f15246e87ead57713f`. Addresses below are hexadecimal guest addresses. The runtime resolves functions by release and checks the instruction sequences before installing the handover and terrain hooks.

## What stays in the world

The mission advances in its original order. The two streaming banks load the current unit and its successor. When the successor takes over, [UnitResidency](../include/foundry/fixes/UnitResidency.hpp) keeps the old terrain, sectors, prop instances, destruction state and collision in place. Supported stages also keep their running scripts and characters. Returning to an area does not restart the mission or reactivate a consumed trigger.

A mod on the title thread can query `IsEnabled(world)` and `IsResident(world, unit)` or enumerate `GetRetained(world)`. The latter contains only the additional units, in the order the game handed them over. Each entry borrows the original scenery until teardown. Check `Stage` before using its script. The allocator indices apply only to the two streaming banks. Use `GetStart(world, unit)` for a saved starting pose. Do not send these descriptors back through the loader or activation routines.

For frame capture, `auto units = UnitResidency::Capture(world)` exposes `units.GetSize()` and `units[index]`. The regular pair comes first, followed by retained units. Check each slot's state and geometry. A nonzero `units.GetGeneration(index)` identifies one load even when ownership moves to a different index. The same file loaded again receives a fresh identity. Build an owned frame snapshot on the title thread before handing anything to a worker or renderer.

The debug HTTP `scene` response includes `retention` and a `retained` array with the unit number, sector count and prop count. `experiment` with action `teleport` can visit these units without using a spare slot. Action `travel` still requests a mission restart.

## Ownership and timing

1. The level loader builds a unit in one of two pairs of arenas. The slot fields at +28 and +2C select its geometry and stage descriptors in the level allocator. The prop pass at 1D62FF owns the current allocator selection on the disc thread. At this point the runtime can prepare a spare compound group and four mesh assemblies with the title's constructors, in private guest storage. The original allocation context is restored before the regular prop pass.
2. A forward handover at 1F115B advances the unit number and requests the next file in the outgoing slot. A matching deactivation reserves both replacement arenas before any part of cleanup changes. During this call only, the sector removal at 1EB223, prop removal at 1EB293 and static body removal at 1EB344 are deferred until mission exit. The earlier [prop arrays](prop-pools.md) and spatial nodes keep their guest addresses.
3. Each retained unit owns a descriptor with the four mesh shapes at +700. The previous assemblies remain registered. Their fixture pointers follow the stable shapes, and compound props keep a stable reference to their original group. The physical manager receives the fresh group and assemblies for the next load.
4. Upon a successful slot release, both old arena ranges are removed from the resource lookup before publishing new empty descriptors. The loader can then reuse the same arena numbers. Earlier geometry, models and textures stay at their original addresses.
5. World unload at 1EBD60 first unlinks additional entities and detaches their solver registrations in reverse order. After regular cleanup the runtime removes the last cache entries, waits for submitted frames through the title's arena reset and restores the original bank allocations. Only then are the additional pages released.

Scenery entities retain their regular world-list membership. The following terrain loops also need the extra descriptors. Each extension runs after the two regular banks, preserving the title's masks, filters and early hits.

| Query | Loop body | End |
|---|---|---|
| Trace | 1DB0C2 | 1DB11F |
| Visibility | 1D6E65 | 1D6EBB |
| Mesh sweep | 1BE970 | 1BEAB0 |
| Mesh overlap | 1CDBF0 | 1CDCCB |
| Segment | 1D3B9B | 1D3C0A |
| Ray | 1D8E34 | 1D8F1A |
| Colour | 1D6491 | 1D6882 |
| Light | 1D68DE | 1D6C22 |

The late world pass also visits earlier units that contain grass. The loader builds a separate draw context at slot +270 from geometry at 1D6315. Handover retains its patch pointers and wind settings, clearing the frame's visible count. After drawing the regular slots at 1EEA35, the pass re-enters the original loop at 1EEA14 for each additional context. The renderer still calculates wind from world time at 1764B8, culls patches against the current view and empties each unit's own list at 173B12. If the pass cannot be identified, the other scenery and collision hooks remain available.

## Scripts and actors

The script at slot +40 has a separate list for each object class. Registration at 1E20D5 chooses the first free side of each pair in [MissionObjects](../include/foundry/black/MissionObjects.hpp). A unit can occupy different sides for its timers, spawns and actions. At 1EB28E the runtime checks each pointer against both the inline header and the retiring stage's allocated range. It verifies the whole table before changing any registration.

On success the title keeps the adjoining unit's registrations. The departing lists move into a private table at the same time the [script loader](unit-scripts.md) transfers ownership of any additional records. The action types that save a pointer to the inline header receive the stable header in the retained slot. The other objects, resolved links, timers, spawn counters and area state stay at their original addresses.

`UnitResidency::GetRetainedObjects(world)` exposes these tables in the same order as `GetRetained(world)`. It is empty without script support and has a zero entry for each scenery-only transfer otherwise. The original dispatchers at 1E7FF0 and 1B8D50 visit the extra tables on the same steps as the regular pair. Earlier areas can still fire their links. Travel commands are excluded from the additional dispatch lists so that only the forward mission can load a successor or advance a checkpoint.

The actor pool retains the characters of a transferred stage by deferring its group release at 1EB427. Brains update normally. Their target and area searches prefer the current tables, and their order lookup checks both ready banks before looking in the earlier units. Target removal clears the corresponding bit in each live registry. The title still switches its navigation context and cleans up transient effects. Pool pressure, scripted removal and ordinary deaths can all retire an actor before the mission ends.

At world teardown 1B4EB0 resets the earlier objects against their own table. The runtime redirects only its two table reads while it resets that exact header. The normal group release then removes surviving actors, and the script is retired after the scenery leaves the world. A missing hook, unusable list, absent editor or failed allocation leaves the original script cleanup in charge. If actor retention is unavailable, a unit containing spawns follows the original lifetime as well. Scenery can still be retained independently.

## Placed effects

At 1EB650 the title registers a unit's placed effects in the first free entry of the scene's two-element table. Its order can differ from the order of the streaming slots. During handover the runtime matches the exact array passed to 163C70 and verifies that every placement belongs to the outgoing geometry. It moves only the table entry, leaving the animation and layer pointers in place. Empty, unrelated or invalid entries take the original cleanup path.

The update at 177F33 and the distance search at 163DC0 continue into the additional table after the regular pair. The game keeps its simulation clock, visibility tests and nearest placement across both parts of the traversal. Extinguished effects stay out. If either traversal cannot be identified, the runtime leaves the original cleanup in place. Mission exit stops the additional layers through 163C70 before the backing arenas are released.

On the title thread, `GetRetainedEffects(world)` borrows one [UnitEffects](../include/foundry/black/SceneEffects.hpp) entry per earlier unit in handover order. Skip entries with a null `Instances` pointer. An empty span means that there are no earlier placements to visit. Renderers can capture light values alongside the regular pair during the same frame.

## Limits

Descriptor count comes from the mission definition and the available physics registrations. The game still uses 32-bit addresses. The GPU-visible portion of the extra guest memory spans 84000000 through 87FFFFFF and shares its address space with audio. Each handover reserves the sizes declared by the original level allocator, keeping the next two streams disjoint and aligned. If the next reservation fails, previously retained units stay available and subsequent handovers use the ordinary two banks.

The physics solver has intrusive pointers into contiguous tables and 16-bit broad-phase links. It grows at an empty mission boundary. [PhysicsCapacity](../include/foundry/fixes/PhysicsCapacity.hpp) accounts for four meshes and one compound body per extra unit, plus character, pickup and prop allowances from the mission's unit count. Call `Request(characters, props)` before the next mission to raise the minimums. Query the resulting capacities after loading and use the admission checks for a physical character or dropped item.

Each placement still has eight layer slots. All units share the title's particle pools. The allocation checks at 164F50 and 16FC95 still apply when a new effect needs a layer.
