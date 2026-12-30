# Pickup storage

[PickupPool](../include/foundry/fixes/PickupPool.hpp) enumerates BLACK's original 64 pickups and any additional pages of 64. Each machine grows independently. Mods should address an authored item by its script key and a loose item by its own identity. An index is local to the current manager. It becomes reusable as soon as the previous object finishes removal.

Use the title thread. Read `GetCapacity(manager)` once for a scan and call `Find(manager, i)` for each slot. A null result means the slot is vacant. Check `Active` and `Removing` before interacting. A consumed script pickup may still own its slot. To test a pointer from a callback, use `Index(manager, pickup)`. A cached index also needs a lifetime check such as the spawn frame and kind.

`Prepare(manager)` makes room for one synchronous spawn. It predicts the next index and leaves the actual claim to the title. A second spawn can consume the slot before the caller uses it. Check the returned object after spawning. The mission tools already handle this for `Spawn` and `Drop`. A moving drop also needs space in the [physics solver](../include/foundry/fixes/PhysicsCapacity.hpp).

## Lifetime

The original manager, nearest-item pointer and catalog stay in place. At the end of the free-slot scan (USA `1CE3BA`) the runtime selects another page, then returns to the native claim at `1CE451`. An allocation failure follows the title's empty-result exit at `1CE44B`. A live drop is never exchanged for a free slot here.

The constructor at `1B7630` builds each page. The two allocations per object at `1CAD1D` and `1CAD66` use aligned buffers in the same guest mapping as the records. The pages are individually owned, so growing the host index cannot move a body or a spatial node. The native removal scan at `1BEDA4` receives the actual owning page. Dispatch, linking and proximity loops visit all pages. Clearing the manager clears those pages too. A completed mission reset releases the mappings.

All sites must resolve together. With an unrecognized layout, the query API still sees the original manager. Capacity depends on available guest address space, the solver for moving bodies and the title's own catalog of models and ammunition.

## Verification

Run the `foundry-allocation`, `foundry-pickup-pool` and `foundry-physics-capacity` suites in `brunner-tests`. These check disjoint ranges in mixed address order, the original array, pending removals, growth through nine pages, early reuse, aligned per-item buffers and teardown. Exercise native constructors and collection in a live mission too. Fill the first page, drop weapons, revisit the area and start another mission. Check that all authored items retain their original identities and that the new mission begins with its own manager.
